# Cybert DMA allocation and segment milestone (2027-01-02)

Scope: adapted open XNU 12377.121.6, QEMU virt, ARM64e. This is not an
original iOS boot or a physical MediaTek IOMMU/display test.

Owner-reported build and runtime results:

- Candidate SHA-256: `b6b0bf672dfe2d3489f3d9523324a43c30331db0248dbfa5f7c36f4de892cf86` (20,564,072 bytes).
- Diagnostic run `cybert-qemu-arm64e-FkzaxGDn`: SMP 8/8, diagnostic PID 1,
  root md0, no reported panic. QEMU exit 124 was the configured timeout.
- Allocation: two 13,549,568-byte buffers, 827 distinct 16 KiB physical
  pages each (1,654 total). The IODMACommand segment lists covered the
  entire independently enumerated inventory: 33 front and 34 back segments.

```
CYBERT DMA ALLOC OK buffers=2 page=16384 pages_each=827 bytes_each=13549568 unmapped=1
CYBERT DMA SEGMENTS OK front=33 back=34 pages_each=827 unmapped=1
```

The helper is deliberately restricted to QEMU virt and uses `kUnmapped`.
It exercises real XNU memory descriptor preparation, physical inventory,
64-bit segment enumeration, independent CPU access and cleanup. It does
not pass addresses to a device or configure an IOMMU. The source audit found
the generic IOMapper interfaces, but no concrete display mapper in the
searched source directories. No physical cache coherency or scanout is verified.

Host regression: `make test-dma-alloc` exercises descriptor and ordered
inventory checks, backend lease rollback and quiescence, source staging,
marker parsing and mocked XNU allocation/segment cleanup. The owner's
full local regression also passed before the extended guest build; the
extended mock and parser passed locally. CI on the published subset is separate.

The staging helper is `tools/prepare_xnu_dma_alloc_probe.py`. Use only a
disposable, already assembled copy of the compatible open XNU tree:

```
python3 -B tools/prepare_xnu_dma_alloc_probe.py --stage-tree-copy /path/to/isolated/xnu
python3 -B tools/prepare_xnu_dma_alloc_probe.py --serial /path/to/serial.log --require-segments
```

The two commands stage and assess; they do not build or boot a kernel.
The owner's isolated ARM64e build and local QEMU runner supplied the runtime
evidence. Those machine-specific wrappers and all binaries, images and logs
remain local. The next integration requires an independently verified
display-domain mapping provider, map/unmap and TLB completion, quiescence
and hardware cache/scanout validation. Do not program physical OVL registers
from unmapped addresses or model descriptors.

## 4 KiB subpage extension and SMP regression

Owner-reported candidate `3c65eb9be0f4726ae06e4ee1c5455b86b0507c6f1b0d14052c7dbf4df13ec2b8`
(20,564,080 bytes) passed the allocation, segment and 3,308-unit-per-buffer
physical subpage/CPU sample markers twice (`PLSSc9Ei`, `WNbEcPjP`). The
segment counts were 33/34 and 33/33 respectively. Both runs reached
diagnostic PID 1 without a reported panic but only 1/8 CPUs reached RUNNING.
The new candidate is not a full SMP pass. In the previously exported XNU
source, stage 1 is written by the boot CPU before PSCI CPU_ON; stage 2 is
reported by the secondary in arm_init_cpu. CPU_ON success and affinity ON
do not establish entry into that C code. Compare input hashes and the
QEMU-only secondary-context loader marker with FkzaxGDn before attributing
the regression to kernel changes. Retest both kernels with the exact known
good loader under identical settings. The local runner now preserves DMA
assessment even if SMP fails, while returning a nonzero overall status.
No additional runtime or physical hardware evidence has been collected.

## Synthetic transfer verifier (host-only)

The owner subsequently confirmed the corrected loader SHA prefix `c48038da`
restored SMP for the subpage candidate (`RSNJvcBN`, 2/2; `aVPR7vYB`, 8/8),
with both independent boot/SMP and DMA assessments returning 0. This
consolidates the unmapped allocation milestone, not a device DMA verdict.

The synthetic image generator and callback verifier were also exercised
with a 16 MiB file, yielding 13,549,568 bytes, 207 chunks and 3,308 4 KiB
units per successful read, plus detection of a flipped bit in the word
starting at offset 5,054,464. The reported markers originate in
`tools/test_virtio_dma_probe.c`, whose callback uses `fread`, not VirtIO.
The earlier host test counted two releases of a single reused allocation;
it now allocates two separate buffers and counts each only after `free`,
and every marker explicitly includes HOST. The generator's three tests
and the corrected host C11 test passed locally with MSVC `/W4 /WX`.

Before guest integration, the existing QEMU VirtIO block driver's completion
contract must be reviewed: its timeout path leaves an outstanding request
owned by the device, so an error return is not permission to free or reuse
the destination. A guest diagnostic must retain the allocation on an
ambiguous completion until it can independently establish device quiescence.
It must distinguish transport completion, exact content and safe release.
No guest device transfer using this verifier has been demonstrated yet.

## Guest VirtIO transfer (owner-reported successful run)

`cybert-vdma-qemu-so1d_9fh` passed on eight QEMU virt vCPUs with the
subpage kernel `3c65eb9be0f4726ae06e4ee1c5455b86b0507c6f1b0d14052c7dbf4df13ec2b8`,
loader `c48038da6f934b23d015649314a25cab788152500fbd68de82c841aceca47fe2`
and synthetic image `a147f3811a503d2308aef0237071413b5175a1e59781cdcd1e8e4cb89c4ff450`.
The owner reports 207 chunks and 3,308 units per 13,549,568-byte buffer,
two successful comparisons and munmap calls, 8/8 SMP, and no panic in
the captured serial output. The local runner `tools/test_virtio_dma_qemu.py`
uses pread from `/dev/rvblk0` on a read-only synthetic device and terminates
QEMU after seeing its success markers; exit 0 is the runner result, not a
verified natural guest shutdown. No logs were independently read in WSL.

This validates the emulated storage read/content path, not direct DMA into
the two user mmap allocations. The local upstream `virtio_blk.c` uses
physical addresses from `kvtophys` for kernel data segments, and creates
`rvblk0` as a block node and `rrvblk0` as a character node (the latter
explicitly uses a kernel bounce buffer and uiomove). Confirm the exact
compiled source before attributing a specific path to the candidate.
The local character path also frees its bounce buffer after an I/O error,
while the inner timeout path states that the device can still own the
request. User-space quarantine does not fix that kernel ownership problem.

The next IOMapper milestone should begin with explicit pinned-kernel-buffer
ownership and independently established completion/quiescence, then an
opt-in mapping experiment with an actual registered mapper for a disposable
QEMU device. Distinct IOVAs, translation checks, mapped IODMACommand
segments, transfer content and cleanup must all be observed before claiming
mapped device DMA. A software-only mapper fixture is an intermediate test,
not a real device translation or proof for MT6897.

## Phase 3A candidate and 3B software table

The optional `CYBERT_VIRTIO_OWNERSHIP=1` isolated-build switch stages
`prepare_xnu_virtio_ownership.py` into the copied assembled XNU source,
not upstream. Both paths now submit only a persistent 64 KiB device-owned
bounce and copy results into caller memory under the request lock. Timeout,
unexpected used-index/head/length or nonzero device status permanently
quarantines that one allocation and disables further requests. No release
or reset-based reclamation is attempted, even on orderly teardown; VM
destruction reclaims the allocation. This costs an extra copy; recovery and
throughput are intentionally deferred. The runner accepts
`--require-owned-bounce` to check binary/serial evidence. Local staging and
C11 ownership tests passed (including 16-bit ring wrap, malformed metadata
and late completion after quarantine); actual guest build and timeout
injection are pending.

The 3B software-only table copies 827 discontiguous synthetic 16 KiB pages
into 3,308 nonidentity 4 KiB translation entries, rejects duplicate pages,
checks the generation and range on lookup, and refuses unmap without a
quiescence assertion. Local C11 tests passed. It does not subclass or
register XNU IOMapper; exact class virtual interfaces from the user's XNU
tree must be reviewed before building an explicit isolated subclass.
No IOVA from this model is sent to VirtIO, SMMUv3 or MT6897 hardware.

## Resolution: pinned QEMU SMP loader (2027-01-02)

Comparing `inputs.sha256` isolated the cause to `LOADER_EFI`:

- `FkzaxGDn` used `cybert-qemu-smp-loader-IOw543RJ/loader.efi` (`c48038da6f934b23d015649314a25cab788152500fbd68de82c841aceca47fe2`), emitting `pac: secondary context prepared for QEMU` and reaching `8/8 (RRRRRRRR)`.
- `PLSSc9Ei` and `WNbEcPjP` fell back to `upstream/hakios-xnu-kernel/arch/arm64/boot/loader.efi` (`fe646807c8caf36f8e7374c7aa9ddfe5d94b13ef0a4eeb891053d50adf1f5daa`), missing that marker and stalling at `stage=1`.

Retesting the exact `EPnAIXk1` kernel (`3c65eb9be0f4726ae06e4ee1c5455b86b0507c6f1b0d14052c7dbf4df13ec2b8`) with the pinned `IOw543RJ` loader passed both counts with zero panics and exit code `0`:

- `cybert-qemu-arm64e-RSNJvcBN` (`CPUS=2`): `CYBERT SMP READY: 2/2 (RR)`, `front=33 back=34`, `SUBPAGES OK unit=4096 units_each=3308 cpu_rw=1 unmapped=1`, `boot/SMP=0 DMA=0`.
- `cybert-qemu-arm64e-aVPR7vYB` (`CPUS=8`): `CYBERT SMP READY: 8/8 (RRRRRRRR)`, `front=33 back=34`, `SUBPAGES OK unit=4096 units_each=3308 cpu_rw=1 unmapped=1`, `boot/SMP=0 DMA=0`.

The local QEMU runner now defaults to the `IOw543RJ` loader when present and enforces its SHA-256 for multi-CPU DMA probe runs (`ALLOW_UNPINNED_LOADER=1` overrides).

Next QEMU milestone (emulated only, not physical MT6897 IOMMU): exercise a synthetic read-only VirtIO device transfer into XNU-allocated buffers, verify byte-exact content match and completion/cleanup, and repeat at 8 CPUs.

## Phase 3A observed; Phase 3B explicit IOMapper candidate

User-reported 3A build `cybert-xnu-arm64e-4jgJBZFN` (SHA-256
`fcb3aefee1d2f8afb9f87545d778caebac1feb291575444580b29e66152d3559`)
and `cybert-vdma-qemu-v25grp95` passed 8/8, owned 64 KiB bounce,
13,549,568-byte transfer/content comparison, completion and no quarantine or
panic. This is the successful read path, not guest timeout injection.

3B adds an isolated `CybertDiagnosticIOMapper` based on the six virtual
methods in XNU 12377.121.6. It is never started, attached or registered;
the explicit `kMapped` command holds the mapper. Two buffers are tested
sequentially, with disjoint synthetic IOVA ranges, including every 4 KiB
translation and last byte, out-of-range rejection, exact unmap and subsequent
invalidation. The independent inventory is obtained before the mapper runs;
the callback queries the pinned descriptor separately. No IOVA reaches a
device. No system mapper replacement, IOMMU programming, or hardware access.

Build with `CYBERT_DMA_ALLOC_PROBE=1 CYBERT_VIRTIO_OWNERSHIP=1
CYBERT_IOMAPPER_PROBE=1 bash local-ios27-build-va43-xnu.sh --build`.
Run with `DMA_ALLOC_PROBE=1 IOMAPPER_PROBE=1`, the pinned SMP loader and
diagnostic APFS only. The parser requires one `CYBERT IOMAPPER OK` marker
reporting two maps/unmaps, 3308 units each on 16 KiB XNU, nonidentity,
invalidation, unchanged system mapper and `device=0`. Host tests exercise
callback contracts and marker rejection; the ARM64e build and QEMU runtime
remain pending. Real device mapping, delivery and IOMMU fault handling are
separate later milestones.

### 3B runtime result (user-reported)

`cybert-xnu-arm64e-iMTYSj3N` (SHA-256
`f2fe3b3592a6beb7eb0e584ec9fc89f01668e1f05bbaea2f5aeec95814705049`)
with the pinned SMP loader passed `cybert-qemu-arm64e-fL6YmvXJ` at 8 CPUs,
including 2 maps, 2 unmaps, 3308 subpages each, nonidentity, invalidation,
unchanged global mapper and zero panics. `OSTypeAlloc` returned a raw pointer
in that configuration; the user corrected the call to pass `mapper` directly.
This evidence is about map/unmap callbacks, not a complete audit of the
OSObject reference lifetime. The kernel remains a separate diagnostic build.

## Phase 3C.1: independent PCI/SMMUv3 reference (candidate)

The existing XNU VirtIO-MMIO path does not establish PCI translation. The
new reference uses a disposable ARM64 Linux guest and QEMU's educational
PCI device `edu` (1234:11e8), not host PCI passthrough, physical MediaTek,
Apple firmware, or any proprietary filesystem. The kernel uses its real
DMA API and SMMUv3 driver. Two individually allocated 4 KiB pages are
mapped with different DMA directions and nonidentity IOVAs, then submitted
to the EDU engine (RAM -> device -> RAM). All 4096 received bytes are
verified. Both maps are removed and their IOVA lookups must be invalid;
timeout retains both mappings and backing pages until VM destruction.

The runner also requires QEMU `smmuv3_translate_success` events matching
both device Stream ID / IOVA / PA tuples and appropriate permissions.
A second boot with `iommu=none` must reject the missing translated domain
before DMA submission. Neither VM has networking, attached disks,
interactive monitor, or PCI passthrough. The input kernel/module/initramfs
hashes are checked again after both runs.

Build from an already available Linux source tree (e.g. upstream v6.12),
without modifying the XNU tree or loading a module on the host:

```sh
make test-smmuv3-reference-parser
bash tools/smmuv3_reference/build.sh "$HOME/workspace/linux-6.12"
```

Use the build directory printed by the script:

```sh
LINUX_REF="$HOME/workspace/cybert-smmuv3-linux-XXXXXXXX"
python3 -B tools/test_smmuv3_reference_qemu.py \
  --kernel "$LINUX_REF/build/arch/arm64/boot/Image" \
  --module "$LINUX_REF/module/cybert_edu_dma.ko" --cpus 8
```

The runner writes both serial logs, QEMU trace logs, commands and an
assessment JSON under a new evidence directory. Local parser/archive
tests exercise positive and negative evidence, including trace mismatch.
The module build and actual guest runtime are pending. A passing reference
does **not** validate the XNU mapper, MT6897 IOMMU, or iOS. The next XNU
milestone requires a separately isolated PCI enumeration/EDU driver and
an SMMUv3 backend with table ownership, invalidation and fault handling.

### Phase 3C.1 verified results (2027-01-02)

- Parser suite (`make test-smmuv3-reference-parser`): `5/5 OK` (`0.001s`).
- Build script syntax (`bash -n tools/smmuv3_reference/build.sh`): OK.
- Isolated official Linux `6.12` source (`$HOME/workspace/linux-6.12`, built with `LLVM-20`, `JOBS=8`, no changes to XNU or Android):
  - Build directory: `/home/felli/workspace/cybert-smmuv3-linux-CW5CKPsE`
  - `Image` SHA-256: `229eba6f195bfb630c1bb1714f5d2a1d4dafac01f5059082e78199b14090d265`
  - `cybert_edu_dma.ko` SHA-256: `6c42ed11f26dbebd8ff1c94b5d2e7ffdc928c3651420db9a9321296c29d1e90b`
- QEMU `virt` (`--cpus 8`) evidence: `/home/felli/workspace/cybert-smmuv3-reference-rtrucq1v/assessment.json`
  - `initramfs.cpio` SHA-256: `a986387fda413ebf0ea6f6dba0a56fa9b5f2eb440e6acf338d0eaf61ec877037`
  - `inputs_unchanged: true`, **`reference_passed: true`**
  - Positive (`iommu=smmuv3`, exit `0`):
    - `CYBERT SMMU MAP OK pages=2 unit=4096 nonidentity=1 domain=dma`
    - `CYBERT SMMU ROUTE sid=0x8 src_iova=0xfffff000 src_pa=0x4390c000 dst_iova=0xffffe000 dst_pa=0x4539b000`
    - `CYBERT SMMU TRANSFER OK bytes=4096 operations=2 content_match=1`
    - `CYBERT SMMU UNMAP OK pages=2 invalidated=2 freed=2`
    - QEMU trace (`trace_events: 2`):
      - `smmuv3_translate_success smmuv3-iommu-memory-region-8-1 sid=0x8 iova=0xfffff000 translated=0x4390c000 perm=0x1`
      - `smmuv3_translate_success smmuv3-iommu-memory-region-8-1 sid=0x8 iova=0xffffe000 translated=0x4539b000 perm=0x3`
  - Negative (`iommu=none`, exit `0`):
    - `CYBERT SMMU CONTROL REJECTED reason=no-strict-dma-domain submitted=0` (`trace_events: 0`, `control_rejected_before_dma: true`)
  - No kernel panic; `device_mapping_verified_in_xnu: false`; `physical_mt6897_verified: false`.

### Phase 3C.2 plan — XNU ARM64e PCI + SMMUv3 integration

Keep the Phase 3B `CybertDiagnosticIOMapper` intact (`f2fe3b35...`, non-identity software model) and add an isolated QEMU-only backend in stages:

1. **PCI ECAM probe (read-only):** enumerate QEMU `virt` generic PCIe host bridge (`1234:11e8` EDU device), verify StreamID derivation (`bus/dev/fn`), and print BAR0 size/address with zero DMA.
2. **Minimal SMMUv3 backend (QEMU-only):** allocate 4 KiB-aligned ST/CD/stage-1 translation tables, command queue, and event queue; validate `IDR0/1/5`, `CR0/CR0ACK`, and `CFGI_STE`/`TLBI_NH_VA` command completion before enabling `SMMUEN`.
3. **Wire `CybertDiagnosticIOMapper` to stage-1 PTEs:** keep explicit `kMapped` selection and `gSystem` untouched; back `iovmMapMemory`/`iovmUnmapMemory` with live 4 KiB PTE writes + command-queue invalidation + `EVTQ` fault check.
4. **EDU 4 KiB round-trip + negative control in XNU (8 CPUs):** repeat `RAM -> EDU -> RAM` with non-identity IOVAs, verify `smmuv3_translate_success` in QEMU trace, reject `iommu=none` before submitting DMA, and unmap/invalidate cleanly.

### Phase 3C.2A verified results (2027-01-02)

Read-only PCI/ECAM + SMMUv3 topology discovery inside XNU `12377.121.6` ARM64e (QEMU `virt` only; zero register writes, zero destructive BAR0 sizing, zero DMA, `gSystem` untouched):

- **QEMU DTB topology** (`virt,gic-version=3,iommu=smmuv3 -device edu`):
  - `/pcie@10000000` (`pci-host-ecam-generic`): `0x4010000000`, size `0x10000000`, `iommu-map = <0x0 0x800b 0x0 0x10000>` (`sid = rid`).
  - `/smmuv3@9050000` (`arm,smmu-v3`): `0x09050000`, size `0x20000`, `#iommu-cells = 1`, `dma-coherent`, IRQs `0x4a..0x4d`.
  - Under `iommu=none`, `/smmuv3@9050000` and `iommu-map` are absent.
- **Files added:**
  - `kernel/cybert/cybert_pci_smmu_probe.h` (pure freestanding C read-only decoder)
  - `kernel/cybert/cybert_xnu_pci_smmu_probe.inc` (XNU probe caching `ml_io_map` permanently — avoiding `ml_io_unmap` panic at `vm_map.c:8065`)
  - `tools/prepare_xnu_pci_smmu_probe.py` (isolated staging helper + marker parser)
  - `tools/test_pci_smmu_probe.c` (`-Wall -Wextra -Werror -std=c11`, passed)
  - `tools/test_pci_smmu_probe.py` (`6/6 OK`, `0.005s`)
- **Isolated ARM64e XNU candidate** (`DMA_ALLOC_PROBE=1`, `VIRTIO_OWNERSHIP=1`, `IOMAPPER_PROBE=1`, `PCI_SMMU_PROBE=1`):
  - `/home/felli/workspace/cybert-xnu-arm64e-nBC2L1wC/xnu/BUILD/obj/mach.development.bcm2837`
  - Size: `20,583,312 B` · SHA-256: `c24a940112acc548dbdb441417e35f6c73b62a583d11f46bd6d0c65253d06ed3`
  - Note: first build (`Ab7ojZOp`) exposed that XNU `12377.121.6` `ml_io_map()` entries are permanent and `ml_io_unmap()` panics at `vm_map.c:8065`; fixed in `nBC2L1wC` by caching `static vm_offset_t`.
- **QEMU suite evidence:** `/home/felli/workspace/cybert-phase3c2a-nsdou6xy/assessment.json` (`34s`, **`inputs_unchanged: true`**, **`all_cases_passed: true`**):
  - `smmuv3-1cpu` (`4.52s`), `smmuv3-2cpu` (`6.02s`), `smmuv3-8cpu` (`7.52s`):
    - `CYBERT PCI EDU OK bdf=00:01.0 sid=0x8 vid=0x1234 did=0x11e8 cmd=0x0 bme=0 bar0=0x00000000`
    - `CYBERT SMMUV3 CAPS OK base=0x9050000 idr0=0xd44101a idr1=0x2730010 idr5=0x74 smmuen=0 s1p=1 gran4k=1 dma=0 writes=0`
    - `trace_events: 0`, `no_panic: true`, `pid1_ok: true`, all Phase 3A/3B markers (`ALLOC`, `SEGMENTS`, `SUBPAGES`, `IOMAPPER`) passed.
  - `none-8cpu-negative` (`5.52s`, `iommu=none`):
    - `CYBERT SMMUV3 CONTROL REJECTED reason=no-smmuv3-node dma=0 writes=0` (`phase_3c2a_negative_passed: true`, `trace_events: 0`, `no_panic: true`).
- **Scope note:** QEMU `virt` discovery only — does **not** validate MT6897 IOMMU/display hardware or original iOS boot. Next milestone: **Phase 3C.2B** (SMMUv3 stream/context/page table and CMDQ/EVTQ manager, host-tested first).

### Phase 3C.2B — SMMUv3 table & queue manager (host-tested, 2027-01-02)

Implemented freestanding ARM IHI 0070 descriptor, page-table, and queue helpers (zero MMIO writes, no `SMMUEN`, no device DMA):

- `kernel/cybert/cybert_smmuv3_tables.h`:
  - 64-byte `STE` encoder (`V=1`, `CFG=S1 (0b101)`, 64 B aligned CD PA, 44-bit OAS bound matching QEMU `IDR5=0x74`).
  - 64-byte `CD` encoder (`AA64=1`, `TG0=4 KiB`, `T0SZ=30` for 34-bit IOVA, `IPS=4` 44-bit, `ASID`, `MAIR0` Normal WB).
  - Stage-1 4 KiB `L1/L2/L3` helpers (non-identity enforcement, `RO`/`RW`, duplicate-map and double-unmap rejection).
  - 16-byte `CMDQ` encoders (`CFGI_STE`, `TLBI_NH_VA`, `CMD_SYNC`), wrap-bit circular ring helpers, 32-byte `EVTQ` decoder, and `GERROR ^ GERRORN` active-fault helper.
- `tools/test_smmuv3_tables.c`: passed strictly with `-Wall -Wextra -Werror -std=c11 -O2` (`Cybert SMMUv3 tables/CMDQ/EVTQ/GERROR host tests: OK`).

Next step: **Phase 3C.2C** (wire `cybert_smmuv3_tables.h` into `CybertDiagnosticIOMapper` behind explicit `kMapped` selection, keeping `gSystem` untouched), then **Phase 3C.2D** (4 KiB EDU DMA round-trip inside XNU with `smmuv3_translate_success` trace verification).
