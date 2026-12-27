/* Static predictive HAM6 codec, 320x180, six row-interleaved bitplanes. */
#ifndef HAM6_CODEC_H
#define HAM6_CODEC_H
#include <stddef.h>
#include <stdint.h>
#define HAM6_WIDTH 320u
#define HAM6_HEIGHT 180u
#define HAM6_RAW_SIZE 43232u
/* Worst case: 14 bits per pixel, state byte, palette. */
#define HAM6_MAX_PACKED 100833ul
/* Return 1 on success, 0 on invalid input or insufficient output capacity.
   Source and destination must not overlap. Output may be partial on failure. */
int ham6_decompress(const uint8_t *src, size_t src_len,
                    uint8_t *dst, size_t dst_cap);
#endif
