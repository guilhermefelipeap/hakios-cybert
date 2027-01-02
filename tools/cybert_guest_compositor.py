"""Exercise the CPU compositor through the diagnostic guest's IOSurface swap ABI.

Only a fresh diagnostic APFS is built; no original system file is used.
"""
from pathlib import Path
import shutil
import subprocess
import time

from qemu_input import send


def build(work, boot, env):
    upstream = boot.parents[2]
    temp = work / "compositor-diagnostic"
    src = temp / "tools/qemu-init"
    shutil.copytree(upstream / "tools/qemu-init", src)
    for name in ("tools/qemu-root.sh", "kernel/host/llvm/place-kernel.py", "tools/apfs/mkapfs.py"):
        (temp / name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(upstream / name, temp / name)
    tools = Path(__file__).resolve().parent
    for name in ("cybert_cpu_compositor.c", "cybert_cpu_compositor.h"):
        shutil.copyfile(tools.parent / "drivers" / name, src / name)
    shutil.copyfile(tools / "panel/guest_compositor.h", src / "guest_compositor.h")
    path = src / "iokit.c"
    code = path.read_text()
    signature = "void\ncommand_draw(int argc, char **argv)\n{"
    paint = "paint((uint32_t *)base, width, height, row_bytes);"
    if code.count(signature) != 1 or code.count(paint) != 1 or "FB_SWAP_END" not in code:
        raise ValueError("Unsupported diagnostic IOKit source")
    code = code.replace(signature, '#include "guest_compositor.h"\n' + signature)
    code = code.replace(paint, '''if (argc == 2 && (same(argv[1], "compose-a") || same(argv[1], "compose-b"))) {
        if (width != 1125 || height != 2436 || row_bytes != width * 4 ||
            guest_composite((uint8_t *)base, width, height, row_bytes, same(argv[1], "compose-b"))) {
            say("compositor: rejected surface\\n");
            return;
        }
        say(same(argv[1], "compose-b") ? "compositor: pattern B ready\\n" : "compositor: pattern A ready\\n");
    } else {
        ''' + paint + '''
    }''')
    path.write_text(code)
    root = work / "compositor.apfs"
    clang = shutil.which("clang", path=env["PATH"])
    if not clang:
        raise RuntimeError("Missing clang")
    subprocess.run(["bash", temp / "tools/qemu-root.sh", root], check=True,
                   env=dict(env, XNU_CLANG_DIR=str(Path(clang).parent)))
    return root


def validate_capture(data, pattern_b):
    header = b"P6\n916 2034\n255\n"
    if not data.startswith(header) or len(data) != len(header) + 916 * 2034 * 3:
        return False
    # Deep interiors, not resampling edges. Coordinates are display pixels.
    # Guest BGRA gets captured as RGB. Half-alpha red over blue or green.
    expected = ((50, 50, "00c800" if pattern_b else "0000c8"),
                (440, 1000, "640064" if not pattern_b else "646400"),
                (900, 1950, "00c800" if pattern_b else "0000c8"))
    return all(data[len(header) + 3 * (y * 916 + x):len(header) + 3 * (y * 916 + x) + 3].hex() == color
               for x, y, color in expected)


def exercise(proc, tx, rx, log, work, out, cpus):
    deadline = time.monotonic() + 90
    def wait(predicate):
        while proc.poll() is None and time.monotonic() < deadline:
            serial = log.read_text(errors="replace") if log.exists() else ""
            if "panic(" in serial or "compositor: rejected" in serial:
                raise RuntimeError("Guest compositor failed; inspect serial.log")
            if predicate(serial):
                return serial
            time.sleep(.1)
        raise RuntimeError("Guest compositor serial timeout")

    wait(lambda s: "\n# " in s)
    for num, suffix in enumerate(("a", "b"), 1):
        proc.stdin.write(f"draw compose-{suffix}\n".encode())
        proc.stdin.flush()
        wait(lambda s: f"compositor: pattern {suffix.upper()} ready" in s and
             s.count("draw: a picture of 1125 x 2436") >= num)
        filename = f"compose-{suffix}.ppm"
        while proc.poll() is None and time.monotonic() < deadline:
            send(tx, rx, "screendump", filename=filename)
            shot = work / filename
            shutil.copyfile(shot, out / filename)
            if validate_capture(shot.read_bytes(), suffix == "b"):
                break
            time.sleep(.25)
        else:
            raise RuntimeError(f"Pattern {suffix} not observed on virtual display")
    serial = wait(lambda s: "CYBERT SMP READY: %d/%d" % (cpus, cpus) in s)
    for marker in ("STAGE1 HANDOFF READY", "XNULOADER v3", "BSD root: md0", "user space: /sbin/launchd, pid 1"):
        if marker not in serial:
            raise RuntimeError(f"Missing {marker}")
    send(tx, rx, "quit")
    proc.wait(timeout=10)
    if proc.returncode:
        raise RuntimeError(f"QEMU status {proc.returncode}")
    print(f"OK guest CPU compositor: 2 IOSurface swaps, RGB pixel samples, {cpus} CPUs")
