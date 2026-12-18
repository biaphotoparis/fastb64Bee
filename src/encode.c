#include "fastb64.h"

static const char ALPHABET[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

size_t fb64_encoded_size(size_t n) { return (n + 2) / 3 * 4; }

size_t fb64_encode(const unsigned char *in, size_t n, char *out) {
    const char *a = ALPHABET;
    char *p = out;
    size_t r = n % 3;
    const unsigned char *end = in + (n - r);
    while (in < end) {
        unsigned v = (unsigned)in[0] << 16 | (unsigned)in[1] << 8 | in[2];
        p[0] = a[v >> 18];
        p[1] = a[v >> 12 & 63];
        p[2] = a[v >> 6 & 63];
        p[3] = a[v & 63];
        in += 3;
        p += 4;
    }
    if (r) {
        unsigned b1 = r == 2 ? in[1] : 0;
        unsigned v = (unsigned)in[0] << 16 | b1 << 8;
        p[0] = a[v >> 18];
        p[1] = a[v >> 12 & 63];
        p[2] = r == 2 ? a[v >> 6 & 63] : '=';
        p[3] = '=';
        p += 4;
    }
    return (size_t)(p - out);
}
