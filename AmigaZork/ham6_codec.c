/*
 * Lossless, fixed-table tANS codec for 320x180 HAM6.
 * Stream: [1-byte initial ANS state][MSB-first bits, zero padded][32-byte palette].
 * Tables are shared between files, and must match the encoder exactly.
 * Decoder uses no heap, no multiplication in the ANS state update, and
 * reconstructs the original row-interleaved six bitplanes directly.
 */
#include "ham6_codec.h"
#include <string.h>
#include <limits.h>
#ifndef HAM6_MODEL_HEADER
#define HAM6_MODEL_HEADER "ham6_model.h"
#endif
#include HAM6_MODEL_HEADER

#define W HAM6_WIDTH
#define H HAM6_HEIGHT
#define PITCH 240u
#define BITMAP 43200u
#define PALETTE 32u
#define PIXELS (W*H)
#if HAM6_PRED_COUNT <= 4
#define HISTORY_ROWS 2u
#else
#define HISTORY_ROWS 3u
#endif

/* Palette normalisation is a lossless permutation, not a colour change.
   Sort by integer luminance, then RGB word, then original index. */
#if HAM6_NORMALIZE
static unsigned palette_word(const uint8_t *p, unsigned i)
{
    return ((unsigned)p[2*i] << 8) | p[2*i+1];
}

static unsigned luminance(unsigned w)
{
    return 299u*((w>>8)&15u) + 587u*((w>>4)&15u) + 114u*(w&15u);
}

#endif

static void palette_maps(const uint8_t *pal, uint8_t *inv, uint8_t *fwd)
{
    unsigned i, j;
    for (i=0;i<64;++i) inv[i]=(uint8_t)i;
#if HAM6_NORMALIZE
    for (i=1;i<16;++i) {
        uint8_t v=inv[i];
        unsigned vw=palette_word(pal,v), vl=luminance(vw);
        j=i;
        while (j>0) {
            unsigned pw=palette_word(pal,inv[j-1]), pl=luminance(pw);
            if (pl<vl || (pl==vl && (pw<vw || (pw==vw && inv[j-1]<v)))) break;
            inv[j]=inv[j-1]; --j;
        }
        inv[j]=v;
    }
#else
    (void)pal; (void)j;
#endif
    if (fwd)
        for (i=0;i<64;++i) fwd[inv[i]]=(uint8_t)i;
}

/* Context features use reconstructed normalised pixel codes.
   Missing left/above neighbours are zero, not prediction candidates. */
static unsigned context_index(unsigned l, unsigned l2, unsigned a,
                              unsigned x, unsigned prev_pred)
{
    (void)l; (void)l2; (void)a; (void)x; (void)prev_pred;
#if HAM6_CONTEXT_MODE == 0
    return l;
#elif HAM6_CONTEXT_MODE == 1
    return l2;
#elif HAM6_CONTEXT_MODE == 2
    return a;
#elif HAM6_CONTEXT_MODE == 3
    return l*4u+(a>>4);
#elif HAM6_CONTEXT_MODE == 4
    return l*4u+(l2>>4);
#elif HAM6_CONTEXT_MODE == 5
    return l*2u+(x&1u);
#elif HAM6_CONTEXT_MODE == 6
    return l*2u+(l==a);
#elif HAM6_CONTEXT_MODE == 7
    return l*2u+(l==l2);
#elif HAM6_CONTEXT_MODE == 8
    return l*2u+prev_pred;
#else
#error Unknown HAM6 context mode
#endif
}

/* Bit reader: 0..8 bits, at most two input bytes per call. */
typedef struct {
    const uint8_t *next, *end;
    uint16_t cache, available;
} BitReader;

static const uint16_t bitmask[9] = {
    0, 1, 3, 7, 15, 31, 63, 127, 255
};

static inline int read_bits(BitReader *r, uint16_t n,
                            uint16_t *out)
{
    if (n > 8) return 0;

    if (!n) {
        *out = 0;
        return 1;
    }

    if (r->available < n) {
        if (r->next == r->end) return 0;

        r->cache = (uint16_t)((r->cache << 8) |
                             *r->next++);
        r->available += 8;
    }

    r->available -= n;
    *out = (r->cache >> r->available) & bitmask[n];

    return 1;
}

/* Row is still normalised; restore original palette indices during packing. */
static void pack_row(const uint8_t *row, uint8_t *dst, const uint8_t *inv)
{
    uint16_t x,k,b;
    for (x=0;x<W;x+=8) {
        uint8_t accum[6]={0,0,0,0,0,0};
        for (k=0;k<8;++k) {
            uint8_t pixel=inv[row[x+k]];
            for (b=0;b<6;++b)
                accum[b]=(uint8_t)((accum[b]<<1)|((pixel>>b)&1u));
        }
        for (b=0;b<6;++b) dst[b*40u+x/8u]=accum[b];
    }
}

__attribute__((noinline))
int ham6_decompress(const uint8_t *src, size_t src_len,
                    uint8_t *dst, size_t dst_cap)
{
    uint8_t rows[HISTORY_ROWS][W], inv[64];
    const uint8_t *pal;
    uint16_t x, y, state;
    uint8_t previous_prediction;
    uint16_t n;
    BitReader r;
    if (!src || !dst || src_len<33 || dst_cap<HAM6_RAW_SIZE ||
        src_len>HAM6_MAX_PACKED) return 0;
    pal=src+src_len-PALETTE;
    palette_maps(pal,inv,NULL);
    r.next = src + 1;
    r.end = pal;
    r.cache = 0;
    r.available = 0;
    state=src[0];
    for (y=0;y<H;++y) {
        uint8_t *cur=rows[y%HISTORY_ROWS];
        const uint8_t *above=y?rows[(y-1)%HISTORY_ROWS]:NULL;
        const uint8_t *above2=y>1?rows[(y-2)%HISTORY_ROWS]:NULL;
        previous_prediction=0;
        uint8_t ctx = 0;
        for (x=0;x<W;++x) {
            const Ham6Entry *e = &ham6_table[ham6_context_map[ctx]][state];

            uint8_t symbol = e->symbol;
            uint16_t pixel;
            if (!read_bits(&r,e->bits,&n)) return 0;
            state=(unsigned)e->base+n;
            if (state>=256) return 0;
            previous_prediction=(symbol>=64 && symbol<HAM6_ESCAPE);

            if (symbol < 64) {
                pixel = symbol;
            } else {
                switch (symbol) {
                    case 64:
                        if (x < 2) return 0;
                        pixel = cur[x-2];
                        break;

                    case 65:
                        if (!above) return 0;
                        pixel = above[x];
                        break;

                    case 66:
                        if (!x) return 0;
                        pixel = cur[x-1];
                        break;

                    case 67:
                        if (!above || !x) return 0;
                        pixel = above[x-1];
                        break;

                    case 68:
                        if (!above || x == W-1) return 0;
                        pixel = above[x+1];
                        break;

                    case 69:
                        if (!above2) return 0;
                        pixel = above2[x];
                        break;

                    case HAM6_ESCAPE:
                        if (!read_bits(&r, 6, &pixel)) return 0;
                        break;

                    default:
                        return 0;
                }
            }

            if (pixel>=64) return 0;
            cur[x] = (uint8_t)pixel;
            ctx = (uint8_t)((pixel << 2) | (ctx >> 6));
        }
        pack_row(cur,dst+(size_t)y*PITCH,inv);
    }
    if (state != 0 || r.next != r.end ||
        r.available > 7 ||
        (r.cache & bitmask[r.available]))
        return 0;

    memcpy(dst+BITMAP,pal,PALETTE);
    return 1;
}
