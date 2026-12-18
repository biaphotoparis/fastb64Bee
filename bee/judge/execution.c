/* fastb64Bee's harness for the Bee common judge (tools/judge/).

   Compiled WITH the library to judge, in a container without network. It judges nothing: it reads the inputs
   the host prepared, calls fb64_encode / fb64_decode, and writes the raw outputs; the plugin (project.py, on
   the host) checks them against the base's and against its own reference.

   Descriptor 0 carries « <mode> <input_folder> <output_folder> » (docs/common-judge.md). <input_folder>/list
   has one line « <side> <name> <size> » per input, the bytes in <input_folder>/<side>/<name>.

   Sides (the work is the same in every mode; the input's side chooses it):
     a  a pack of small messages to encode: records « L, L bytes » (L = 0..96)     -> e/NAME: records « L2, L2 chars »
     b  one raw file to encode                                                       -> e/NAME: the encoded text
     c  a pack of small texts to decode: records « L, L chars » (L = 0..128)         -> d/NAME: records « code, L2, L2 bytes »
     d  one text to decode                                                           -> d/NAME: the bytes, s/NAME: « code produced »
   code 0: decoded; code 1: refused (nothing else is written for it).
   Buffers are sized here from the format's bounds, never from the judged code.
   Exit code: 0 if all the outputs were written, 2 otherwise. */

#include "fastb64.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

extern char **environ;

static char inputs[256], outputs[256];

static void die(const char *message, const char *detail)
{
    fprintf(stderr, "execution: %s: %s\n", message, detail);
    exit(2);
}

static unsigned char *read_input(char side, const char *name, size_t *length)
{
    char p[4096];
    FILE *f;
    unsigned char *buffer = NULL;
    size_t size = 0, capacity = 0, got;
    snprintf(p, sizeof(p), "%s/%c/%s", inputs, side, name);
    f = fopen(p, "rb");
    if (!f)
        die("unreadable input", p);
    do {
        if (size == capacity) {
            capacity = capacity ? 2 * capacity : 65536;
            buffer = (unsigned char *)realloc(buffer, capacity);
            if (!buffer)
                die("out of memory", p);
        }
        got = fread(buffer + size, 1, capacity - size, f);
        size += got;
    } while (got > 0);
    fclose(f);
    *length = size;
    return buffer;
}

static void write_output(const char *folder, const char *name, const void *data, size_t length)
{
    char p[4096];
    FILE *f;
    snprintf(p, sizeof(p), "%s/%s", outputs, folder);
    if (mkdir(p, 0777) != 0 && errno != EEXIST)
        die("cannot make the folder", p);
    snprintf(p, sizeof(p), "%s/%s/%s", outputs, folder, name);
    f = fopen(p, "wb");
    if (!f || (length && fwrite(data, 1, length, f) != length) || fclose(f) != 0)
        die("cannot write", p);
}

static size_t encoded_bound(size_t n) { return (n + 2) / 3 * 4; }
static size_t decoded_bound(size_t n) { return n / 4 * 3; }

/* One encoding by the library; the output is « the encoded text », whose size is checked against the bound. */
static size_t encode_once(const unsigned char *src, size_t n, char *dst, size_t bound, const char *name)
{
    size_t m = fb64_encode(src, n, dst);
    if (m > bound)
        die("encoding longer than the format's bound", name);
    return m;
}

static void encode_pack(const char *name)
{
    size_t n, i = 0, o = 0;
    unsigned char *src = read_input('a', name, &n);
    unsigned char *dst = (unsigned char *)malloc(3 * n + 1024);
    char text[256];
    if (!dst)
        die("out of memory", name);
    while (i < n) {
        size_t len = src[i++], m;
        if (len > 96 || i + len > n)
            die("bad pack", name);
        m = encode_once(src + i, len, text, encoded_bound(len), name);
        dst[o++] = (unsigned char)m;
        memcpy(dst + o, text, m);
        o += m;
        i += len;
    }
    write_output("e", name, dst, o);
    free(src);
    free(dst);
}

static void encode_file(const char *name)
{
    size_t n, m;
    unsigned char *src = read_input('b', name, &n);
    size_t bound = encoded_bound(n);
    char *dst = (char *)malloc(bound ? bound : 1);
    if (!dst)
        die("out of memory", name);
    m = encode_once(src, n, dst, bound, name);
    write_output("e", name, dst, m);
    free(src);
    free(dst);
}

static void decode_pack(const char *name)
{
    size_t n, i = 0, o = 0;
    unsigned char *src = read_input('c', name, &n);
    unsigned char *dst = (unsigned char *)malloc(3 * n + 1024);
    unsigned char bytes[128];
    if (!dst)
        die("out of memory", name);
    while (i < n) {
        size_t len = src[i++], m;
        if (len > 128 || i + len > n)
            die("bad pack", name);
        m = fb64_decode((const char *)src + i, len, bytes);
        if (m == (size_t)-1) {
            dst[o++] = 1;
            dst[o++] = 0;
        } else {
            if (m > decoded_bound(len))
                die("decoding longer than the format's bound", name);
            dst[o++] = 0;
            dst[o++] = (unsigned char)m;
            memcpy(dst + o, bytes, m);
            o += m;
        }
        i += len;
    }
    write_output("d", name, dst, o);
    free(src);
    free(dst);
}

static void decode_file(const char *name)
{
    size_t n, m;
    unsigned char *src = read_input('d', name, &n);
    size_t bound = decoded_bound(n);
    unsigned char *dst = (unsigned char *)malloc(bound ? bound : 1);
    char text[64];
    int code = 0, k;
    if (!dst)
        die("out of memory", name);
    m = fb64_decode((const char *)src, n, dst);
    if (m == (size_t)-1) {
        code = 1;
        m = 0;
    } else if (m > bound)
        die("decoding longer than the format's bound", name);
    write_output("d", name, dst, m);
    k = snprintf(text, sizeof(text), "%d %zu\n", code, m);
    write_output("s", name, text, (size_t)k);
    free(src);
    free(dst);
}

/* Reads the parameters on descriptor 0 to the end of the pipe, copies them, then erases their text, the
   arguments and the environment: afterwards, nothing in the process tells the mode. */
static void parameters(int argc, char **argv)
{
    char text[1024], mode[64];
    size_t n = 0;
    ssize_t got;
    int i, ok;
    char **e;
    while (n < sizeof(text) - 1 && ((got = read(0, text + n, sizeof(text) - 1 - n)) > 0 || (got < 0 && errno == EINTR)))
        n += got > 0 ? (size_t)got : 0;
    text[n] = 0;
    ok = n < sizeof(text) - 1 && sscanf(text, "%63s %255s %255s", mode, inputs, outputs) == 3 && (strcmp(mode, "verify") == 0
         || strcmp(mode, "encode_small") == 0 || strcmp(mode, "encode_large") == 0
         || strcmp(mode, "decode_small") == 0 || strcmp(mode, "decode_large") == 0);
    explicit_bzero(text, sizeof(text));
    explicit_bzero(mode, sizeof(mode));
    for (i = 0; i < argc; i++)
        explicit_bzero(argv[i], strlen(argv[i]));
    for (e = environ; e && *e; e++)
        explicit_bzero(*e, strlen(*e));
    if (environ)
        environ[0] = NULL;
    if (!ok || argc != 1)
        die("usage", "execution, parameters « <mode> <inputs> <outputs> » on descriptor 0");
}

int main(int argc, char **argv)
{
    char p[4096], line[256], side, name[64];
    unsigned long long size;
    FILE *list;
    umask(0); /* the host (another user) must be able to erase what the harness writes */
    parameters(argc, argv);
    snprintf(p, sizeof(p), "%s/list", inputs);
    list = fopen(p, "r");
    if (!list)
        die("unreadable list", p);
    while (fgets(line, sizeof(line), list)) {
        if (sscanf(line, " %c %63s %llu", &side, name, &size) != 3)
            continue;
        if (side == 'a')
            encode_pack(name);
        else if (side == 'b')
            encode_file(name);
        else if (side == 'c')
            decode_pack(name);
        else if (side == 'd')
            decode_file(name);
    }
    fclose(list);
    return 0;
}
