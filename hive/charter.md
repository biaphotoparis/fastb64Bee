# fastb64Bee: the charter

## 1. What the project is, in its architect's words

**Progress.** Base64 encoding and decoding that is faster, with exactly the same results byte for byte. The speed is
measured by the judge, never by a person's stopwatch.

**How a machine checks it.** The judge builds the tip (A) and a candidate (B) and runs both on inputs it draws at each
judgement. B's outputs must be A's, byte for byte, including its refusals: a text A refuses to decode, B refuses. The
judge also holds A to its own reference (Python's standard library), so a wrong tip is a failure of the judge, never
of a candidate. Speed is the processor time of each of four cases, measured beside A's over repeated runs, and the
instruction count under Valgrind, which is exact.

**Whose right.** All the code is the architect's own (biaphotoparis); the licence is MIT. The repository is public.

**What the library is.** Standard base64 (RFC 4648, section 4), alphabet `A-Za-z0-9+/`, `=` padding. `fb64_decode`
refuses a length that is not a multiple of 4, a character outside the alphabet, `=` anywhere but the last one or two
positions, and non-zero unused bits. That behaviour is the specification: a candidate keeps it exactly.

## 2. The four cases

Each is a case of the judge, with its own figure (`throughput_<case>`, `gain_instructions_<case>`), so that a gain on
one never pays for another:

| case | what it measures |
| --- | --- |
| `encode_small` | many messages of 0 to 96 bytes, encoded one call each |
| `encode_large` | files of 4 to 8 MB, encoded in one call |
| `decode_small` | many texts of 0 to 128 characters, decoded one call each |
| `decode_large` | texts of about 5 to 11 MB, decoded in one call |

Both sizes matter to the architect. A task names the cases its subject is about; no task asks a gain on the sum.

## 3. Where the work is

Two source files, so that two members can work at once: `src/encode.c` (encoding) and `src/decode.c` (decoding). The
public header `include/fastb64.h` and the tests are protected. The starting point is a plain, correct version: one
table lookup per character, no vectorisation. Measured figures, with their date and machine, come with the first
measurement (step 2 of the architect's path) and are written here when they exist.

## 4. Directions, in order

1. Encoding: process three bytes per step with fewer branches; a 4096-entry table for pairs of characters.
2. Decoding: a lookup table of 256 entries in place of the `value_of` branches; validate four characters at once;
   move the error check out of the hot loop (an exact refusal at the end, the same one).
3. Small messages: no setup cost per call; the tail (the last 1 or 2 bytes) handled without a loop.
4. Wider steps: 64-bit loads and stores (portable code, no assembly, no intrinsics a compiler may not have).

## 5. What is never a task

- A change of what the library accepts or refuses, or of its output (the judge refuses it anyway).
- A change of the header's functions or their meaning.
- Code that calls the clock, other processes, the environment or system calls, or that recognises the judge's inputs.
- Assembly or compiler-specific intrinsics: the project builds with a plain C compiler (`cc -O2 -std=gnu99`).
- Anything under `bee/`, `tests/`, `hive/` or `.github/`.
