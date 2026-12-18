#!/bin/sh
# The quick check a worker runs inside the sandbox: compile the library with the RFC 4648 tests and run them.
set -eu
d=$(mktemp -d)
cc -O2 -std=gnu99 -Wall -Wextra -Iinclude src/*.c tests/test_rfc4648.c -o "$d/test_rfc4648"
"$d/test_rfc4648"
rm -rf "$d"
