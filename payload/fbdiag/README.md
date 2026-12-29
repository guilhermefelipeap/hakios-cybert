# fbdiag — Phase 2 AArch64 diagnostic payload (`cybert` / MT6897)

Minimal, read-only, freestanding AArch64 payload designed to be loaded by
Motorola's stock LK in place of a Linux kernel (`boot.img` header v4,
gzip-compressed ARM64 `Image`).

**Status:** off-device build + host unit tests + QEMU `virt` AArch64 boot
verified in CI; **not** yet run on the physical phone.

## Components

- `start.S` — 64-byte ARM64 Linux `Image` header (`magic = "ARMd"`,
  `text_offset = 0`, `flags = 0xa`) matching `cybert`'s stock `boot.img`
  (`A171VVH.36-27`, `kernel_addr = 0x40000000` in `vendor_boot.img`),
  preserves `x0` (FDT), clears `.bss`, sets 64 KiB stack, invokes `fbdiag_main`.
- `fdt_mini.c` / `fdt_mini.h` — freestanding FDT walker extracting
  `/chosen` `bootargs`, `/memory`, `/reserved-memory` (`ramoops`/`pstore`/`mrdump`),
  and `simple-framebuffer` nodes from the live FDT in `x0`.
- `fb_console.c` / `fb_console.h` — freestanding 8x8 scaled XRGB8888
  framebuffer text renderer.
- `fbdiag.c` — reads `CurrentEL`, `SCTLR_EL1/2`, `MPIDR_EL1`, `MIDR_EL1`,
  `CNTFRQ_EL0`, optional `GICR_TYPER` (`-DFBDIAG_PROBE_GICR=1`), formats
  an ASCII report, mirrors it to any FDT-discovered `pstore`/`ramoops`
  and framebuffer with `dc cvac` cache clean, and exits via PSCI
  `SYSTEM_RESET` (`0x84000009` via `smc #0`) with TOPRGU (`0x1c00a000`)
  fallback.
- `pack_boot_v4.py` — packs `build/Image.gz` into an Android boot v4 image
  (`build/boot_fbdiag.img`) matching `cybert`'s stock `boot.img` header.

## Safety guarantees

- Never writes to UFS, GPT, `lk`, `dtbo`, `vbmeta`, `preloader`, `seccfg`,
  or slot B.
- Always terminates on its own and reboots back to Android.
- Contains zero Apple or vendor files.

## Building and testing (Linux / CI)

```sh
# 1. Host unit tests (fdt_mini + fb_console)
clang -Wall -Wextra -o /tmp/t_fbdiag tests/test_fbdiag_host.c fdt_mini.c fb_console.c && /tmp/t_fbdiag

# 2. Device build (Image, Image.gz, boot_fbdiag.img v4)
sh build.sh

# 3. QEMU virt AArch64 boot verification
sh build.sh --qemu
qemu-system-aarch64 -machine virt -cpu cortex-a76 -m 512M -nographic \
  -no-reboot -kernel build/Image.qemu -append "cybert_qemu_test=1"
```
