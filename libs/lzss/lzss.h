#ifndef LZSS_H
#define LZSS_H

#include <cstdint>
#include <cstddef>

typedef uint8_t byte;

void lzss_decompress(int EI, int EJ, int P, int rless, byte *buffer, const byte *srcstart, int srclen, byte *dststart, int dstlen);
int lzss_compress(int EI, int EJ, int P, int rless, uint8_t *buffer, const uint8_t *src, int srclen, uint8_t *dst);
typedef int (*lzss_progress_cb)(size_t processed, size_t total, void* user);
int lzss_compress_progress(int EI, int EJ, int P, int rless, uint8_t *buffer,
                           const uint8_t *src, int srclen, uint8_t *dst,
                           lzss_progress_cb progress, void* user);

#endif // LZSS_H
