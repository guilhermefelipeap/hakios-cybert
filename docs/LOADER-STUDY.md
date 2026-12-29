# Loader study (2026-12-29)

The upstream loader repo (oosexgang/xnu-kernel-mtk-helio) is not
publicly cloneable today (auth required); the TB375FC publication
carries its mt6897 / mt6897-uefi changes as patches plus a full
handoff, which is enough to design against.

## Proven architecture on MT6897

power -> BROM -> preloader -> stock LK reads boot_a
  -> loader (LK starts it as a "Linux kernel"; unpacks UEFI at EL2)
  -> UEFI (Mu-Silicium FD + DarwinBoot)
  -> XNU + drivers -> launchd -> iPadOS user space

- boot_a (64 MiB) holds one image: loader + payload (UEFI, XNU,
  boot-args, GPU add-on). Android partitions untouched; Android is
  the recovery/work environment.
- boot-args under 1000 bytes (LK menu limit); payload kernel field
  at most ~54 MB.
- Logs return via pmsg/ramoops (512 KiB ring) collected in Android.
- Watchdog: TOPRGU MODE 0x2200007D (preloader's value); 0x81 hangs.
- Missing vbmeta in the image caused LK boot loop: the image must
  carry its AVB footer/vbmeta correctly for the stock LK.

## Exact stock boot image layout (`A171VVH.36-27`, inspected locally 2026-12-29)

From read-only header inspection of the owner's local stock firmware
(files stay local, never committed):

- `boot.img` (64 MiB, `boot_a`/`boot_b` 64 MiB in PGPT, 4096-byte UFS blocks):
  Android boot header v4 (`hdr_size=1584`, `ramdisk_size=0`, empty cmdline),
  followed by a gzip-compressed ARM64 Linux `Image` (`magic=ARMd`,
  `text_offset=0x0`, `flags=0xa`), with an AVB v1.0 footer (`AVBf`).
- `vendor_boot.img` (64 MiB): `VNDRBOOT` v4 (`page_sz=4096`,
  `kernel_addr=0x40000000`, `ramdisk_addr=0x66f00000`,
  `dtb_addr=0x47c80000`, `dtb_sz=399958`, cmdline `bootopt=64S3,32N2,64N2`).
- `PGPT` confirms `pstore` (133 MiB) and `expdb` (128 MiB) partitions;
  base DTB references `mrdump` and `mtkfb` (no static `ramoops` node),
  so early payloads must parse the live FDT pointer passed in `x0`
  rather than assuming a fixed ramoops address.

## Delta for cybert

- Motorola LK, not Lenovo: boot menu keys/timing, AVB strictness,
  vbmeta handling and `fastboot boot` support all unverified.
- Modem present (tablet had none): extra power/clock domains to
  leave alone safely in early payloads.
- Panel 2712x1220 pOLED (CSOT NT37706 + Goodix SPI or Tianma VT D6126A
  + FocalTech I2C) vs tablet LCD + Novatek.
- Unlock gate: owner unlocked the bootloader on 2026-12-29.

## Next buildable step (off-device)

`payload/fbdiag/` carries the initial AArch64 diagnostic payload
skeleton: entered from LK as an ARM64 `Image` (`x0` = FDT), captures
`CurrentEL`, `SCTLR`, `MPIDR`, `CNTFRQ`, `MIDR`, `GICR_TYPER` and FDT
header/size into a structured report buffer, and exits via PSCI
`SYSTEM_RESET` (with TOPRGU fallback) back to Android. Buildable and
reviewable off-device; flashing or `fastboot boot` remains an explicit
owner-executed step.
