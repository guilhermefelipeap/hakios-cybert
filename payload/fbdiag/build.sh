#!/bin/sh
# Build the cybert Phase 2 diagnostic payload (off-device).
# Requires clang, ld.lld, llvm-objcopy, gzip.
set -eu

DIR="$(cd "$(dirname "$0")" && pwd)"
OUT="$DIR/build"
mkdir -p "$OUT"

CFLAGS="--target=aarch64-none-elf -ffreestanding -nostdlib -fno-builtin -fno-stack-protector -mgeneral-regs-only -O2 -Wall -Wextra"

clang $CFLAGS -c "$DIR/start.S" -o "$OUT/start.o"
clang $CFLAGS -c "$DIR/fbdiag.c" -o "$OUT/fbdiag.o"
ld.lld -T "$DIR/linker.ld" -nostdlib -o "$OUT/fbdiag.elf" "$OUT/start.o" "$OUT/fbdiag.o"
llvm-objcopy -O binary "$OUT/fbdiag.elf" "$OUT/Image"
gzip -9 -c "$OUT/Image" > "$OUT/Image.gz"

# Sanity-check ARM64 Linux Image magic ("ARMd" at offset 56)
MAGIC="$(dd if="$OUT/Image" bs=1 skip=56 count=4 2>/dev/null)"
if [ "$MAGIC" != "ARMd" ]; then
    echo "ERROR: ARM64 Image magic mismatch: $MAGIC" >&2
    exit 1
fi

ls -lh "$OUT/Image" "$OUT/Image.gz"
echo "fbdiag build OK (off-device)"
