# Cybert display presenter - first host milestone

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

## Evidence (host only)

- Microsoft C compiler, C11, `/W4 /WX`: presenter fixture passed 120 synthetic
  60 Hz intervals, invalid geometry, ordering, frame ownership and drops.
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

The results above are from the owner's local working tree. This PR carries only the presenter/compositor and guest test; physical topology follow-up remains local. No firmware, binaries, captured screenshots or logs are included.
