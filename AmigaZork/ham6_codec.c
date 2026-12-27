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
    const uint8_t *buf;
    uint32_t pos, limit;
} BitReader;

static int read_bits(BitReader *r, unsigned n, unsigned *out)
{
    unsigned offset, shift;
    uint16_t v;
    uint32_t index;
    if (n>8 || r->pos>r->limit || n>r->limit-r->pos) return 0;
    if (!n) { *out=0; return 1; }
    index=r->pos>>3; offset=(unsigned)(r->pos&7u);
    v=(uint16_t)((uint16_t)r->buf[index]<<8);
    if (offset+n>8) v=(uint16_t)(v | r->buf[index+1]);
    shift=16u-offset-n;
    *out=(unsigned)((v>>shift)&((1u<<n)-1u));
    r->pos+=n;
    return 1;
}

/* Row is still normalised; restore original palette indices during packing. */
static void pack_row(const uint8_t *row, uint8_t *dst, const uint8_t *inv)
{
    unsigned x,k,b;
    for (x=0;x<W;x+=8) {
        uint8_t accum[6]={0,0,0,0,0,0};
        for (k=0;k<8;++k) {
            unsigned pixel=inv[row[x+k]];
            for (b=0;b<6;++b)
                accum[b]=(uint8_t)((accum[b]<<1)|((pixel>>b)&1u));
        }
        for (b=0;b<6;++b) dst[b*40u+x/8u]=accum[b];
    }
}

int ham6_decompress(const uint8_t *src, size_t src_len,
                    uint8_t *dst, size_t dst_cap)
{
    uint8_t rows[HISTORY_ROWS][W], inv[64];
    const uint8_t *pal;
    unsigned x,y,state,previous_prediction,n;
    BitReader r;
    if (!src || !dst || src_len<33 || dst_cap<HAM6_RAW_SIZE ||
        src_len>HAM6_MAX_PACKED) return 0;
    pal=src+src_len-PALETTE;
    palette_maps(pal,inv,NULL);
    r.buf=src; r.pos=8u; r.limit=(uint32_t)(src_len-PALETTE)*8u;
    state=src[0];
    for (y=0;y<H;++y) {
        uint8_t *cur=rows[y%HISTORY_ROWS];
        const uint8_t *above=y?rows[(y-1)%HISTORY_ROWS]:NULL;
        const uint8_t *above2=y>1?rows[(y-2)%HISTORY_ROWS]:NULL;
        previous_prediction=0;
        for (x=0;x<W;++x) {
            unsigned l=x?cur[x-1]:0, l2=x>1?cur[x-2]:0;
            unsigned a=above?above[x]:0;
            unsigned ctx=context_index(l,l2,a,x,previous_prediction);
            const Ham6Entry *e=&ham6_table[ham6_context_map[ctx]][state];
            unsigned symbol=e->symbol, pixel;
            if (!read_bits(&r,e->bits,&n)) return 0;
            state=(unsigned)e->base+n;
            if (state>=256) return 0;
            previous_prediction=(symbol>=64 && symbol<HAM6_ESCAPE);
            if (symbol==HAM6_ESCAPE) {
                if (!read_bits(&r,6,&pixel)) return 0;
            } else if (symbol>=64) {
                unsigned i=symbol-64;
                int py,px;
                const uint8_t *row;
                if (i>=HAM6_PRED_COUNT) return 0;
                py=(int)y+ham6_dy[i]; px=(int)x+ham6_dx[i];
                if (py<0 || px<0 || px>=(int)W || py>(int)y ||
                    (py==(int)y && px>=(int)x)) return 0;
                row=ham6_dy[i]==0?cur:ham6_dy[i]==-1?above:
                    ham6_dy[i]==-2?above2:NULL;
                if (!row) return 0;
                pixel=row[(unsigned)px];
            } else pixel=symbol;
            if (pixel>=64) return 0;
            cur[x]=(uint8_t)pixel;
        }
        pack_row(cur,dst+(size_t)y*PITCH,inv);
    }
    if (state!=0 || r.pos>r.limit || r.limit-r.pos>7u) return 0;
    while (r.pos<r.limit) if (!read_bits(&r,1,&n) || n) return 0;
    memcpy(dst+BITMAP,pal,PALETTE);
    return 1;
}
