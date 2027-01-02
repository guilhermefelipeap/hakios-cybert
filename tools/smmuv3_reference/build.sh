#!/usr/bin/env bash
# Build an independent Linux reference from an already available Linux tree.
# No sudo, network, host module loading or writes to the input source tree.
set -euo pipefail
umask 077
HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
[ "$#" = 1 ] || { echo "Usage: bash $0 /path/to/linux-source" >&2; exit 2; }
SRC="$(realpath "$1")"
[[ -f "$SRC/Makefile" && -f "$SRC/arch/arm64/configs/defconfig" && -x "$SRC/scripts/config" ]] || { echo 'Expected complete local Linux source checkout' >&2; exit 2; }
LLVM_PREFIX=${LLVM_PREFIX:-/usr/lib/llvm-20/bin/}
JOBS=${JOBS:-4}
[[ "$JOBS" =~ ^[1-8]$ ]] || { echo 'JOBS must be 1..8' >&2; exit 2; }
for tool in make flex bison bc perl python3; do command -v "$tool" >/dev/null || { echo "Missing: $tool" >&2; exit 2; }; done
for tool in clang ld.lld llvm-ar llvm-nm llvm-objcopy llvm-objdump llvm-readelf; do [[ -x "${LLVM_PREFIX}${tool}" ]] || { echo "Missing: ${LLVM_PREFIX}${tool}" >&2; exit 2; }; done
mkdir -p "$HOME/workspace"
OUT=$(mktemp -d "$HOME/workspace/cybert-smmuv3-linux-XXXXXXXX")
echo "Linux reference build: $OUT"
mkdir "$OUT/build" "$OUT/module"
cp "$HERE/Makefile" "$HERE/cybert_edu_dma.c" "$OUT/module/"
KMAKE=(make -C "$SRC" O="$OUT/build" ARCH=arm64 LLVM="$LLVM_PREFIX")
"${KMAKE[@]}" defconfig
CFG="$OUT/build/.config"
"$SRC/scripts/config" --file "$CFG" \
    -e MODULES -e BLK_DEV_INITRD -e PCI -e PCI_HOST_GENERIC \
    -e IOMMU_SUPPORT -e ARM_SMMU_V3 -e IOMMU_DEFAULT_DMA_STRICT \
    -e ARM64_4K_PAGES -e SERIAL_AMBA_PL011 -e SERIAL_AMBA_PL011_CONSOLE \
    -d DEBUG_INFO -e DEBUG_INFO_NONE -d DEBUG_INFO_BTF
"${KMAKE[@]}" olddefconfig
for sym in MODULES BLK_DEV_INITRD PCI PCI_HOST_GENERIC ARM_SMMU_V3 IOMMU_DMA ARM64_4K_PAGES SERIAL_AMBA_PL011 SERIAL_AMBA_PL011_CONSOLE; do
    grep -qx "CONFIG_${sym}=y" "$CFG" || { echo "Required built-in config absent: $sym" >&2; exit 1; }
done
# Build actual kernel first; modpost requires the matching symbol table.
"${KMAKE[@]}" -j"$JOBS" Image
if [[ ! -s "$OUT/build/Module.symvers" ]]; then
    "${KMAKE[@]}" -j"$JOBS" modules
fi
"${KMAKE[@]}" -j"$JOBS" M="$OUT/module" modules
test -s "$OUT/build/arch/arm64/boot/Image"
test -s "$OUT/module/cybert_edu_dma.ko"
sha256sum "$OUT/build/arch/arm64/boot/Image" "$OUT/module/cybert_edu_dma.ko" | tee "$OUT/inputs.sha256"
printf 'Kernel: %s\nModule: %s\n' "$OUT/build/arch/arm64/boot/Image" "$OUT/module/cybert_edu_dma.ko"
echo 'Build only. Never load this module on the host or physical phone. Run the isolated QEMU reference runner.'
