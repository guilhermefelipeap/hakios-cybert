# Cybert display presenter — first host milestone

Reference design: separate composition from real presentation, as discussed
in `REFERENCE-PORTS.md`. This is an original diagnostic state machine, not a
replacement for iOS or an implementation of the SpringBoard graphics stack.

`drivers/cybert_presenter.{c,h}` validates two non-overlapping, 64-byte aligned
36-bit frame allocations at the observed 1220 x 2712 portrait geometry, with
matching 32-bit pixel stride (at least 4880 bytes per row). It tracks ownership
through idle, drawing, composed, pending scanout and independently confirmed
presentation. Out-of-order frame IDs/timestamps, premature reuse, incorrect
confirmation addresses and dropping a pending scanout are rejected. A caller
may drop a frame before requesting scanout; it must not release a pending
buffer on timeout alone. The caller must establish actual ownership and DMA
mapping, cache maintenance, pixel format, and synchronization.

The OVL helper also now rejects an address above 32 bits when the provided
layout has no high-address register, and rejects missing pitch/address
offsets before writing registers. Mock tests assert no writes on failures.

## Evidence (host only)

- Microsoft C compiler, C11, `/W4 /WX`: presenter fixture passed 120 synthetic
  60 Hz intervals, invalid geometry, ordering, frame ownership and drops.
- Same host compiler and mock MMIO: OVL suite passed, including high-address
  and absent-register rejection. No MMIO accessed on the phone.
- The Linux driver suite now includes the presenter fixture. Run
  `make test-cybert && make test-stage1-xnu CPUS=8` from WSL as the regression
  gate. The owner reported both commands passed on 2027-01-02, including the
  presenter and the QEMU Stage1/EFI/XNU/APFS 8-CPU touch/Home test
  (`logs/stage1-guw4q0cu`).

Synthetic timestamps are not a frame-rate benchmark. This does not yet
wire the presenter to XNU, establish actual
vblank/scanout completion, or validate Mali rendering. Do not enable OVL
programming on hardware from this test. Next graphics work is to identify an
independent Cybert display-completion event and implement a CPU-copy backend
in the adapted kernel's diagnostic path. Original iOS userland ABI and trust
chain remain independent blockers to booting the original system.

## CPU composition fixture

`cybert_cpu_compositor.{c,h}` implements an opaque BGRA destination, straight
alpha source-over, signed clipping, allocation and pitch validation, and
rejects overlapping address ranges before writing. Padding is preserved.
Angles, scaling and the GPU are not implemented. XNU/IOSurface integration
must explicitly establish format, alpha convention (upstream may use
premultiplied alpha), cache coherence, ownership and lifetimes, rather than
passing native surfaces into this fixture unchanged.

`test_cpu_compositor.c` checks exact blended pixels, negative clipping,
transparent/opaque sources, buffer rejection and the native portrait geometry
(1220 x 2712, 4992-byte pitch). A synthetic presenter cycle checks the old
front buffer remains byte-for-byte unchanged and the new buffer is unavailable
until explicit simulated completion. MSVC C11 `/W4 /WX` passed. The WSL suite
including the new fixture passed according to the owner's 2027-01-02
terminal output (`logs/stage1-4mn6g7xi` for the unchanged Stage1 regression).
Neither XNU integration nor actual display scanout is established by that
host test.

## Compositor in the diagnostic XNU guest

`make test-guest-compositor CPUS=8` builds a separate, temporary diagnostic
APFS with the existing open qemu-init and the CPU compositor compiled for
ARM64. It leaves the supplied iOS and upstream source untouched. The guest
allocates two distinct IOSurfaces through the pre-existing IOKit diagnostic
ABI, draws a translucent red square over blue and then green, submits each
surface and waits for a matching QMP PPM capture. Each capture checks three
interior RGB samples, including the blended center. It also checks the
Stage1/XNU/MD0 markers and requested SMP readiness. Captures and serial logs
are saved under `logs/stage1-*`. This is a guest user-space integration probe,
not a new physical display backend or an iOS application.

Two host Python tests pass (capture validation including stale/truncated
frames, isolated source staging). The owner completed the ARM64 QEMU test
on 2027-01-02: `logs/stage1-inpxxnqc`, SMP 8/8, two successful swaps
and both expected RGB captures. This validates the diagnostic guest display
path, not original iOS execution or physical OVL/DSI scanout.

## MT6897 topology follow-up

The TB375FC reference describes two OVL blocks, distinct display interrupts
and MediaTek M4U ports, but labels zero-copy display translation as planning:
https://github.com/otti83/hackiOS-TB375FC-pub/blob/main/notes/display/m4u-plan.md
Its tablet configuration is not the Cybert configuration. `audit_cybert_display_fdt.py`
reads the Android FDT after explicit root-read opt-in, inventories display/OVL,
DSI, IOMMU, larb and GPU declarations, and distinguishes raw interrupt cells
from resolved standard GIC SPI numbers. It never saves the raw FDT, writes
registers or changes the boot slot. The output is a wiring reference only;
real scanout completion and DMA translation still need independent evidence.

### Android Cybert FDT: owner report (2027-01-02)

183 matching nodes (181 marked enabled). The real device declares OVL0 at
`0x14402000`, OVL1 at `0x14602000`, DSI0 at `0x1400d000` enabled, DSI1 at
`0x1420d000` disabled, display IOMMU at `0x1e802000`, Mali at `0x13000000`.
The OVL0 raw interrupt cells are `(0,387,4,0)`, OVL1 `(0,431,4,0)`, DSI0
`(0,368,4,0)`; the Mali tuple groups contain 586, 585, 584, 587, 588
in JOB, MMU, GPU, EVENT, PWR order. The raw tuples match the GICv3
four-cell form; original parser emitted no SPI values because it only
accepted three-cell providers. The second pass confirms provider width
before interpreting four-cell tuples (fourth cell zero for SPI).
Binding: https://cos.googlesource.com/third_party/kernel/+/cos-5.15/Documentation/devicetree/bindings/interrupt-controller/arm,gic-v3.yaml

Both OVL blocks refer to raw phandle 141, with port arguments 1/0 and
641/640 respectively. A second pass resolves the actual provider using
its declared `#iommu-cells`. A `dsi-te` node uses the pinctrl provider,
raw cells `(43,1)`; it is not a GIC SPI or proof of frame completion.
Neither enabled DT status nor matching addresses show active scanout,
PA-vs-IOVA translation, register offsets or the actual LK handoff path.
Do not program registers on this basis. Three synthetic tests passed for
the updated parser.

The owner's second focused FDT inventory confirmed that all eight declared
OVL nodes use the display IOMMU at `0x1e802000` (DT SPI 442), distinct
from the MDP IOMMU at `0x1e810000` (DT SPI 447). The board inventory is
recorded in `drivers/cybert_display_topology.{h,c}`:

| OVL base | DT SPI | GIC INTID | IOMMU arguments |
|---|---:|---:|---|
| 0x14402000 | 387 | 419 | 1, 0 |
| 0x14403000 | 388 | 420 | 34, 33 |
| 0x14404000 | 389 | 421 | 4, 3 |
| 0x14405000 | 390 | 422 | 37, 36 |
| 0x14602000 | 431 | 463 | 641, 640 |
| 0x14603000 | 432 | 464 | 674, 673 |
| 0x14604000 | 433 | 465 | 644, 643 |
| 0x14605000 | 434 | 466 | 677, 676 |

`mt6897_gicd_spi_intid()` performs a bounded standard SPI-to-INTID
conversion (SPI + 32). GIC enable/disable helpers already take INTIDs,
not raw DT SPI indices. DSI0 is INTID 400; the declared but disabled
DSI1 is INTID 444. Display IOMMU is INTID 474. Mali GPU is INTID 616.
The topology and conversion checks passed locally under MSVC C11 `/W4 /WX`
alongside the existing GIC MMIO mock tests. The conversion and inventory
do not access MMIO; no new interrupt routing is enabled. The owner's WSL
`make test-cybert` regression passed on 2027-01-02. Physical-device scanout
is not verified by that test.

### Android interrupt registration follow-up

Direct ADB reads of `/proc/interrupts` on Cybert confirmed all eight OVL
handler names at INTIDs 419–422 and 463–466; DSI0 at 400, display IOMMU
at 474, MDP IOMMU at 479 and display mutex at 386. The first three OVLs
of each group have nonzero historical counters; the fourth OVLs have zero.
DSI0 and mutex have historical activity; DSI1 is not registered in this
sample. Mali handler names match at 616–618; 619 is absent and 620 has a
different handler (`gpueb_mboxdev`), so EVENT/PWR routing remains unconfirmed.
No matched counter changed over five seconds. The screen state and active
composition mode were not established. None of these counts establishes
frame completion semantics, live DMA translations or iOS compatibility.

`tools/audit_cybert_display_irqs.py` repeats the comparison without root,
keeps Linux IRQ numbers distinct from GIC INTIDs, refuses deltas when
handler identity or CPU columns differ or counters regress, and excludes
unrelated handlers from the output. Three synthetic tests and a direct
two-second device run passed. No device settings changed.

### Owner's 15-second interactive Android sample

| GIC INTIDs | Counter delta (each) | Approx. IRQ/s (each) |
|---|---:|---:|
| 419, 420, 421 | 1895 | 126.3 |
| 463, 464, 465 | 2986 | 199.1 |
| 422, 466 | 0 | 0 |
| 386 (mutex) | 590 | 39.3 |
| 400 (DSI0) | 309 | 20.6 |
| 616 (Mali GPU) | 398 | 26.5 |
| 617 (Mali MMU) | 0 | 0 |
| 618 (Mali JOB) | 3579 | 238.6 |
| 474, 479 (IOMMU) | 0 | 0 |

Identical increments within each three-OVL group are consistent with
correlated activity, not a proof of a common frame boundary. IRQ rates
are not FPS. Exact IRQ status bits, hardware completion semantics and
ownership transition rules remain unverified. Do not infer that the fourth
OVL can be excluded permanently or that IOMMU translations are identity.

Direct read-only sysfs inspection subsequently found `card0-DSI-1` connected
and enabled with listed mode 1220x2712 (DPMS Off at the later inspection).
The DRM master and all eight OVL platform devices resolve their `iommu`
symlinks to the display provider `1e802000.iommu`; the DRM master and OVLs
also appear in IOMMU group 0. No debugfs DRI path was available. This is
runtime Linux device association, not a dump of translation tables or proof
of scanout. The optional `--drm` flag records fixed connector attributes and
provider link matches around the IRQ sample without root or register access.
Four synthetic tests passed after this addition; a direct device run also
reported `all_display_bindings_observed: true`, connected/enabled DSI and
DPMS On at the end of the run. This confirms the tool works with both power
states, not that either state is maintained throughout an IRQ sample.

### DMA address-space contract (host model)

The earlier OVL readback field was labelled `fb_pa`. This is not justified:
the register contains a device-side address, which may be an IOVA rather
than a CPU physical address. Board state now uses `fb_device_addr` and the
OVL header explicitly describes the raw read/write primitive. The existing
`CYBERT_GRAPHICS_FB_LAYOUT` bit still reports geometry only; it does not
establish mapping or authorize MMIO writes.

`cybert_display_dma.{h,c}` adds a fail-closed model preflight for a future
XNU display adapter. CPU virtual address, physical scatter runs and the
contiguous device IOVA are separate fields. It checks the declared display
provider, required OVL route mask, common domain/generation, exact padded
surface coverage, page alignment, IOVA gaps, arithmetic overflow and
overlap within or across front/back mappings (including physical aliases).
The presenter receives only device IOVAs, not CPU virtual or physical
addresses. No actual map or cache operation occurs. The route mask, domain
cookie and generation are assertions in a synthetic descriptor, not proof
of live mappings. The 4K/16K granules and 36-bit encoding are model bounds,
not verified MT6897 IOMMU geometry. The model bounds fragmentation to 256
coalesced runs per buffer and rejects allocations outside that limit.

The host test uses deliberately different physical and IOVA addresses,
including discontiguous physical runs, checks alias rejection and verifies
that a rejected descriptor leaves the presenter untouched. A simulated
completion using CPU VA or PA rather than the pending IOVA is rejected.
MSVC C11 `/W4 /WX` passed the DMA test, OVL MMIO mock and board-init mock.
The new test is included in `make test-cybert`; no physical phone test,
DMA translation or new XNU display backend has been performed. Next work
requires a real XNU DMA allocator/mapping lifetime adapter and independently
verified OVL register and frame-completion semantics. Do not feed synthetic
descriptors into the physical OVL primitive.

The owner's subsequent `make test-cybert && make test-stage1-xnu CPUS=8`
passed, including the DMA model and the diagnostic QEMU boot
(`logs/stage1-7ozlbert`). This was the existing baseline kernel, not the
allocation probe described below.

### QEMU-only XNU allocation probe candidate

The open XNU adaptation's `MiniIOSurface.cpp` already allocates
`IOBufferMemoryDescriptor` objects. Its `MiniIOMobileFramebuffer.cpp`
flip path uses Qualcomm SSPP/CTL registers and contiguous physical addresses;
that path must not be repurposed by merely assigning Cybert OVL addresses to
the board table. It is deliberately left disabled for Cybert.

`CYBERT_DMA_ALLOC_PROBE=1` on the isolated ARM64e build stages a new helper
into the already assembled, isolated XNU tree's framebuffer source, with an
exact `qemu-virt` board guard. The copied overlay repository remains unchanged.
It allocates two temporary 4992-byte-pitch, 2712-row kernel buffers, prepares
them, enumerates each physical page with `kIOMemoryMapperNone`, rejects
duplicate/missing/unaligned or short segments, verifies independent CPU
access, and completes/releases both descriptors on success or failure.
The only success marker reports aggregate sizes, not physical addresses.
The probe never constructs an IOVA, calls an IOMMU mapper, or touches MMIO.
`prepare_xnu_dma_alloc_probe.py --serial` checks the marker and dimensions;
it does not infer hardware DMA readiness. Host tests cover the
source staging and marker parser plus mocked IOKit lifetime/alias behaviour.
Two Python tests and MSVC C++17 `/W4 /WX` passed; staging was also checked
against a temporary copy of the actual upstream framebuffer source.

The owner's first build stopped before compilation at `assemble.sh` because
the VA43 changes were in the assembled tree while the probe was staged in
the overlay repository. The corrected build stages the probe in
`iokit/Kernel/MiniIOMobileFramebuffer.cpp` inside the copied assembled tree,
leaving the overlay unchanged. It preserves the assembler guard (no discard,
export, history rewrite or forced update). The build now also requires the
probe's success-marker string to be present in the resulting binary before
reporting a candidate. That static marker is not runtime evidence. Three
Python tests cover staging, the serial marker and overlay preservation.
The corrected WSL build succeeded, based on the owner's 2027-01-02 log:
`cybert-xnu-arm64e-H7aCyI5X/xnu/BUILD/obj/mach.development.bcm2837`,
20,564,048 bytes, SHA-256
`9b670b456c078ea0bc03222ac085cd4dbeaa4736d3062be7b5c7246a4a53f771`.
The static allocation marker is present, and the reference kernel hash
check passed. The allocation probe has not yet run in QEMU.
`DMA_ALLOC_PROBE=1` on `local-ios27-qemu-arm64e-kernel.sh` rejects disk
attachments, checks the selected kernel for the marker, requires the usual
diagnostic boot/SMP checks and then parses the actual serial log into
`dma-alloc-probe.json`. It fails if the success marker is absent or invalid.

First runtime attempt (`cybert-qemu-arm64e-hNKSFbSd`) confirmed the exact
candidate, loader and diagnostic APFS, SMP 8/8, diagnostic PID 1 and no
reported panic. QEMU timed out in the running shell; the serial parser
found no unique successful allocation marker. Source inspection explains
one visibility issue: `MiniIOMobileFramebuffer.cpp` redirects IOLog to
`hakios_tl()`, whose implementation in `drivers/board/input.c` only mirrors
to the console when the boot argument `tl_console=1` is set. The QEMU runner
now automatically adds that argument for `DMA_ALLOC_PROBE=1` and verifies
its presence in the actual XNUP cmdline entry. No kernel rebuild is needed
for this change, and the allocation outcome remains unknown until a new
serial run confirms it.

Build using the pre-existing isolated pipeline, then boot the printed
candidate using the previously validated QEMU-only loader. No stock iOS
image or device storage is required for this diagnostic:

```sh
CYBERT_DMA_ALLOC_PROBE=1 bash local-ios27-build-va43-xnu.sh --build
```

The owner's repeat run on 2027-01-02 (`cybert-qemu-arm64e-OcLgGg49`)
confirmed the exact candidate above with SMP 8/8, diagnostic PID 1 and no
reported panic. The serial marker was:

```
CYBERT DMA ALLOC OK buffers=2 page=16384 pages_each=827 bytes_each=13549568 unmapped=1
```

The parser accepted the marker: 1,654 distinct 16 KiB pages across both
buffers, 27,099,136 bytes total. QEMU exit 124 was the configured timeout
while the diagnostic shell remained active. This confirms the temporary
allocation, physical-page inventory, independent CPU access and descriptor
cleanup in the adapted kernel under QEMU, based on the owner's log. No
mapping or physical scanout is established; `device_mapping_verified` remains
false. No original iOS executable was run in this probe.

The host model now also provides `cybert_dma_model_presenter_inventory`,
which compares the ordered pinned-page arrays against the physical pages
claimed by the DMA run descriptors. A valid geometry alone no longer
suffices for this stricter entry point. Wrong order, short inventories,
missing arrays and a shifted but otherwise structurally valid physical run
are rejected without changing the output presenter. MSVC C11 `/W4 /WX`
passed the expanded model test at the same 827-page geometry. This helper
has not been called inside the QEMU kernel and does not validate live
translations. The next task is to identify a real display-specific mapping
provider, implement its allocation/map/unmap lifetime and independently
verify the translations before using hardware.

The owner's subsequent `make test-cybert` passed the ordered inventory test
and all earlier regressions. The assembled XNU source contains `IOMapper.h`,
`IOMapper.cpp`, `IODMACommand.h`, `IODMACommand.cpp`, and the DriverKit
`IODMACommand.iig`. This is an API inventory, not evidence of an instantiated
mapper for the MT6897 display domain.

The host DMA model now defines an opaque backend lease for each allocated
and mapped buffer. Its pair state machine separates EMPTY, READY, ACTIVE
and CLEANUP, checks both independently supplied page inventories before READY,
and requires a backend quiescence result before releasing an ACTIVE pair.
Rollback releases in reverse acquisition order; if release fails, outstanding
leases remain held in CLEANUP and cannot be activated or acquired again.
The backend must unmap before unpinning/freeing and retain cleanup ownership
on failures. The contract assumes serialized calls and independently verified
quiescence; the model cannot establish either hardware property. MSVC C11
`/W4 /WX` passed the added mock tests for failed second acquire, failed
rollback, failed front release after back release, retry, invalid page
inventory, and refusal to release before quiescence. No real IOMapper backend
or kernel integration has been implemented; the next source review must
identify concrete mapper subclasses, mapping flags and provider selection.

The owner's next regression passed the lease rollback test. The source
search confirmed the `IOMapper::copyMapperForDevice` and `iovmMapMemory` /
`iovmUnmapMemory` interfaces and `IODMACommand` mapping modes, but returned
no concrete IOMapper subclasses in the selected iokit, pexpert and bsd/dev
directories. This does not exclude providers outside those paths or in
separate binaries.

The rebuilt allocation diagnostic now additionally creates an explicit
unmapped `IODMACommand` with native 64-bit segment output, sets the existing
held memory descriptor, prepares the command, enumerates segments until
the entire allocation is covered, validates offset progress, bounds and
alignment, and compares every reported physical page in logical order
against the independent inventory. The command is completed and cleared
before the allocation is released. It intentionally uses no IOMapper:
the matching public XNU 12377.121.6 implementation only selects a system
mapper when the mapping mode is not kUnmapped. No device receives addresses.
New builds require the aggregate `CYBERT DMA SEGMENTS OK` marker in the
binary and QEMU runs with such binaries require a unique matching serial
marker. The old allocation-only binary remains supported. Python staging
and parser tests plus the C++ mock (including deliberately wrong segment
addresses) passed locally with MSVC `/W4 /WX`. Actual guest compilation and
execution of this extension remain pending; a successful result will still
not verify an IOMMU translation, hardware cache coherence, or iOS boot.

The owner subsequently compiled the extended candidate and ran it with eight
QEMU vCPUs. Both allocation and segment markers passed, with 33 front and
34 back segments, 827 independently matched pages per buffer, 8/8 SMP and
diagnostic PID 1. See [CYBERT-DMA-QEMU.md](CYBERT-DMA-QEMU.md) for the exact
build hash, aggregate results and scope. The result remains unmapped only.

### CPU allocation versus IOMMU translation granularity

The owner's Android read-only inspection on build A171VVH.36-27 reported
kernel `6.1.157-android14-11-g14047afecd8b-ab16012876`, the `mtk-iommu`
driver bound to `1e802000.iommu`, compatible `mediatek,mt6897-disp-iommu`,
and loaded `mtk_iommu`, `iommu_secure`, `iommu_debug` and `mtk_smi` modules.
Module presence does not establish a specific live translation or selected
panel. The [Motorola source for an earlier Cybert release](https://github.com/MotorolaMobilityLLC/kernel-kernel_device_modules-6.1/blob/MMI-W1VVS36H.7-108-8-4/drivers/iommu/mtk_iommu.c)
describes 34-bit IOVAs and 4 KiB, 64 KiB, 1 MiB and 16 MiB translation sizes
for the MT6897 display IOMMU. Its 35-bit page-table base capability is not
a general output physical-address width. This source is not established as
the exact installed Android build. No vendor implementation was copied.

The host descriptor now specifies both the pinned CPU allocation page size
and the translation granule explicitly. It rounds the buffer span to the
allocation page size and verifies each translation unit against the ordered
CPU-page inventory, including runs split inside a CPU page. For the observed
827 x 16 KiB allocation, this means 3308 x 4 KiB translation units per buffer.
The model caps IOVAs at 34 bits, without claiming an allocatable aperture or
permission to use any particular IOVA. Existing equal-granule model cases
remain tests; a 16 KiB translation granule is not claimed for MT6897 hardware.
The local MSVC C11 `/W4 /WX` test passed mixed granules, a shifted interior
run, wrong CPU alignment, shortened allocation and upper-bound rejection,
as well as prior lease lifecycle tests. No real translation table, IOMMU
register, secure domain, cache synchronization or physical scanout was tested.

The owner's WSL regression subsequently passed the mixed-granule model and
the eight-vCPU Stage1/EFI/XNU/APFS test (ramfb 916x2034, touch and Home).
The missing optional `vgabios-ramfb.bin` warning did not prevent that test's
success marker. The same run does not establish physical scanout.

The host lease contract now requires an observation callback that is distinct
from the claimed run descriptors. Before READY and again before ACTIVE, it
compares every translation unit of both buffers on every required route with
the pinned CPU-page inventory, domain, generation and read access. Missing
observations or mismatches trigger rollback, including a generation change
between READY and ACTIVE. An eight-route fixture exercises 52,928 observations
per validation pass; a six-route fixture exercises 39,696. Both are synthetic
and the backend must independently establish observation stability for the
lifetime of the lease. Local MSVC C11 `/W4 /WX` tests passed, including faults
at the final unit of the last route, missing callback and post-READY change.
No real mapper, hardware translation readback or physical scanout is gated
by this host-only model yet.

The owner's next WSL run passed both the full regression (including the
per-route fixture) and the guest compositor test: two IOSurface swaps,
RGB samples and eight vCPUs. No host fixture was thereby executed in XNU.
To bridge that gap without configuring any IOMMU, the QEMU-only allocation
probe now independently queries every 4 KiB offset through the held
IOBufferMemoryDescriptor, compares it against the 16 KiB inventory (or
4 KiB if that is the CPU page size), checks the remaining physical segment
length, and writes/reads distinct 32-bit CPU sample values at those offsets
in both allocations. The new marker is issued only after successful cleanup.
The parser checks its geometry and requires the existing segment marker;
the isolated build requires the new marker in the binary and the runner
requires it in serial for such a binary. Local C++ mock and Python parser
tests passed, including wrong interior physical addresses, short segments,
missing/duplicated markers and wrong unit counts. Actual rebuilt XNU guest
execution is pending. This is a physical-inventory/CPU sample test, not DMA
coherency, IOVA translation, or hardware scanout evidence.
