#include "fastb64.h"

static const char ALPHABET[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

size_t fb64_encoded_size(size_t n) { return (n + 2) / 3 * 4; }

size_t fb64_decoded_max(size_t n) { return n / 4 * 3; }

size_t fb64_encode(const unsigned char *in, size_t n, char *out) {
    size_t i = 0, o = 0;
    for (; i + 3 <= n; i += 3) {
        unsigned v = (unsigned)in[i] << 16 | (unsigned)in[i + 1] << 8 | in[i + 2];
        out[o++] = ALPHABET[v >> 18 & 63];
        out[o++] = ALPHABET[v >> 12 & 63];
        out[o++] = ALPHABET[v >> 6 & 63];
        out[o++] = ALPHABET[v & 63];
    }
    if (n - i == 1) {
        unsigned v = (unsigned)in[i] << 16;
        out[o++] = ALPHABET[v >> 18 & 63];
        out[o++] = ALPHABET[v >> 12 & 63];
        out[o++] = '=';
        out[o++] = '=';
    } else if (n - i == 2) {
        unsigned v = (unsigned)in[i] << 16 | (unsigned)in[i + 1] << 8;
        out[o++] = ALPHABET[v >> 18 & 63];
        out[o++] = ALPHABET[v >> 12 & 63];
        out[o++] = ALPHABET[v >> 6 & 63];
        out[o++] = '=';
    }
    return o;
}

static int value_of(char c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}

size_t fb64_decode(const char *in, size_t n, unsigned char *out) {
    size_t i, o = 0;
    if (n % 4 != 0) return (size_t)-1;
    for (i = 0; i < n; i += 4) {
        int a = value_of(in[i]), b = value_of(in[i + 1]);
        int c, d;
        unsigned v;
        if (a < 0 || b < 0) return (size_t)-1;
        if (in[i + 2] == '=') {
            /* "xx==" is allowed only as the last group, with unused bits zero */
            if (i + 4 != n || in[i + 3] != '=' || (b & 15) != 0) return (size_t)-1;
            out[o++] = (unsigned char)(a << 2 | b >> 4);
            break;
        }
        c = value_of(in[i + 2]);
        if (c < 0) return (size_t)-1;
        if (in[i + 3] == '=') {
            if (i + 4 != n || (c & 3) != 0) return (size_t)-1;
            v = (unsigned)a << 10 | (unsigned)b << 4 | (unsigned)c >> 2;
            out[o++] = (unsigned char)(v >> 8);
            out[o++] = (unsigned char)v;
            break;
        }
        d = value_of(in[i + 3]);
        if (d < 0) return (size_t)-1;
        v = (unsigned)a << 18 | (unsigned)b << 12 | (unsigned)c << 6 | (unsigned)d;
        out[o++] = (unsigned char)(v >> 16);
        out[o++] = (unsigned char)(v >> 8);
        out[o++] = (unsigned char)v;
    }
    return o;
}
