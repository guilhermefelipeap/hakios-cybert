#!/bin/sh
# Build the cybert MT6897 stage-1 chainloader (off-device).
# Usage:
#   ./build.sh         -> builds MT6897 device stage1.Image, stage1.Image.gz, boot_stage1.img
#   ./build.sh --qemu  -> builds QEMU virt PL011 test stage1.qemu
set -eu

DIR="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$DIR/../.." && pwd)"
cd "$DIR"
OUT="build"
mkdir -p "$OUT"

EXTRA_FLAGS=""
IMG_NAME="stage1.Image"
BOOT_IMG_NAME="boot_stage1.img"
QEMU_MODE=0
EFI_PATH=""
PAYLOAD_PATH=""
while [ "$#" -gt 0 ]; do
    case "$1" in
        --qemu)
            EXTRA_FLAGS="$EXTRA_FLAGS -DSTAGE1_QEMU_PL011=1"
            IMG_NAME="stage1.qemu"
            QEMU_MODE=1
            shift
            ;;
        --with-efi)
            EFI_PATH="$2"
            EXTRA_FLAGS="$EXTRA_FLAGS -DSTAGE1_EMBEDDED_EFI=1"
            BOOT_IMG_NAME="boot_xnu_loader.img"
            shift 2
            ;;
        --with-payload)
            PAYLOAD_PATH="$2"
            EXTRA_FLAGS="$EXTRA_FLAGS -DSTAGE1_EMBEDDED_PAYLOAD=1"
            BOOT_IMG_NAME="boot_xnu_cybert.img"
            shift 2
            ;;
        *)
            echo "Unknown arg: $1" >&2
            exit 1
            ;;
    esac
done

CFLAGS="--target=aarch64-none-elf -ffreestanding -nostdlib -fno-builtin -fno-stack-protector -mgeneral-regs-only -mstrict-align -fpie -fvisibility=hidden -O2 -Wall -Wextra -Werror $EXTRA_FLAGS"

clang $CFLAGS -c "$DIR/start.S" -o "$OUT/start.o"
clang $CFLAGS -c "$DIR/stage1.c" -o "$OUT/stage1.o"
clang $CFLAGS -c "$ROOT/payload/fbdiag/fdt_mini.c" -o "$OUT/fdt_mini.o"
clang $CFLAGS -c "$ROOT/payload/fbdiag/fb_console.c" -o "$OUT/fb_console.o"
clang $CFLAGS -c "$ROOT/drivers/mt6897_toprgu.c" -o "$OUT/mt6897_toprgu.o"
clang $CFLAGS -c "$ROOT/drivers/mt6897_psci.c" -o "$OUT/mt6897_psci.o"
clang $CFLAGS -c "$ROOT/drivers/mt6897_timer.c" -o "$OUT/mt6897_timer.o"

OBJS="$OUT/start.o $OUT/stage1.o $OUT/fdt_mini.o $OUT/fb_console.o $OUT/mt6897_toprgu.o $OUT/mt6897_psci.o $OUT/mt6897_timer.o"
if [ -n "$EFI_PATH" ]; then
    clang $CFLAGS -c "$DIR/pe_loader.c" -o "$OUT/pe_loader.o"
    clang $CFLAGS -c "$DIR/uefi_shim.c" -o "$OUT/uefi_shim.o"
    cat > "$OUT/embedded_efi.S" <<EOF
    .section .rodata
    .balign 16
    .global embedded_efi_start
    .global embedded_efi_end
embedded_efi_start:
    .incbin "$EFI_PATH"
embedded_efi_end:
EOF
    clang $CFLAGS -c "$OUT/embedded_efi.S" -o "$OUT/embedded_efi.o"
    OBJS="$OBJS $OUT/pe_loader.o $OUT/uefi_shim.o $OUT/embedded_efi.o"
fi
if [ -n "$PAYLOAD_PATH" ]; then
    cat > "$OUT/embedded_payload.S" <<EOF
    .section .rodata
    .balign 16
    .global embedded_payload_start
    .global embedded_payload_end
embedded_payload_start:
    .incbin "$PAYLOAD_PATH"
embedded_payload_end:
EOF
    clang $CFLAGS -c "$OUT/embedded_payload.S" -o "$OUT/embedded_payload.o"
    OBJS="$OBJS $OUT/embedded_payload.o"
fi
if [ "$QEMU_MODE" -eq 1 ]; then
    clang $CFLAGS -c "$DIR/qemu_stage2_stub.S" -o "$OUT/qemu_stage2_stub.o"
    OBJS="$OBJS $OUT/qemu_stage2_stub.o"
fi

ld.lld -T "$DIR/linker.ld" -pie --no-dynamic-linker --apply-dynamic-relocs -z notext -z norelro -nostdlib -o "$OUT/stage1.elf" $OBJS
llvm-objcopy -O binary "$OUT/stage1.elf" "$OUT/$IMG_NAME"

MAGIC="$(dd if="$OUT/$IMG_NAME" bs=1 skip=56 count=4 2>/dev/null)"
if [ "$MAGIC" != "ARMd" ]; then
    echo "ERROR: ARM64 Image magic mismatch: $MAGIC" >&2
    exit 1
fi

if [ "$QEMU_MODE" -eq 0 ]; then
    gzip -9 -c "$OUT/$IMG_NAME" > "$OUT/stage1.Image.gz"
    python3 "$ROOT/payload/fbdiag/pack_boot_v4.py" \
        --kernel "$OUT/stage1.Image.gz" --out "$OUT/$BOOT_IMG_NAME"
    ls -lh "$OUT/$IMG_NAME" "$OUT/stage1.Image.gz" "$OUT/$BOOT_IMG_NAME"
else
    ls -lh "$OUT/$IMG_NAME"
fi

echo "stage1 build OK ($IMG_NAME)"
