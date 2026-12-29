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

## Delta for cybert

- Motorola LK, not Lenovo: boot menu keys/timing, AVB strictness,
  vbmeta handling and `fastboot boot` support all unverified.
- Modem present (tablet had none): extra power/clock domains to
  leave alone safely in early payloads.
- Panel 2712x1220 pOLED + FocalTech touch vs tablet LCD + Novatek.
- Unlock gate differs: Val Protocol (patched LK) vs Lenovo's
  patched-LK unlock_critical flow. Ours is not attempted.

## Next buildable step (off-device)

Design the first diagnostic payload (fbdiag-style, from their
PORTING_MATRIX): entered from LK as a kernel image, prints EL,
SCTLR, MPIDR, CNTFRQ, GICR_TYPER and framebuffer info to screen and
ramoops, then PSCI SYSTEM_RESET back to Android. Buildable and
reviewable without the phone; flashing it still needs Guilherme's
explicit approval for that step, after unlock.
