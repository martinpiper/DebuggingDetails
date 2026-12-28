#include <stdint.h>
#include "DecompressV.h"

typedef struct
{
    uint16_t contexts[NUM_CONTEXTS];

    const u8 *data;
    u32 data_size;

    u32 bit_index;
    u32 intervalsize;
    u32 intervalvalue;
    u32 uncertainty;

} RangeDecoder;

static void RangeDecoder_Init(
    RangeDecoder *decoder,
    const u8 *data,
    u32 data_size)
{
    int i;

    for (i = 0; i < NUM_CONTEXTS; i++)
        decoder->contexts[i] = 0x8000;

    decoder->data = data;
    decoder->data_size = data_size;

    decoder->bit_index = 0;
    decoder->intervalsize = 1;
    decoder->intervalvalue = 0;
    decoder->uncertainty = 1;
}

static inline int RangeDecoder_GetBit(RangeDecoder *decoder)
{
    u32 bit_index = decoder->bit_index++;
    u32 byte_index = bit_index >> 3;
    u32 bit_in_byte = (~bit_index) & 7;

    if (byte_index >= decoder->data_size)
    {
        decoder->uncertainty <<= 1;
        return 0;
    }

    return (decoder->data[byte_index] >> bit_in_byte) & 1;
}

static int RangeDecoder_Decode(
    RangeDecoder *decoder,
    int context_index)
{
    u32 prob;
    u32 threshold;
    u32 new_prob;
    int bit;

    prob = decoder->contexts[context_index];

    while (decoder->intervalsize < 0x8000)
    {
        decoder->intervalsize <<= 1;

        decoder->intervalvalue =
            (decoder->intervalvalue << 1) |
            RangeDecoder_GetBit(decoder);
    }

    threshold = (decoder->intervalsize * prob) >> 16;

    if (decoder->intervalvalue >= threshold)
    {
        /* Zero */
        bit = 0;

        decoder->intervalvalue -= threshold;
        decoder->intervalsize -= threshold;

        new_prob = prob - (prob >> ADJUST_SHIFT);
    }
    else
    {
        /* One */
        bit = 1;

        decoder->intervalsize = threshold;

        new_prob = prob +
                   (0xffff >> ADJUST_SHIFT) -
                   (prob >> ADJUST_SHIFT);
    }

    decoder->contexts[context_index] = (uint16_t)new_prob;

    return bit;
}

static int RangeDecoder_DecodeNumber(
    RangeDecoder *decoder,
    int base_context)
{
    int context;
    int i;
    int number;
    int bit;

    for (i = 0;; i++)
    {
        context = base_context + (i * 2 + 2);

        if (RangeDecoder_Decode(decoder, context) == 0)
            break;
    }

    number = 1;

    for (; i >= 0; i--)
    {
        context = base_context + (i * 2 + 1);

        bit = RangeDecoder_Decode(decoder, context);

        number = (number << 1) | bit;
    }

    return number;
}

static inline int LZDecoder_Decode(
    RangeDecoder *decoder,
    int context)
{
    return RangeDecoder_Decode(
        decoder,
        NUM_SINGLE_CONTEXTS + context);
}

static inline int LZDecoder_DecodeNumber(
    RangeDecoder *decoder,
    int context_group)
{
    return RangeDecoder_DecodeNumber(
        decoder,
        NUM_SINGLE_CONTEXTS + (context_group << 8));
}

/*
 * Main decompression entry point.
 */

int DecompressV(const u8 *source, u32 sourceLen, u8 *dest, u32 *destLen)
{
    static RangeDecoder decoder;

    int ref = 0;
    int prev_was_ref = 0;
    int repeated;

    int offset = 0;
    int length;

    int context;
    int bit;
    int i;

    u32 pos = 0;

    RangeDecoder_Init(&decoder, source, sourceLen);

    for (;;)
    {
        if (ref)
        {
            repeated = 0;

            if (!prev_was_ref)
            {
                repeated = LZDecoder_Decode(
                    &decoder, CONTEXT_REPEATED);
            }

            if (!repeated)
            {
                offset = LZDecoder_DecodeNumber(
                             &decoder, CONTEXT_GROUP_OFFSET) -
                         2;

                if (offset == 0)
                    break;
            }

            length = LZDecoder_DecodeNumber(
                &decoder, CONTEXT_GROUP_LENGTH);

            /* Copy reference, allowing overlapping data. */
            for (i = 0; i < length; i++)
            {
                dest[pos] = dest[pos - offset];
                pos++;
            }

            prev_was_ref = 1;
        }
        else
        {
            /* Decode literal byte. */
            context = 1;

            for (i = 7; i >= 0; i--)
            {
                bit = LZDecoder_Decode(&decoder, context);

                context = (context << 1) | bit;
            }

            dest[pos++] = (u8)context;

            prev_was_ref = 0;
        }

        ref = LZDecoder_Decode(&decoder, CONTEXT_KIND);
    }

    *destLen = pos;

    return GBA_E_OK;
}
