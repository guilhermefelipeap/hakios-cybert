"""Boot the local Stage1 and mini-UEFI, with the sibling loader and diagnostic APFS."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess as sp
import tempfile
import time

from qemu_input import send, gesture, validate_input
from teste_qemu import assess, memory_metrics

# Reference PPM from four identical captures on QEMU 8.2.2.
REFERENCE = "5770ccb6c6d7ca327b383c9170d451e06ad036cb48922363a004a1c91379eb2f"

ROOT = Path(__file__).resolve().parents[1]
BOOT = ROOT.parent / "upstream/hakios-xnu-kernel/arch/arm64/boot"
IMAGES = ROOT / "loader/mt6897/build/ios27-offline"


def run(cpus, boot, images, control=False, panel=False, interactive=False, goodix=False, compositor=False):
    affinity = "" if control else " vmcomp_ecluster=0 vmcomp_threads=2"
    logs = ROOT / "logs"
    logs.mkdir(exist_ok=True)
    out = Path(tempfile.mkdtemp(prefix="stage1-", dir=logs))
    print(out, flush=True)
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        for folder in ("loader/mt6897", "drivers", "payload/fbdiag"):
            dest = work / folder
            dest.mkdir(parents=True)
            for f in (ROOT / folder).iterdir():
                if f.suffix in (".c", ".h", ".S", ".ld", ".sh"):
                    shutil.copyfile(f, dest / f.name)
        env = os.environ.copy()
        if Path("/usr/lib/llvm-20/bin").is_dir():
            env["PATH"] = "/usr/lib/llvm-20/bin:" + env["PATH"]
        root = images / "root.apfs"
        if panel:
            import cybert_panel
            root = cybert_panel.build(work, boot, env, goodix)
        elif compositor:
            import cybert_guest_compositor
            root = cybert_guest_compositor.build(work, boot, env)
        sp.run(["python3", boot / "mkpayload.py", "-o", "payload.bin",
                f"kernel={images}/kernel.bin", f"ramdisk={root}",
                f"--cmdline=-v cpus={cpus} rd=md0 serial=3 console_screen=1 virtio_input=1{affinity}"],
               cwd=work, check=True)
        if (work / "payload.bin").stat().st_size > 64 << 20:
            raise ValueError("XNUP exceeds reserved region")
        sp.run(["sh", "loader/mt6897/build.sh", "--qemu", "--with-efi",
                boot / "loader.efi", "--with-payload", work / "payload.bin"], cwd=work, env=env, check=True)
        # Poll a Linux-local file. Concurrent reads of a growing file on
        # WSL's Windows mount can raise ENODATA. Archive after QEMU exits.
        log = work / "serial.log"
        os.mkfifo(work / "monitor.in")
        os.mkfifo(work / "monitor.out")
        cmd = ["qemu-system-aarch64", "-M", "virt,gic-version=3", "-cpu", "cortex-a76",
               "-smp", str(cpus), "-m", "6G", "-display", "gtk,zoom-to-fit=on" if interactive else "none", "-device", "ramfb",
               "-global", "virtio-mmio.force-legacy=false", "-device", "virtio-keyboard-device",
               "-device", "virtio-tablet-device", "-qmp", "pipe:monitor", "-chardev", f"stdio,id=uart,logfile={log}",
               "-serial", "chardev:uart", "-no-reboot", "-nic", "none",
               "-kernel", "loader/mt6897/build/stage1.qemu"]
        with ((work / "monitor.in").open("r+b", buffering=0) as tx,
              (work / "monitor.out").open("r+b", buffering=0) as rx,
              sp.Popen(cmd, cwd=work, stdin=sp.PIPE, stdout=sp.DEVNULL) as proc):
            try:
                send(tx, rx, "qmp_capabilities")
                if panel:
                    return cybert_panel.exercise(proc, tx, rx, log, work, out, interactive, goodix)
                if compositor:
                    return cybert_guest_compositor.exercise(proc, tx, rx, log, work, out, cpus)
                injected = False
                deadline = time.monotonic() + 90
                commands = iter((b"sysctl hw.ncpu hw.activecpu hw.memsize hw.pagesize kern.osrelease",
                                 b"ps", b"mmap /sbin/launchd", b"fork", b"shm", b"ps", b"ioreg 12", b"draw", b"input 5", b"draw"))
                consumed = 0
                while proc.poll() is None and time.monotonic() < deadline:
                    time.sleep(.25)
                    serial = log.read_bytes() if log.exists() else b""
                    # Wait for the next prompt so serial echo cannot corrupt results.
                    prompts = serial.count(b"\n# ")
                    if prompts > consumed:
                        command = next(commands, None)
                        if command:
                            proc.stdin.write(command + b"\n")
                            proc.stdin.flush()
                        consumed = prompts
                    if not injected and b"input: waiting for 5 records" in serial:
                        send(tx, rx, "screendump", filename="before.ppm")
                        gesture(tx, rx)
                        injected = True
                    if serial.count(b"draw: ") >= 2 or b"panic(" in serial or b"input: no input" in serial:
                        break
                if proc.poll() is None:
                    time.sleep(1)
                    send(tx, rx, "screendump", filename="screen.ppm")
                    send(tx, rx, "quit")
                    proc.wait(timeout=10)
            finally:
                if proc.poll() is None:
                    proc.kill()
                    proc.wait()
                if log.exists():
                    shutil.copyfile(log, out / log.name)
        log = out / "serial.log"
        serial = log.read_text(errors="replace")
        errors = assess(serial, cpus, False, True, userspace=True)
        if errors:
            raise RuntimeError(f"{log}: {errors}")
        events = validate_input(serial)
        for pattern in ("<class IOCoreSurfaceRoot>", "<class IOMobileFramebuffer>",
                        "STAGE1 RAMFB READY", "STAGE1 HANDOFF READY", "XNULOADER v3",
                        "display 916 x 2034 at 4c000000", "phys window .*claim status 0",
                        "Darwin Kernel Version", "BSD root: md0", 'apfs: volume 0 "Root"',
                        "user space: /sbin/launchd, pid 1", rf"processors +{cpus}\b",
                        rf"hw\.activecpu: +{cpus}\b", r"hw\.memsize: +[1-9]\d+",
                        "draw: a picture of 1125 x 2436",
                        "a shell on the console"):
            if not re.search(pattern, serial):
                raise RuntimeError(f"Missing {pattern} in {log}")
        if "panic(" in serial or "STAGE2_UEFI_HANDOFF" in serial:
            raise RuntimeError("panic or stub fallback")
        shot = work / "screen.ppm"
        if not shot.exists():
            raise RuntimeError("no ramfb capture")
        shutil.copyfile(shot, out / shot.name)
        with shot.open("rb") as f:
            if f.readline().strip() != b"P6":
                raise RuntimeError("bad capture")
            width, height = map(int, f.readline().split())
            if (width, height) != (916, 2034):
                raise RuntimeError("ramfb mode mismatch")
            if f.readline().strip() != b"255":
                raise RuntimeError("unexpected pixel format")
            data = f.read()
            if len(data) != width * height * 3 or len(set(data)) < 16:
                raise RuntimeError("empty or incomplete ramfb")
        digest = hashlib.sha256(shot.read_bytes()).hexdigest()
        warnings = serial.count("failed to bind thread to pset type")
        before = work / "before.ppm"
        shutil.copyfile(before, out / before.name)
        initial = hashlib.sha256(before.read_bytes()).hexdigest()
        metrics = dict(memory_metrics(serial), control=control, affinity_warnings=warnings,
                       input_events=events, before_sha256=initial,
                       ppm_sha256=digest, matches_reference=initial == digest == REFERENCE)
        (out / "metrics.json").write_text(json.dumps(metrics, indent=2) + "\n")
        if not control and (warnings or "vmcomp_ecluster=0" not in serial):
            raise RuntimeError(f"Unexpected compressor affinity in {log}")
        if initial != REFERENCE or digest != REFERENCE:
            raise RuntimeError(f"Frame differs from reference: {out / shot.name}")
        print(f"OK Stage1/EFI/XNU/APFS, {cpus} CPUs, ramfb {width}x{height}, touch + Home")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cpus", type=int, choices=(1, 2, 4, 8), default=4)
    parser.add_argument("--boot", type=Path, default=BOOT)
    parser.add_argument("--images", type=Path, default=IMAGES)
    parser.add_argument("--control", action="store_true",
                        help="Keep Darwin's original compressor affinity for comparison")
    parser.add_argument("--panel", action="store_true", help="Test the interactive diagnostic panel")
    parser.add_argument("--window", action="store_true", help="Open the panel in a GTK window")
    parser.add_argument("--goodix", action="store_true", help="Panel with synthetic Berlin-D contacts")
    parser.add_argument("--compositor", action="store_true", help="Guest CPU compositor and virtual display pixel test")
    args = parser.parse_args()
    if args.compositor and (args.panel or args.window or args.goodix):
        parser.error("--compositor is a separate diagnostic mode")
    run(args.cpus, args.boot.resolve(), args.images.resolve(), args.control, args.panel or args.window or args.goodix, args.window, args.goodix, args.compositor)
