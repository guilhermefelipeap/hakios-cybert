# Phase 2 Safe Runbook — Motorola Edge 60 Pro (`cybert`, XT2507-1)

> **Current recovery warning (2026-12-31):** Android reports slot A active. Read hashes of boot_b, init_boot_b and vendor_boot_b match zero-filled partitions. Slot B is not a verified recovery target. Historical flash/restore instructions below are suspended; do not execute them until recovery is reviewed. See [current recovery review](SLOT-RECOVERY-2026-12-31.md).

Executed **exclusively by the device owner** on the unlocked Edge 60 Pro
(`A171VVH.36-27`, RETBR). Keep the exact stock firmware (`boot.img`,
`vendor_boot.img`, etc.) in `C:\ProgramData\RSA\Download\RomFiles\...`
and never commit any vendor file or device identifier to Git.

## Iron safety rules

1. Start with **read-only** `adb` and `fastboot getvar` checks only.
2. Prefer **`fastboot boot`** (RAM-only, zero flash writes) before ever
   considering a `boot_a` write.
3. Never touch `lk`, `dtbo`, `vbmeta`, `preloader`, `seccfg`, or slot B.
4. Every diagnostic image must terminate on its own (PSCI `SYSTEM_RESET`
   + TOPRGU fallback) and return cleanly to Android.

---

## Step 1 — Read-only hardware & slot inventory (while booted in Android)

```powershell
# Confirm active slot and build
adb shell getprop ro.boot.slot_suffix
adb shell getprop ro.build.display.id

# Identify which multi-source panel/touch pair is physically installed
# (CSOT NT37706 + Goodix GT9916S SPI0 vs Tianma VT D6126A + FocalTech SPI1)
adb shell "cat /proc/cmdline"
adb shell "ls /sys/class/touchscreen /sys/devices/platform/soc 2>/dev/null"
```

Record only non-identifying hardware facts (panel name, touch IC, slot `_a`/`_b`).
**Do not** paste serial numbers, IMEI, or MAC addresses into GitHub.

---

## Step 2 — Read-only Fastboot checks (LK menu)

Reboot into bootloader (`adb reboot bootloader`), then run read-only queries:

```powershell
fastboot getvar product
fastboot getvar current-slot
fastboot getvar unlocked
fastboot getvar is-userspace
```

Confirm:
- `product` is `cybert`
- `unlocked` is `yes`
- Note whether `current-slot` is `a` or `b`

---

## Step 3 — First diagnostic run (RAM-only `fastboot boot`, zero flash writes)

On the tested cybert LK, `fastboot boot` returned
`(bootloader) command is not implemented!` after transfer. See
BOOT-ROUTE.md. A final host OKAY does not prove execution. Skip repeated
boot attempts on this build. The instructions below describe the original
diagnostic path for a bootloader that implements the command. Any partition
write requires a separate review of current slot, backups and recovery.

1. Download the **`fbdiag-cybert-boot-v4`** artifact from the latest green
   GitHub Actions run (`guilhermefelipeap/hakios-cybert/actions`).
2. Verify `SHA256SUMS` locally before running:

```powershell
Get-FileHash .\boot_fbdiag_avb.img -Algorithm SHA256
Get-FileHash .\boot_fbdiag.img -Algorithm SHA256
```

3. Attempt RAM-only boot (tries `boot_fbdiag_avb.img` first because Motorola
   MT6897 LK validates AVB footers):

```powershell
fastboot boot .\boot_fbdiag_avb.img
```

### Expected outcomes
- **Case A (`fastboot boot` accepted & executes):**
  - If LK advertises a framebuffer in FDT, `fbdiag` displays green diagnostic
    text for 5 s and automatically reboots back to Android.
  - Even without framebuffer display, `fbdiag` writes its report to any
    FDT-advertised `ramoops`/`pstore` region and returns automatically to Android.
  - Back in Android, check `adb shell ls /sys/fs/pstore` for logs.
- **Case B (`fastboot boot` rejected by Motorola LK):**
  - The phone stays in fastboot and nothing was written.
  - Record the exact fastboot error message; only then decide (in a separate
    explicit step) whether to test via `boot_a` with stock `boot.img` backup
    and read-back `sha256` verification.

---

## Emergency recovery (returns to stock Android immediately)

If a future `boot_a` test ever fails to return on its own:

1. Hold **Power + Volume Down** to enter the LK fastboot menu (LK is never
   modified and remains intact).
2. Flash back the exact local stock `boot.img` from Motorola Software Fix:

```powershell
fastboot flash boot_a "C:\ProgramData\RSA\Download\RomFiles\CYBERT_G_SYS_A171VVH.36_27_subsidy_DEFAULT_regulatory_DEFAULT_cid50_CFC.xml\boot.img"
fastboot reboot
```
