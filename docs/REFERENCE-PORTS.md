# Reference ports: Haotian and Munch (2027-01-02)

Target remains the locally supplied iPhone14,3 iOS 27.2 / 24B119 on Motorola
Edge 60 Pro (cybert, MT6897). The diagnostic boot is not the target OS.
The comparisons below are source/document review, not independent executions
of either reference port. Do not publish Apple binaries or copy device secrets.

## What transfers

| Area | Haotian (Xiaomi 15 Pro) | Munch (POCO F4) | Cybert decision |
|---|---|---|---|
| Platform | SM8750, Adreno 830, XNU 12377 arm64e, iOS 26.6.2 | SM8250 family, Adreno 650, iOS 16.5 | Keep MT6897 and Mali-G615; no Qualcomm register, firmware or power sequence reuse |
| Boot | OpenDuet and XNULoader, explicit service and payload contract | Mu-Silicium and RAM boot | Compare UEFI service contract; keep local Mini-UEFI and Stage1; fastboot boot is not implemented on current Cybert LK |
| System storage | UFS GPT darwin2, existing system volume | RAM, experimental Android DSU-backed system, optional persistent data | Original APFS already mounted via read-only VirtIO in QEMU. Do not copy GPT offsets, create partitions or use DSU as a bootloader replacement |
| Presentation | GPU fence, swap queue, display backend, zero-copy | CPU compositing and Adreno OpenGL ES; optional Metal | Reuse presentation/queue concepts; first verify CPU composition and display ownership, then OVL-specific backend |
| Touch | 240 Hz sampling reported | FocalTech FT3658U, ten-contact reporting | Goodix GT9916S is the observed Cybert sensor; reuse event contract, not FocalTech transport or Qualcomm GPIO |
| Graphics | Adreno-specific DPU/GPU/heap work | freedreno; Metal AIR to NIR or Vulkan through Adreno | Existing MT6897 CSF probe is not rendering. Study TB375FC MT6897/Mali backend before Mesa Panthor/PanVK integration |
| Other peripherals | Reports audio, Wi-Fi, Bluetooth, cellular and sensor progress | Reports audio, WLAN, limited cellular, sensor and camera progress | Defer until stable foreground UI; model hardware-specific clocks, firmware, power and IRQ ownership |

## Concrete local integration points

- `loader/mt6897/` and `uefi/cybert/`: compare Haotian's service/payload
  contract, not its physical addresses. Include the exact kernel and APFS
  SHA-256, loader version, and board identity in evidence. No new flash route.
- `upstream/hakios-xnu-kernel/drivers/iokit/MiniIOMobileFramebuffer.cpp`:
  existing `show`, `copyBackBuffer`, `flipShow`, `flipShowSurface` and
  `MiniIOMobileFramebufferShow` separate composition from presentation.
  `flipShow` and `flipShowSurface` call pipe/flush routines, not the Cybert OVL
  API. Do not enable these Qualcomm-oriented paths on a MediaTek device.
  A board-specific framebuffer backend must distinguish completed swap from
  actual display presentation and keep CPU-copy fallback.
- `drivers/mt6897_ovl.{c,h}`: existing isolated address/pitch/geometry and
  page-flip primitives; mock coverage is not evidence of a physical flip or
  scanout completion. Validate pitch and ownership before backend integration.
- `drivers/cybert_goodix_events.*` and `cybert_goodix_spi.*`: retain the
  physical Goodix protocol, integrate down/move/up/cancel semantics with
  `MiniIOHIDResource`; verify timeout recovery and rotation. Existing host
  tests do not prove real IRQ delivery or ten-contact sampling.
- `upstream/hakios-xnu-kernel/drivers/iokit/BoardGPU.cpp`: existing user
  client is explicitly msm DRM/Adreno. Do not route Mali commands through it.
  `drivers/mt6897_mali_csf.*` is an MMIO snapshot/readiness component; GPU
  firmware, mapping lifetime, queues and fences remain separate milestones.
- Same SoC reference is more relevant for low-level GPU/OVL/UFS than either
  Qualcomm project: https://github.com/otti83/hackiOS-TB375FC-pub (already
  recorded in BOOT-ROUTE.md; historical project claims, not independent tests).

## Acceptance order (not done by this review)

1. Preserve successful QEMU 8/8 and the exact original read-only APFS mount;
   the inode census is complete within its scope. No repeated storage audits
   needed for the known launchd failure.
2. Original userland compatibility stays the critical path. The reported
   launchd_cache_loader failure is missing AMFI; the official stock kernel
   is ARM64e XNU 13432.42.3, whereas the adapted kernel is 12377.121.6.
   Matching file hashes, linked library names, CPU subtype or PAC probes
   do not authenticate the original trust chain. Require an authorized,
   compatible implementation and actual verification; do not replace AMFI
   with a fabricated success response or alter policy to claim iOS boot.
3. Independently exercise a diagnostic framebuffer presenter with synthetic
   surfaces at 60 Hz: distinguish submission/composition/presentation,
   record dropped frames, monotonic timestamps, bounds and stride. Preserve
   the current QEMU display/touch regression. On hardware, real scanout and
   touch must be measured after recovery and boot-route prerequisites are met.
4. After a compatible original userland boot, establish actual home-screen
   appearance, touch interactions, app launch and stability, without treating
   a diagnostic UI or an enqueued swap as SpringBoard rendering evidence.
5. Only then evaluate Mali-G615 backend (power and clock state, CSF firmware,
   MMU, queues, fences, rendering), Mesa integration and Metal compatibility.
   Validate audio, WLAN, sleep/wake, charging, thermal limits separately.

Physical tests remain gated: historical research is not a current verified
recovery path. Current STATUS/RECOVERY docs report slot A active and suspect
zero-filled slot B partitions; no slot switch, flash or partition operation
is part of this reference review. No automatic claim of daily-driver status.

## Source entry points reviewed

- https://github.com/soundmidsummer-cloud/haotian-hakios/blob/main/README_EN.md
- https://github.com/soundmidsummer-cloud/haotian-hakios/blob/main/docs/PORTING.md
- https://github.com/soundmidsummer-cloud/haotian-hakios/blob/main/docs/BOOT_CHAIN_INTERFACE.md
- https://github.com/soundmidsummer-cloud/haotian-hakios/blob/main/docs/FRAMEBUFFER_CONSOLE_BRINGUP.md
- https://github.com/soundmidsummer-cloud/haotian-hakios/blob/main/docs/GPU_HEAP_BRINGUP.md
- https://github.com/Akhdaa/hakios-munch/blob/munch/devices/munch/README.md
- https://github.com/Akhdaa/hakios-munch/blob/munch/docs/porting/munch-dsu.md
- https://github.com/Akhdaa/hakios-munch/blob/munch/docs/reference/metal.md (generic shared Adreno reference; performance numbers are POCO X5 Pro, not Cybert or Munch)

Reference sources are mutable. Check source license/NOTICE and pin the exact
revision before any derivative implementation. This document contains design
comparisons only; no source copied or imported. No GitHub update for this
review alone; publish after a reproducible implementation milestone.
