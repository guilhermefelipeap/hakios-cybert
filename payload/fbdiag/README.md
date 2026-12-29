# fbdiag — Phase 2 AArch64 diagnostic payload (`cybert` / MT6897)

Minimal, read-only, freestanding AArch64 payload designed to be loaded by
Motorola's stock LK in place of a Linux kernel (`boot.img` header v4,
gzip-compressed ARM64 `Image`).

**Status:** off-device skeleton. Built and reviewed on host; **not** yet
run on the phone.

## What it does

1. Exposes a standard 64-byte ARM64 Linux `Image` header (`magic = "ARMd"`,
   `text_offset = 0`, `flags = 0xa`) matching `cybert`'s stock `boot.img`
   (`A171VVH.36-27`, `kernel_addr = 0x40000000` in `vendor_boot.img`).
2. Preserves `x0` (live FDT pointer passed by LK), masks interrupts,
   clears `.bss`, and initializes a 64 KiB internal stack.
3. Reads CPU/system state without modifying any storage or peripheral:
   - `CurrentEL`
   - `SCTLR_EL1` or `SCTLR_EL2` (matching current EL)
   - `MPIDR_EL1`
   - `MIDR_EL1`
   - `CNTFRQ_EL0`
   - FDT header validation (`0xd00dfeed`, `totalsize`, `version`)
   - Optional `GICR_TYPER` (`0x0c440008`, enabled via `-DFBDIAG_PROBE_GICR=1`)
4. Formats a structured ASCII report in memory (ready to be mirrored to
   framebuffer and/or a FDT-discovered `ramoops`/`pmsg` region once the
   live FDT layout is confirmed).
5. Returns automatically to Android via PSCI `SYSTEM_RESET` (`0x84000009`
   over `smc #0`), with a TOPRGU (`0x1c00a000`) software-reset fallback.

## Safety guarantees

- Never writes to UFS, GPT, `lk`, `dtbo`, `vbmeta`, `preloader`, `seccfg`,
  or slot B.
- Always terminates on its own and reboots back to Android.
- Contains zero Apple or vendor files.

## Building (Linux / WSL with LLVM)

Requires `clang`, `ld.lld`, `llvm-objcopy`, and `gzip`:

```sh
./build.sh
```

Outputs `build/Image` and `build/Image.gz`. Packing into an Android boot
v4 image with AVB footer and testing via `fastboot boot` (preferred,
RAM-only) or `boot_a` (with read-back `sha256`) is an explicit
owner-executed step.
