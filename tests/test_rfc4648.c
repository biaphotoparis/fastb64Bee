#include <stdio.h>
#include <string.h>
#include "fastb64.h"

static int fails;

static void check_pair(const char *plain, const char *enc) {
    unsigned char back[64];
    char got[64];
    size_t n = strlen(plain), m;
    m = fb64_encode((const unsigned char *)plain, n, got);
    if (m != strlen(enc) || memcmp(got, enc, m) != 0) {
        printf("FAIL encode \"%s\"\n", plain);
        fails++;
    }
    m = fb64_decode(enc, strlen(enc), back);
    if (m != n || memcmp(back, plain, n) != 0) {
        printf("FAIL decode \"%s\"\n", enc);
        fails++;
    }
}

static void check_bad(const char *enc) {
    unsigned char out[64];
    if (fb64_decode(enc, strlen(enc), out) != (size_t)-1) {
        printf("FAIL accepted invalid \"%s\"\n", enc);
        fails++;
    }
}

int main(void) {
    check_pair("", "");
    check_pair("f", "Zg==");
    check_pair("fo", "Zm8=");
    check_pair("foo", "Zm9v");
    check_pair("foob", "Zm9vYg==");
    check_pair("fooba", "Zm9vYmE=");
    check_pair("foobar", "Zm9vYmFy");
    check_bad("Zg=");
    check_bad("Zg=A");
    check_bad("Z===");
    check_bad("Zh==");
    check_bad("Zm9=");
    check_bad("Zm9v\n");
    check_bad("Zg==Zg==");
    check_bad("Zm$v");
    if (fails) return 1;
    puts("ok");
    return 0;
}
