# Recovery plan for cybert (draft, 2026-12-28)

> **Current recovery warning (2026-12-31):** Android reports slot A active. Read hashes of boot_b, init_boot_b and vendor_boot_b match zero-filled partitions. Slot B is not a verified recovery target. Historical flash/restore instructions below are suspended; do not execute them until recovery is reviewed. See [current recovery review](SLOT-RECOVERY-2026-12-31.md).

Adapted from the TB375FC recovery procedure
(otti83/hackiOS-TB375FC-pub docs/RECOVERY.md), which succeeded on
real MT6897 hardware. Nothing here has been run on the phone; this
is the plan that must be verified before any unlock or flash.

## Iron rules (copied in spirit)

- Recovery writes only an image that boots Android. Never chain a
  test image onto a recovery entry.
- Next test image only after Android is back and the owner approves
  again.
- Write only boot_a; read back and compare sha256. Never lk, dtbo,
  vbmeta, preloader, seccfg or slot B (except the one approved
  unlock step, if it ever happens).
- Every test ends by itself: PSCI SYSTEM_RESET or TOPRGU watchdog
  returns to Android with logs kept.

## Two recovery paths to verify for cybert

A. Fastboot from the LK boot menu. LK lives outside boot_a, so the
   menu should appear even with a broken boot_a. Verify on cybert:
   button combination, menu entries, USB ids, whether fastboot is
   visible to the PC while locked (read-only getvar only).
B. BROM via mtkclient, with the correct DA/auth/preloader for
   MT6897 Motorola. Verify: does BROM accept a DA on this unit, or
   is SLA/DAA enforced? This decides if B is real or theoretical.

## Before any invasive step

1. Backup verified open on the PC (not just present).
2. Motorola Software Fix recognises XT2507-1 RETBR A171VVH.36-27
   and can fetch that exact firmware (source of stock boot/lk).
3. Stock boot_a image archived with sha256, head/tail cuts made.
4. Fastboot read-only checks recorded (current-slot, unlocked,
   product) -- only with the owner present and approving.
5. the owner's explicit approval for the unlock step itself,
   knowing it factory-resets and can brick.

## Open questions

- Motorola LK boot menu behaviour vs Lenovo's (timing, keys).
- BROM DA acceptance on retail Motorola MT6897.
- Whether `fastboot boot` (RAM-only) works once unlocked, avoiding
  boot_a writes for early diagnostics.
