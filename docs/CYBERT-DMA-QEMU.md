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

## Resolution: pinned QEMU SMP loader (2027-01-02)

Comparing `inputs.sha256` isolated the cause to `LOADER_EFI`:

- `FkzaxGDn` used `cybert-qemu-smp-loader-IOw543RJ/loader.efi` (`c48038da6f934b23d015649314a25cab788152500fbd68de82c841aceca47fe2`), emitting `pac: secondary context prepared for QEMU` and reaching `8/8 (RRRRRRRR)`.
- `PLSSc9Ei` and `WNbEcPjP` fell back to `upstream/hakios-xnu-kernel/arch/arm64/boot/loader.efi` (`fe646807c8caf36f8e7374c7aa9ddfe5d94b13ef0a4eeb891053d50adf1f5daa`), missing that marker and stalling at `stage=1`.

Retesting the exact `EPnAIXk1` kernel (`3c65eb9be0f4726ae06e4ee1c5455b86b0507c6f1b0d14052c7dbf4df13ec2b8`) with the pinned `IOw543RJ` loader passed both counts with zero panics and exit code `0`:

- `cybert-qemu-arm64e-RSNJvcBN` (`CPUS=2`): `CYBERT SMP READY: 2/2 (RR)`, `front=33 back=34`, `SUBPAGES OK unit=4096 units_each=3308 cpu_rw=1 unmapped=1`, `boot/SMP=0 DMA=0`.
- `cybert-qemu-arm64e-aVPR7vYB` (`CPUS=8`): `CYBERT SMP READY: 8/8 (RRRRRRRR)`, `front=33 back=34`, `SUBPAGES OK unit=4096 units_each=3308 cpu_rw=1 unmapped=1`, `boot/SMP=0 DMA=0`.

The local QEMU runner now defaults to the `IOw543RJ` loader when present and enforces its SHA-256 for multi-CPU DMA probe runs (`ALLOW_UNPINNED_LOADER=1` overrides).

Next QEMU milestone (emulated only, not physical MT6897 IOMMU): exercise a synthetic read-only VirtIO device transfer into XNU-allocated buffers, verify byte-exact content match and completion/cleanup, and repeat at 8 CPUs.
