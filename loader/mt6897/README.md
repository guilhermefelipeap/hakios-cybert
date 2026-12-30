# MT6897 Chainloader & UEFI Handoff (`cybert`)

Design contract and stage-1 structures for the `cybert` (Motorola Edge 60 Pro,
MT6897 / Dimensity 8350 Extreme) boot chain:

```text
BROM -> preloader -> Motorola stock LK (boot_a / fastboot boot)
  -> stage1 chainloader (ARM64 Image.gz, loaded at 0x40000000, x0 = live FDT)
  -> UEFI FD (Mu-Silicium MT6897 port + DarwinBoot)
  -> HakiOS XNU kernel + board package (boards/cybert)
```

## Confirmed physical layout (`A171VVH.36-27` stock headers + `boards/cybert/soc.dtsi`)

| Region / Block | Physical Address / Size | Source |
| --- | --- | --- |
| `boot_a` / `boot_b` partition | 64 MiB each (UFS 4096 B blocks) | `PGPT` |
| `pstore` / `expdb` partitions | 133 MiB / 128 MiB | `PGPT` |
| Kernel load base (`kernel_addr`) | `0x40000000` (`text_offset = 0`) | `vendor_boot.img` v4 |
| DTB load base (`dtb_addr`) | `0x47c80000` (~400 KiB container) | `vendor_boot.img` v4 |
| Ramdisk load base (`ramdisk_addr`) | `0x66f00000` | `vendor_boot.img` v4 |
| SoC I/O window | `0x0c000000` + `0x12000000` | `boards/cybert/soc.dtsi` |
| GICv3 distributor / redistributor | `0x0c400000` / `0x0c440000` (size `0x200000`) | `boards/cybert/soc.dtsi` |
| TOPRGU watchdog | `0x1c00a000` (auto-return mode `0x2200007d`) | TB375FC + `soc.dtsi` |
| UFS (`ufshci`) / USB (`ssusb`) | `0x112b0000` / `0x11201000` | `soc.dtsi` + cmdline |
| Display DSI / OVL | `0x1400d000` / `0x14402000` | `CYBERT-WIRING.md` |

## Handoff invariants (must hold before jumping to UEFI / XNU)

1. **Watchdog armed**: `mt6897_toprgu_arm(MT6897_TOPRGU_BASE, 30)` keeps a hard
   auto-return deadline to Android if any downstream stage hangs.
2. **Live FDT preserved**: copy or record the FDT pointer passed in `x0` before
   decompressing the UEFI FD so `chosen/bootargs`, `memory`, `reserved-memory`,
   and framebuffer addresses remain intact.
3. **Modem & reserved CMA untouched**: never overwrite `ccci` modem or `ssmr`
   reserved-memory regions advertised in the live FDT.
4. **Boot-image budget**: single `boot_a` image must stay well under 64 MiB
   (including AVB footer) so stock LK accepts it without touching `lk`, `dtbo`,
   `vbmeta`, `preloader`, `seccfg`, or slot B.
5. **Dual-boot safety**: stage-1 never writes to UFS; persistent storage starts
   only in Phase 5 inside a GPT-bounded `darwin` partition.

## Status

- `handoff.h`: defines the binary handoff record (`CYB1`) passed from stage-1 to UEFI/diag.
- `start.S`, `stage1.c`, `linker.ld`, `build.sh`: freestanding AArch64 stage-1
  chainloader that arms `mt6897_toprgu_arm(30 s)` on device builds, parses the
  live FDT in `x0` into `struct cybert_handoff`, validates any attached UEFI FD
  (`_FVH` header), and safely returns via PSCI/TOPRGU when no UEFI FD is present.
  Verified in CI with `qemu-system-aarch64` (`-machine virt -cpu cortex-a76`).
- Next milestone: populate `fb_base`/`fb_stride`/`pstore_base` from the first
  real `fbdiag` run on `cybert`, then attach the Mu-Silicium MT6897 UEFI FD.
