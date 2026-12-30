#!/bin/sh
# Build the cybert Phase 2 diagnostic payload (off-device).
# Usage:
#   ./build.sh         -> builds MT6897 device Image, Image.gz, and boot_fbdiag.img (v4)
#   ./build.sh --qemu  -> builds QEMU virt PL011 test Image.qemu
# Requires clang, ld.lld, llvm-objcopy, gzip, python3.
set -eu

DIR="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$DIR/../.." && pwd)"
cd "$DIR"
OUT="build"
mkdir -p "$OUT"

EXTRA_FLAGS=""
IMG_NAME="Image"
QEMU_MODE=0
TIMER_ONLY=0
if [ "${1:-}" = "--qemu" ]; then
    EXTRA_FLAGS="-DFBDIAG_QEMU_PL011=1"
    IMG_NAME="Image.qemu"
    QEMU_MODE=1
elif [ "${1:-}" = "--timer-only" ]; then
    EXTRA_FLAGS="-DFBDIAG_TIMER_ONLY=1"
    IMG_NAME="Image.timer5s"
    TIMER_ONLY=1
fi

CFLAGS="--target=aarch64-none-elf -ffreestanding -nostdlib -fno-builtin -fno-stack-protector -mgeneral-regs-only -mstrict-align -fpie -fvisibility=hidden -O2 -Wall -Wextra -Werror $EXTRA_FLAGS"

clang $CFLAGS -c "$DIR/start.S" -o "$OUT/start.o"
clang $CFLAGS -c "$DIR/fbdiag.c" -o "$OUT/fbdiag.o"
clang $CFLAGS -c "$DIR/fdt_mini.c" -o "$OUT/fdt_mini.o"
clang $CFLAGS -c "$DIR/fb_console.c" -o "$OUT/fb_console.o"
clang $CFLAGS -c "$ROOT/drivers/mt6897_timer.c" -o "$OUT/mt6897_timer.o"

OBJS="$OUT/start.o $OUT/fbdiag.o $OUT/fdt_mini.o $OUT/fb_console.o $OUT/mt6897_timer.o"
if [ "$QEMU_MODE" -eq 1 ]; then
    clang $CFLAGS -c "$ROOT/drivers/mt6897_gicv3.c" -o "$OUT/mt6897_gicv3.o"
    OBJS="$OBJS $OUT/mt6897_gicv3.o"
fi

ld.lld -T "$DIR/linker.ld" -pie --no-dynamic-linker --apply-dynamic-relocs -z notext -z norelro -nostdlib -o "$OUT/fbdiag.elf" $OBJS
llvm-objcopy -O binary "$OUT/fbdiag.elf" "$OUT/$IMG_NAME"

# Sanity-check ARM64 Linux Image magic ("ARMd" at offset 56)
MAGIC="$(dd if="$OUT/$IMG_NAME" bs=1 skip=56 count=4 2>/dev/null)"
if [ "$MAGIC" != "ARMd" ]; then
    echo "ERROR: ARM64 Image magic mismatch: $MAGIC" >&2
    exit 1
fi

if [ "$QEMU_MODE" -eq 0 ] && [ "$TIMER_ONLY" -eq 0 ]; then
    gzip -9 -c "$OUT/$IMG_NAME" > "$OUT/Image.gz"
    python3 "$DIR/pack_boot_v4.py" --kernel "$OUT/Image.gz" --out "$OUT/boot_fbdiag.img"
    python3 "$DIR/avb_footer.py" --in "$OUT/boot_fbdiag.img" --out "$OUT/boot_fbdiag_avb.img"
    ls -lh "$OUT/Image" "$OUT/Image.gz" "$OUT/boot_fbdiag.img" "$OUT/boot_fbdiag_avb.img"
elif [ "$TIMER_ONLY" -eq 1 ]; then
    gzip -9 -c "$OUT/$IMG_NAME" > "$OUT/Image.timer5s.gz"
    python3 "$DIR/pack_boot_v4.py" --kernel "$OUT/Image.timer5s.gz" --out "$OUT/boot_fbdiag_timer5s.img"
    python3 "$DIR/avb_footer.py" --in "$OUT/boot_fbdiag_timer5s.img" --out "$OUT/boot_fbdiag_timer5s_64m.img" --partition-size 67108864
    ls -lh "$OUT/boot_fbdiag_timer5s_64m.img"
else
    ls -lh "$OUT/$IMG_NAME"
fi

echo "fbdiag build OK ($IMG_NAME)"
