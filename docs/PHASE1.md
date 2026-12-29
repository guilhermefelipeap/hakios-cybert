# Phase 1 — reproduce the base off-device (QEMU / host)

Started: 2026-12-28, after Guilherme authorized "Começa a Fase 1 no QEMU".
Rule: nothing on the phone, no IPSW / Apple firmware / vendor files downloaded,
nothing published yet.

Target: Motorola Edge 60 Pro `XT2507-1` RETBR, MT6897, Mali-G615,
Android 17 `A171VVH.36-27`, locked bootloader.

## Upstream clones (local only, git-ignored under `upstream/`)

| Repository | Commit cloned (shallow, `--depth 1`) | Date | Subject |
| --- | --- | --- | --- |
| `oosexgang/hakios-xnu-kernel` | `af2c28996adea7dabcc63fe323a8170e1e8b9dd3` | 2026-12-19 | Merge PR #72 (boards/external-packages) |
| `Scion-Project/scion-kernel` | `00d42ed413d2683aa591f801abf581af106f48d6` | 2026-12-26 | Pixel 10: seven more questions for the GPU's first day (#1160) |

Both clones succeeded. `.gitignore` now excludes `upstream/`.

## What the docs say can be reproduced without proprietary files

### HakiOS (`Documentation/building.md`, `Documentation/qemu.md`)

| Step | Official command | Needs | Proprietary? |
| --- | --- | --- | --- |
| Host checks | `make check` | C compiler, Python 3.12+, git; optional `gcc-aarch64-linux-gnu`, `qemu-user`, `shellcheck`, `clang`, `lld` | No |
| Loader | `arch/arm64/boot/build.sh` | `clang`, `lld` | No (boards present only; with no device package, only the emulator board) |
| Kernel | `kernel/build.sh` / `make kernel-check` | clang ≥19, Mach-O tools (theos cctools **or** LLVM `ld64.lld` etc.), **headers of `iPhoneOS16.5.sdk`** (`DARWIN_SDK`), flex/bison/m4/autoconf/automake/gawk/perl/xz | SDK headers are Apple's; fetched via theos `sdks` repo (233 MB sparse) — not an IPSW, but still Apple material |
| Kernel in QEMU | `make qemu` | `qemu-system-arm`, `qemu-efi-aarch64`, kernel above | Root is repo programs only; "nothing of Apple's beyond the kernel's own sources" |
| Darwin images / phone boot | `darwin/userland/inj26.sh`, `root26-darwin.sh`, `./bench …` | Apple's IPSW + phone + unpublished team tree parts | **Yes — out of scope here** |

Documented QEMU result (upstream, 2026-11-16): LLVM-linked kernel boots under
UEFI + loader on QEMU `virt` to its own shell, 34 tests / 1477 checks, 1 and
several CPUs. That is upstream's claim, **not yet reproduced here**.

### Scion (`README.md`, `docs/getting-started/qemu.md`)

| Step | Official command | Needs | Proprietary? |
| --- | --- | --- | --- |
| Doctor | `make doctor` | — | No |
| Open kernel in QEMU | `make qemu-open` | QEMU; `tools/hakios-device.py sync` optional for this | No: "nothing of Apple's and nothing of any phone's" |
| Darwin in QEMU | `sysimage/unpack.sh <IPSW>`, `REST=1 userland/build.sh`, `make loader`, `qemu/run-darwin.sh` | Own iPhone10,3/10,6 16.5 IPSW, ~12 GB disk, 7 GB guest RAM | **Yes — out of scope here** |
| Phone install | scion-installer / TWRP | Unlocked bootloader, own IPSW | **Yes — out of scope here** |

Scion's `mali-metal/` is M0/M1 desk work for the Galaxy S9's **Mali-G72
(Bifrost v6, job manager)**, host-tested, off everywhere. It is a reference for
Metal-object/encoder design, **not** a Mali-G615 (Valhall, CSF) driver.

## Local toolchain check (2026-12-28)

- 4 CPUs, ~7.8 GiB RAM total (little free at check time), ~147 GB disk free.
- Present: `clang` 23.1.8, `gcc` 13.3, `make`, `cmake`, `python3` 3.12.3,
  `perl`, `gawk`, `lld`, `/usr/lib/llvm-23/bin/ld64.lld`.
- Missing: `qemu-system-aarch64`, `qemu-aarch64` (user), `gcc-aarch64-linux-gnu`,
  `shellcheck`, `flex`, `bison`, `dtc`, `llvm-libtool-darwin` on PATH, `~/theos`,
  iPhoneOS SDK headers.
- No system packages were installed.

## Attempted build/test — blocked before execution

No upstream code was compiled or run in this session. The clone result was
flagged by an execution-risk check: processing/running that freshly cloned
content can execute code (build scripts, hooks, filters), so it must not be
built, tested, imported or sourced until Guilherme explicitly approves going
ahead after that warning. Reading the documentation as plain text was done;
that is all that is claimed here.

So, honestly: **nothing has compiled or booted locally yet.** The smallest
documented no-proprietary steps, once approved and once QEMU exists, are:

1. HakiOS `make check` (host tests; optional deps missing only reduce coverage).
2. HakiOS loader build `arch/arm64/boot/build.sh` (clang+lld present).
3. Scion `make doctor`, then `make qemu-open` (needs `qemu-system-aarch64` +
   AArch64 UEFI firmware, neither present; prefer a workspace-local QEMU over
   system packages, per project rule).
4. HakiOS `make kernel-check` + `make qemu` additionally needs flex/bison and
   the iPhoneOS16.5 SDK headers — a decision for Guilherme, since those headers
   are Apple material even though no IPSW is involved.

## Map: common vs Qualcomm vs new MT6897/Mali layer

### Reusable common core
- XNU port itself (HakiOS: xnu-12377 Darwin 26/27; Scion fork also xnu-8796
  iOS 16.5 line), loader/UEFI boot path, board-package mechanism
  (`tools/boards.py new/check/doctor/status`, `soc.dtsi` + `board.dts`),
  APFS/ramfs, IOKit replacements, AMFI replacement, QEMU `virt` board and
  host/QEMU test harnesses, defconfig/Kconfig driver selection.
- Porting flow is explicitly: live device tree → board package → Mu-Silicium
  UEFI port → loader framebuffer → kernel in QEMU → first RAM boot
  (`phone_first`, one core, software rendering) → enable features one by one.
  Nothing writes storage in that flow; reboot returns to Android.

### Qualcomm-specific (does not transfer to MT6897)
- `drivers/board/` Snapdragon-common set: PMIC SPMI arbiter + PON keys/RTC,
  TSENS thermal, EPSS/OSM cpufreq, RPMh DDR votes + cmd-db, TLMM pinctrl,
  qcom clock controllers (GCC/DISPCC/GPUCC), GENI/QUP serial engines,
  SMEM/SMP2P/GLINK/QRTR/IPCC, ath11k Wi-Fi, Adreno GPU + Arcturus/Metal path,
  Mu-Silicium UEFI targets and `bench` fastboot flow as documented for
  Qualcomm boards.

### Scion references that help but are not MT6897 support
- Exynos 9810 (S9) SoC layer and Mali-G72 work prove a non-Qualcomm family is
  possible and give Metal-object/encoder structure; G72 is Bifrost/job-manager,
  G615 is Valhall/CSF — different command submission.
- `socs/` has Exynos and Google Tensor families only; no MediaTek family.

### New layer `cybert`/MT6897 will need
- Board package from the live `cybert` device tree (later, read-only collection;
  not done yet) + MT6897 `soc.dtsi`: GIC, timers, PSCI/SMP, memory map,
  framebuffer, I/O window.
- Boot path without Mu-Silicium-for-Qualcomm: UEFI/loader bring-up for
  MediaTek LK/preloader environment, respecting the locked bootloader —
  temporary RAM boot only, and only with separate authorization.
- Drivers: MediaTek pinctrl/GPIO, clocks/power domains, PMIC (MT636x-class,
  to confirm from tree), thermal, cpufreq/OPP, display/DSI + backlight,
  touch, UFS host (JEDEC UFS path may partly reuse), USB, audio, sensors,
  Wi-Fi/BT, modem — each its own subproject.
- GPU: Mali-G615 bring-up (clocks, power, SMMU, CSF firmware/queues) and a
  Metal bridge informed by Scion/PanVK, not a copy of G72 or Adreno code.

## Next concrete step

Guilherme decides: (a) approve running/building the cloned upstream code
locally despite the execution-risk warning, starting with HakiOS `make check`
and the loader build; and (b) how to provide QEMU (workspace-local binary
preferred) for Scion `make qemu-open`. The iPhoneOS SDK headers question only
matters after that, for `make kernel-check`.

## Execution after approval (2026-12-28 22:07 America/Fortaleza)

Guilherme explicitly approved: "Pode compilar e rodar o upstream localmente".
No phone was touched. No IPSW, Apple firmware, vendor files or Apple SDK were
downloaded. Note: Scion's loader build fetched the open XNU source tree from
`Scion-Project/xnu` (not an SDK/IPSW) as part of its documented build.

### HakiOS

- `make check`: exit 2. It stops in `lint`: documentation references
  `components/metal/...` paths that are not in the public repository, and
  translation headers cite commits absent from the shallow clone. This is an
  upstream/public-tree inconsistency plus shallow-clone effect, not a local
  toolchain failure.
- Components run separately:
  - `make boards-check`: exit 0 — `2 boards, 2 SoCs: ok`.
  - `make kconfig-check`: exit 0 — `7 files, 60 symbols, 4 fragments: ok`,
    16 board headers generated.
  - `make docs-check`: exit 2 — `Documentation/boot-args.md is not what the
    sources say: run make docs` (upstream tree drift; not regenerated here).
  - `make test`: interrupted by a runtime restart after ~8 minutes; final
    exit code unconfirmed, so the suite is **not** claimed as passed. The log
    reached `ufs_native_read_test`, with 1052 `ok` lines, several upstream
    failures earlier (including `var_store_test: 121 checks, 3 failed` on
    file-mode expectations in this environment, and a compile error in
    `ufs_driver_test` from a `printf`/`said` macro collision). aarch64 host
    runs were skipped: no `gcc-aarch64-linux-gnu` / `qemu-aarch64` user.
- Loader: first `make loader` exit 2 (`lld-link: command not found`); with
  `PATH=/usr/lib/llvm-23/bin:$PATH`, `make loader` exit 0. Artifact:
  `arch/arm64/boot/loader.efi`, 81,408 bytes, sha256
  `f5b676447db63730e7dfc4616a41c37bfbd0fb802ce722569856cc7ce714cd39`.
  Built with placeholder identity (no iPhone device tree present); Darwin
  would not start from this loader as-is, per its own warning.

### Local QEMU

QEMU was provided without sudo/system install: Ubuntu 24.04 `.deb` packages
(`qemu-system-arm`, `qemu-system-common`, `qemu-system-data`, `qemu-utils`,
`qemu-efi-aarch64` 2024.02-2ubuntu0.10, plus runtime libs) downloaded with
`apt-get download` and extracted under `~/workspace/tools/qemu-local/root`,
with a wrapper setting `LD_LIBRARY_PATH`/`QEMU_MODULE_DIR`.
Version: QEMU 8.2.2 (`1:8.2.2+ds-0ubuntu1.20`). AAVMF UEFI firmware included.
Missing iPXE ROMs (`efi-virtio.rom`) are worked around with
`-nic none -global virtio-blk-pci.romfile= -global virtio-net-pci.romfile=`.

### Scion

- `make doctor` (with local QEMU + `QEMU_EFI`/`QEMU_VARS`): exit 2,
  `8 ok, 6 warnings, 2 failures`. Failures: no 7-Zip (only needed for IPSW
  unpacking, out of scope) and doctor's `ramfb` display check (this QEMU
  build has no `ramfb`; the open run is headless serial, so it did not block).
  QEMU and UEFI firmware were both `ok`.
- `make loader-open`: exit 0. Placeholder identity, no Apple data.
  Artifact `xnuloader/loader.efi`, 162,816 bytes, sha256
  `a9b38de5392f13f786efffe7e75b024d52df9a492025197b6bf9df7d0e52072a`.
- Open kernel in QEMU: the full `make qemu-open` would rebuild the kernel,
  which needs the Apple SDK — out of scope for this stage. Instead the
  documented open payload was assembled from the repository's prebuilt open
  kernel + prebuilt `hello` ramdisk (`xnuloader/mkpayload.py`, payload
  16,825,808 bytes, sha256
  `1e4c3ecb3d1c0a1861d160c8c279753abe5abf7710afd93ca1b8f12b428023ee`) and run
  with `qemu/run.sh` (virt, GICv3, cortex-a76, 1 CPU, 6 GiB guest).
  - With the prebuilt loader at 2 GiB guest: UEFI synchronous exception,
    no kernel start (timeout exit 124).
  - With the locally built `loader-open` at 6 GiB guest: **booted**.
    Serial log shows loader banner, `Darwin Kernel Version 22.5.0`
    (xnu-8796.121.2), `bsd_init: done`, then userspace:
    `Hello from user space on Darwin!`, pid 1 exited with status 0, followed
    by the expected `initproc failed to start` panic because the hello
    program is the whole init. QEMU exited 0 in ~8 s of wall time.
  This proves loader + open XNU kernel + raw-syscall userspace under QEMU
  locally. It does **not** prove a kernel built from source here, Darwin
  userland, or anything on the phone.

Logs are kept locally under `logs/` (git-ignored): `hakios-make-check-direct.log`,
`hakios-boards-check.log`, `hakios-kconfig-check.log`, `hakios-docs-check.log`,
`hakios-test.log`, `hakios-loader2.log`, `scion-doctor.log`,
`scion-loader-open.log`, `scion-qemu-open-builtloader.log`.

## Next concrete step

1. Decide whether to fetch the iPhoneOS SDK headers (Apple material, no IPSW)
   to build the HakiOS/Scion kernel from source and run `make kernel-check` /
   full `make qemu-open`; or skip source-kernel builds for now.
2. Start the `cybert` board package skeleton in this repository (device-tree
   description for MT6897: GIC, timers, PSCI, memory, framebuffer) using the
   HakiOS board mechanism, still entirely off-device.
3. Publish this Phase 1 update to the public repository.

## Kernel built from source (2026-12-28, Guilherme approved)

With Guilherme's explicit approval after a specific risk warning, the
iPhoneOS16.5 SDK headers were fetched sparsely from theos `sdks`
(commit `b333b3eb2067a558e1ea58f22c4457af22c234d2`, 222 MB on disk), kept
locally outside this repository and never published. Missing host tools
(flex, bison, m4, autoconf, automake) were extracted locally in the
workspace without sudo; the local autotools copies needed path fixes to
run from the workspace.

`kernel/build.sh` with `TOOLCHAIN=llvm`, clang/lld 23 and
`DARWIN_SDK` pointing at the local headers **built the kernel from
source** (xnu-12377.121.6 + HakiOS): exit 0,
`mach.development.bcm2837`, 18,460,472 bytes, sha256
`e881f4a4bdbb60766ceed3767abc2dddb81d26080ca58c8dd26ea8b871aa9e26`.
One runtime restart interrupted the first compile; resuming the same
command finished it incrementally.

The locally built kernel was then booted in the local QEMU 8.2.2 via
the documented `tools/qemu-root.sh` + `tools/qemu-kernel.sh` path
(UEFI AAVMF, loader, qemu-virt board, APFS ramdisk root made only of
repository programs). Serial log shows `Darwin Kernel Version
12377.121.6`, reached `a shell on the console` after 17 s, and the
typed `help` and `ps` commands answered (`ps`: pid 1 launchd, pid 0
kernel_task). Exit 0, no panic.

This proves: kernel from source + loader + repository root shell under
QEMU locally. It does not prove Darwin userland, a phone kernel linked
by theos `ld64`, or anything on the Edge 60 Pro. No IPSW was used and
no phone was touched.

## Next concrete step (updated)

1. Start the `cybert` board package skeleton in this repository
   (device-tree description for MT6897: GIC, timers, PSCI, memory,
   framebuffer) using the HakiOS board mechanism, still off-device.
2. Before any invasive step: verify backup opens on the PC and Motorola
   Software Fix recognises the XT2507-1 RETBR build.
