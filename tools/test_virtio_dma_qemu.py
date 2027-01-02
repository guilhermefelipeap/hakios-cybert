#!/usr/bin/env python3
"""
Real in-QEMU VirtIO read-only DMA transfer verification for HakiOS Cybert.

Boots the already-built open XNU ARM64e kernel with the pinned IOw543RJ loader
and a disposable diagnostic APFS containing a `vdma` command that:
  1. Opens /dev/rvblk0 (QEMU virtio-blk-device backed by a 16 MiB synthetic
     read-only image — zero Apple or vendor data).
  2. Allocates two independent 13,549,568-byte (827 x 16 KiB) anonymous buffers.
  3. Reads front (offset 0) and back (offset 2 MiB) via real pread() -> VirtIO
     MMIO DMA descriptor chains in <= 64 KiB chunks.
  4. Poison-fills each buffer first and verifies every 8-byte word across all
     3,308 4 KiB subpages/buffer against mix64(seed ^ (off >> 3)).
  5. Quarantines (does NOT unmap/free) a buffer if a read fails/times out.
  6. Unmaps both buffers only after confirmed completion and prints markers.

Scope: emulated VirtIO DMA in QEMU virt only (not physical MT6897 IOMMU).
"""
from __future__ import annotations

import argparse
import hashlib
import os
import re
import shutil
import socket
import subprocess
import sys
import tempfile
import time
from pathlib import Path

APPROVED_LOADER_SHA256 = "c48038da6f934b23d015649314a25cab788152500fbd68de82c841aceca47fe2"
EXPECTED_MARKERS = (
    "CYBERT DMA TRANSFER OK bytes=13549568 chunks=207",
    "CYBERT DMA CONTENT MATCH OK bytes=13549568 subpages_4k=3308",
    "CYBERT DMA COMPLETION OK buffers=2 freed=2",
)

VDMA_CMD_C = r'''
#include "cybert_virtio_dma_probe.h"

#ifndef SYS_pread
#define SYS_pread  153
#endif
#ifndef SYS_mmap
#define SYS_mmap   197
#endif
#ifndef SYS_munmap
#define SYS_munmap 73
#endif
#ifndef PROT_READ
#define PROT_READ  0x1
#define PROT_WRITE 0x2
#endif
#ifndef MAP_PRIVATE
#define MAP_PRIVATE 0x0002
#define MAP_ANON    0x1000
#endif

struct vdma_fd_ctx {
	long fd;
};

static int
vdma_pread_cb(void *vctx, uint64_t src_off, void *dst, size_t len)
{
	struct vdma_fd_ctx *c = (struct vdma_fd_ctx *)vctx;
	size_t got = 0;

	while (got < len) {
		long n = syscall6(SYS_pread, c->fd, (long)((uint8_t *)dst + got),
		    (long)(len - got), (long)(src_off + got), 0, 0);
		if (n <= 0) {
			return -1;
		}
		got += (size_t)n;
	}
	return 0;
}

void
command_vdma(int argc, char **argv)
{
	(void)argc;
	(void)argv;
	const size_t len = (size_t)CYBERT_VDMA_FRAME_BYTES;
	long fd = syscall6(SYS_open, (long)"/dev/rvblk0", 0 /* O_RDONLY */, 0, 0, 0, 0);
	if (fd < 0) {
		say("CYBERT DMA FAIL: open /dev/rvblk0 failed\n");
		return;
	}

	void *b0 = (void *)syscall6(SYS_mmap, 0, (long)len,
	    PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
	void *b1 = (void *)syscall6(SYS_mmap, 0, (long)len,
	    PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
	if (b0 == (void *)-1 || b1 == (void *)-1 || b0 == b1) {
		say("CYBERT DMA FAIL: buffer mmap failed\n");
		if (b0 != (void *)-1) {
			syscall6(SYS_munmap, (long)b0, (long)len, 0, 0, 0, 0);
		}
		if (b1 != (void *)-1 && b1 != b0) {
			syscall6(SYS_munmap, (long)b1, (long)len, 0, 0, 0, 0);
		}
		syscall6(SYS_close, fd, 0, 0, 0, 0, 0);
		return;
	}

	struct vdma_fd_ctx ctx = { fd };
	struct cybert_vdma_stats st0 = { 0 };
	struct cybert_vdma_stats st1 = { 0 };

	int rc0 = cybert_vdma_run_buffer(vdma_pread_cb, &ctx,
	    (uint8_t *)b0, len, 0ULL, CYBERT_VDMA_SEED, &st0);
	if (rc0 != 0) {
		/* Quarantine buffer on I/O error/timeout in case device still holds it. */
		say(rc0 == -2 ? "CYBERT DMA FAIL: front content mismatch\n"
		              : "CYBERT DMA TIMEOUT QUARANTINE: front buffer retained\n");
		syscall6(SYS_close, fd, 0, 0, 0, 0, 0);
		return;
	}

	int rc1 = cybert_vdma_run_buffer(vdma_pread_cb, &ctx,
	    (uint8_t *)b1, len, 2ULL * 1024ULL * 1024ULL, CYBERT_VDMA_SEED, &st1);
	if (rc1 != 0) {
		say(rc1 == -2 ? "CYBERT DMA FAIL: back content mismatch\n"
		              : "CYBERT DMA TIMEOUT QUARANTINE: back buffer retained\n");
		syscall6(SYS_munmap, (long)b0, (long)len, 0, 0, 0, 0);
		syscall6(SYS_close, fd, 0, 0, 0, 0, 0);
		return;
	}

	syscall6(SYS_close, fd, 0, 0, 0, 0, 0);

	unsigned freed = 0;
	if (syscall6(SYS_munmap, (long)b0, (long)len, 0, 0, 0, 0) == 0) {
		freed++;
	}
	if (syscall6(SYS_munmap, (long)b1, (long)len, 0, 0, 0, 0) == 0) {
		freed++;
	}

	say("CYBERT DMA TRANSFER OK bytes=");
	say_number((uint64_t)len);
	say(" chunks=");
	say_number(st0.chunks);
	say("\n");

	say("CYBERT DMA CONTENT MATCH OK bytes=");
	say_number((uint64_t)len);
	say(" subpages_4k=");
	say_number(st0.subpages_4k);
	say("\n");

	say("CYBERT DMA COMPLETION OK buffers=");
	say_number(st0.buffers_completed + st1.buffers_completed);
	say(" freed=");
	say_number(freed);
	say("\n");
}
'''


def sha256_file(path: Path) -> str:
    h = hashlib.sha256()
    with path.open("rb") as f:
        for chunk in iter(lambda: f.read(1024 * 1024), b""):
            h.update(chunk)
    return h.hexdigest()


def build_vdma_apfs(work: Path, upstream: Path, cybert: Path, env: dict[str, str]) -> Path:
    temp = work / "vdma-diagnostic"
    src = temp / "tools/qemu-init"
    shutil.copytree(upstream / "tools/qemu-init", src)
    for rel in ("tools/qemu-root.sh", "kernel/host/llvm/place-kernel.py", "tools/apfs/mkapfs.py"):
        dst = temp / rel
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(upstream / rel, dst)
    shutil.copyfile(cybert / "kernel/cybert/cybert_virtio_dma_probe.h", src / "cybert_virtio_dma_probe.h")

    devices_c = src / "devices.c"
    devices_c.write_text(devices_c.read_text() + "\n" + VDMA_CMD_C)

    init_h = src / "init.h"
    ih = init_h.read_text()
    if "command_vdma" not in ih:
        ih = ih.replace(
            "void command_input(int argc, char **argv);",
            "void command_input(int argc, char **argv);\nvoid command_vdma(int argc, char **argv);",
            1,
        )
        init_h.write_text(ih)

    main_c = src / "main.c"
    mc = main_c.read_text()
    anchor = '{ "input", "[COUNT] what the touch screen and the buttons say", command_input },'
    if mc.count(anchor) != 1:
        raise RuntimeError("Could not locate command_input anchor in qemu-init/main.c")
    mc = mc.replace(
        anchor,
        anchor + '\n\t{ "vdma", "synthetic read-only VirtIO DMA transfer probe", command_vdma },',
    )
    main_c.write_text(mc)

    root_apfs = work / "vdma.apfs"
    clang = shutil.which("clang", path=env["PATH"])
    if not clang:
        raise RuntimeError("Missing clang")
    subprocess.run(
        ["bash", str(temp / "tools/qemu-root.sh"), str(root_apfs)],
        check=True,
        env=dict(env, XNU_CLANG_DIR=str(Path(clang).parent)),
    )
    return root_apfs


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--kernel", type=Path, required=True)
    ap.add_argument("--loader", type=Path, required=True)
    ap.add_argument("--synthetic-image", type=Path, required=True)
    ap.add_argument("--cpus", type=int, default=8, choices=(1, 2, 4, 8))
    ap.add_argument("--timeout", type=int, default=120)
    ap.add_argument("--require-owned-bounce", action="store_true")
    args = ap.parse_args()

    cybert = Path(__file__).resolve().parents[1]
    upstream = cybert.parent / "upstream/hakios-xnu-kernel"
    boot = upstream / "arch/arm64/boot"

    loader_sha = sha256_file(args.loader)
    owned_marker = "CYBERT VIRTIO DMA OWNED BOUNCE bytes=65536"
    if args.require_owned_bounce and b"CYBERT VIRTIO DMA OWNED BOUNCE" not in args.kernel.read_bytes():
        raise SystemExit("Kernel lacks owned-bounce diagnostic")
    if args.cpus > 1 and loader_sha != APPROVED_LOADER_SHA256:
        raise SystemExit(f"Refusing unpinned loader {loader_sha}; expected {APPROVED_LOADER_SHA256}")

    env = dict(os.environ)
    env["PATH"] = "/usr/lib/llvm-20/bin:" + env.get("PATH", "")

    work = Path(tempfile.mkdtemp(prefix="cybert-vdma-qemu-", dir=str(Path.home() / "workspace")))
    print(f"Evidence directory: {work}")
    print(f"Kernel SHA-256: {sha256_file(args.kernel)}")
    print(f"Loader SHA-256: {loader_sha}")
    print(f"Image  SHA-256: {sha256_file(args.synthetic_image)}")

    root_apfs = build_vdma_apfs(work, upstream, cybert, env)
    payload = work / "payload.bin"
    cmdline = f"-v cpus={args.cpus} rd=md0 serial=3 console_screen=1 virtio_blk=1 vmcomp_ecluster=0 vmcomp_threads={2 if args.cpus > 1 else 1} tl_console=1"
    subprocess.run(
        [
            "python3", "-B", str(boot / "mkpayload.py"), "-o", str(payload),
            f"kernel={args.kernel}",
            f"ramdisk={root_apfs}",
            f"--cmdline={cmdline}",
        ],
        check=True,
        env=env,
    )

    subprocess.run(
        [
            "sh", str(cybert / "loader/mt6897/build.sh"),
            "--qemu",
            "--with-efi", str(args.loader),
            "--with-payload", str(payload),
        ],
        check=True,
        env=env,
    )
    stage1 = cybert / "loader/mt6897/build/stage1.qemu"

    sock_path = work / "console.sock"
    serial_log = work / "serial.log"
    srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    srv.bind(str(sock_path))
    srv.listen(1)
    srv.settimeout(30)

    qemu_cmd = [
        "qemu-system-aarch64",
        "-M", "virt,gic-version=3",
        "-cpu", "neoverse-n2",
        "-smp", str(args.cpus),
        "-m", "6G",
        "-display", "none",
        "-device", "ramfb",
        "-monitor", "none",
        "-no-reboot",
        "-nic", "none",
        "-kernel", str(stage1),
        "-chardev", f"socket,id=ser,path={sock_path},reconnect=0",
        "-serial", "chardev:ser",
        "-global", "virtio-mmio.force-legacy=false",
        "-drive", f"file={args.synthetic_image},format=raw,if=none,id=vdma_ro,readonly=on",
        "-device", "virtio-blk-device,drive=vdma_ro",
    ]

    proc = subprocess.Popen(qemu_cmd, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    buf = bytearray()
    sent_vdma = False
    deadline = time.monotonic() + args.timeout
    try:
        conn, _ = srv.accept()
        conn.settimeout(0.5)
        while time.monotonic() < deadline:
            try:
                chunk = conn.recv(4096)
                if not chunk:
                    break
                buf.extend(chunk)
            except socket.timeout:
                pass
            text = buf.decode("utf-8", errors="replace")
            if not sent_vdma and "a shell on the console:" in text and "\n# " in text:
                conn.sendall(b"vdma\n")
                sent_vdma = True
            if sent_vdma and all(m in text for m in EXPECTED_MARKERS):
                break
        conn.close()
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=5)
        except subprocess.TimeoutExpired:
            proc.kill()
            proc.wait()
        srv.close()

    serial_text = buf.decode("utf-8", errors="replace")
    serial_log.write_text(serial_text)

    smp_expected = f"CYBERT SMP READY: {args.cpus}/{args.cpus} ({'R' * args.cpus})"
    ok = True
    print("\n=== RESULTS ===")
    for label, cond in (
        (smp_expected, smp_expected in serial_text),
        *(([(owned_marker, owned_marker in serial_text)]) if args.require_owned_bounce else []),
        *((m, m in serial_text) for m in EXPECTED_MARKERS),
        ("no kernel DMA quarantine", "CYBERT VIRTIO DMA QUARANTINED" not in serial_text),
        ("no panic", not re.search(r"(?i)panic\(", serial_text)),
    ):
        print(f"  [{'PASS' if cond else 'FAIL'}] {label}")
        if not cond:
            ok = False

    if not ok:
        print("\n=== TAIL OF SERIAL ===")
        print("\n".join(serial_text.splitlines()[-40:]))
        return 1
    print(f"\nALL_VIRTIO_DMA_QEMU_CHECKS_PASSED ({work})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
