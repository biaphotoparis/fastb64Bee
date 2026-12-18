#!/bin/sh
# Build of a variant (A = base, B = PR) of fastb64Bee, INSIDE the container without network.
# Run by the common judge: build.sh <sources> <base_tooling> <output>
#   <sources>         the variant's src/ and include/ files (read-only)
#   <base_tooling>    copy of the BASE: bee/judge/ and its headers in base/
#   <output>          writable folder: obj/ (one object per .c file of the project) and execution
# The harness is compiled with the BASE's header; only the variant's own .c files use the variant's headers.
set -eu
umask 000
sources="$1"
tooling="$2"
output="$3"
mkdir -p "$output/obj"
for c in "$sources"/src/*.c; do
    cc -O2 -g -std=gnu99 -I"$sources/include" -c "$c" -o "$output/obj/$(basename "$c" .c).o"
done
cc -O2 -g -std=gnu99 -Wall -Wextra -I"$tooling/base/include" "$tooling/bee/judge/execution.c" "$output"/obj/*.o -o "$output/execution"
echo "build done"
