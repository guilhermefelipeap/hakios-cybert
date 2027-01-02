# Boot route research for cybert (2026-12-28)

> **Current recovery warning (2026-12-31):** Android reports slot A active. Read hashes of boot_b, init_boot_b and vendor_boot_b match zero-filled partitions. Slot B is not a verified recovery target. Historical flash/restore instructions below are suspended; do not execute them until recovery is reviewed. See [current recovery review](SLOT-RECOVERY-2026-12-31.md).

Research and off-device design. Nothing from this project has been
flashed to the phone. Update (2026-12-29): the owner unlocked the
bootloader and downloaded the exact `A171VVH.36-27` stock firmware
locally via Motorola Software Fix.

## The precedent that matters: same SoC, full system

A Lenovo TB375FC tablet (MediaTek MT6897, Dimensity 8300, Mali-G615 --
the same SoC/GPU family as cybert) ran iPadOS 17.7.11 user space on
XNU in Nov-Dec 2026, documented publicly with sources and logs:
https://github.com/otti83/hackiOS-TB375FC-pub

What it proves for cybert:

- Boot path: LK -> own loader -> UEFI (Mu-Silicium + DarwinBoot) ->
  XNU. Only `boot_a` was replaced; Android stayed intact.
- The loader is a fork of oosexgang/xnu-kernel-mtk-helio with
  `mt6897` and `mt6897-uefi` branches -- a MediaTek loader already
  exists for this SoC, it is not a Qualcomm-only world.
- 8 cores, cpufreq-hw, LVTS thermal guard, UFS HS-G4, GOP framebuffer
  with OVL flipping, Mali-G615 power/DVFS via GPUEB, CSF firmware,
  Mesa PanVK + Metal plug-in compositing the home screen at ~60 fps,
  touch, battery, backlight, RTC, Wi-Fi scan/association, Bluetooth
  up to HCI_Reset.
- Safety model worth copying: write only boot_a, read back and
  compare sha256, never touch lk/dtbo/vbmeta/preloader/seccfg/slot B,
  every test ends by itself (PSCI SYSTEM_RESET or TOPRGU watchdog)
  and returns to Android with logs kept.
- Project closed 2026-12-06, tablet back to stock locked Android.
  Apple/Lenovo files were not published; neither will ours be.

Other MediaTek references: malachite (MT6878) has working UEFI
(uefi-malachite, Mu-Silicium port) + UFS and loads the XNU rootfs,
boot image v4 flashed to boot_a; ruby (MT6877) reached SpringBoard
on the LK framebuffer. Mu-Silicium upstream has MediaTek platforms
(MT6735, MT6789, MT6769T) but no MT6897 target: the TB375FC work is
the MT6897 UEFI reference.

## The unlock gate on cybert

Motorola MediaTek devices do not unlock through the official flow.
The community Val Protocol (Maikyxd/val-protocol) lists XT2507-1
Moto Edge 60 Pro as affected/supported: it patches the stock `lk.img`
(LK cert exploit), flashes the patched LK, then
`fastboot oem unlock <key>` with a serial-derived key. Requirements
and risks, from the project and guides:

- Needs the exact stock firmware's lk.img (same version as installed;
  ours is A171VVH.36-27 RETBR, no public package found yet --
  Motorola Software Fix is the source).
- Unlocking factory-resets the phone. Backup must be verified first.
- Bootloader modification can permanently brick the device; warranty
  and Play Integrity consequences are expected.
- Pattern matching is per-LK: our exact LK may or may not match the
  analyzer signatures. Not verified, not attempted.

## Proposed route for cybert, in order

1. Recovery first: verify backup opens on the PC; confirm Motorola
   Software Fix recognises XT2507-1 RETBR A171VVH.36-27 and can fetch
   that firmware (also the source of stock lk.img/boot images).
2. Study the TB375FC sources off-device: loader branches, device
   repo layout, safety rules, what is SoC-shared vs Lenovo-specific
   (panel NT36532, PMICs, touch, battery gauge will differ on cybert).
3. Identify cybert board wiring from public sources: panel, touch
   controller/bus, PMIC, backlight, buttons, fingerprint, NFC.
4. Only with the owner's explicit approval for that step: unlock via
   Val Protocol, accepting factory reset and brick risk.
5. First on-device payload: diagnostic only, in boot_a, auto-return
   by watchdog/reset, read-back sha256, Android intact on slot B.
   No lk/dtbo/vbmeta/preloader/seccfg writes, ever.
6. Then loader -> UEFI -> XNU minimal (1 core, framebuffer), growing
   feature by feature as in the plan.

## Confirmed on-device fastboot facts (2026-12-30, read-only + RAM-only probe)

Verified directly on the owner's unlocked XT2507-1 RETBR in LK fastboot
(zero partitions written):

- `product`: `cybert`, `is-userspace`: `no`, `slot-count`: `2`
- `securestate`: `flashing_unlocked` (Motorola LK reports unlock under
  `securestate`, not `unlocked`)
- `current-slot`: `b` (active stock Android lives on slot `b`, leaving
  `boot_a` as the inactive test slot)
- `max-download-size`: `268435456` (256 MiB)
- `fastboot boot boot_fbdiag_avb.img`: transfer OK (16 KB), LK replies
  `(bootloader) command is not implemented!` — confirming `fastboot boot`
  is not supported on the tested Motorola MT6897 LK build. This does not
  establish a safe replacement partition. The active slot and recovery
  state must be checked again before any write.

The later 2026-12-31 timer-only probe also transferred successfully and
returned the same bootloader message. The final host OKAY does not establish
that the payload ran. No flash was requested in that probe. STATUS.md records
earlier physical tests involving boot_a and vbmeta_a; their current contents
remain unverified. Do not assume either slot is stock from these records.

## Open questions

- Which multi-source panel/touch pair is physically installed on this
  unit (CSOT NT37706 + Goodix GT9916S `spi2` CS0 vs. Tianma VT D6126A +
  FocalTech `spi2` CS1)?
- Whether the TB375FC loader/UEFI work can be reused under its terms
  for a Motorola board, and what must be rewritten.
