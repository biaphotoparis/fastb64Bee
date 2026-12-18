#ifndef FASTB64_H
#define FASTB64_H

#include <stddef.h>

/* Standard base64 (RFC 4648, section 4), with '=' padding. */

/* Size of the encoding of n bytes (without a terminating NUL). */
size_t fb64_encoded_size(size_t n);

/* Upper bound of the size of the decoding of n encoded characters. */
size_t fb64_decoded_max(size_t n);

/* Encode n bytes of in into out, which holds fb64_encoded_size(n) bytes.
   Returns the number of bytes written. */
size_t fb64_encode(const unsigned char *in, size_t n, char *out);

/* Decode n characters of in into out, which holds fb64_decoded_max(n) bytes.
   Returns the number of bytes written, or (size_t)-1 if in is not valid
   base64: length not a multiple of 4, a character outside the alphabet,
   '=' anywhere but the last one or two positions, or non-zero unused bits. */
size_t fb64_decode(const char *in, size_t n, unsigned char *out);

#endif
