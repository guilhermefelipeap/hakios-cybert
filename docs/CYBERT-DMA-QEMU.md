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
