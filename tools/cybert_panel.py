"""Build an isolated diagnostic root and exercise the in-guest Cybert panel."""
from pathlib import Path
import shutil
import subprocess
import time

from qemu_input import send


def build(work, boot, env, goodix=False):
    upstream = boot.parents[2]
    temp = work / "diagnostic"
    src = temp / "tools/qemu-init"
    shutil.copytree(upstream / "tools/qemu-init", src)
    for name in ("tools/qemu-root.sh", "kernel/host/llvm/place-kernel.py", "tools/apfs/mkapfs.py"):
        (temp / name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(upstream / name, temp / name)
    tools = Path(__file__).resolve().parent
    shutil.copyfile(tools / "panel/panel.h", src / "panel.h")
    renderer = tools.parent / "payload/fbdiag"
    shutil.copyfile(renderer / "fb_console.c", src / "fb_console.inc")
    shutil.copyfile(renderer / "fb_console.h", src / "fb_console.h")
    if goodix:
        drivers = tools.parent / "drivers"
        for name in ("cybert_goodix_events.c", "cybert_goodix_events.h",
                     "cybert_goodix_spi.h", "mt6897_spi_mmio.h"):
            shutil.copyfile(drivers / name, src / name)
        (src / "cybert_goodix_spi.c").write_text(
            "#define CYBERT_GOODIX_DECODE_ONLY 1\n" + (drivers / "cybert_goodix_spi.c").read_text())
        shutil.copyfile(tools / "panel/goodix_sim.h", src / "goodix_sim.h")
    path = src / "iokit.c"
    code = path.read_text()
    # Use the sibling loader's IOSurface and swap ABI, failing on incompatible revisions.
    signature = "void\ncommand_draw(int argc, char **argv)\n{"
    setup = code.split(signature)[1].split("paint((uint32_t *)base,")[0]
    swap = code[code.index("static uint8_t swap[SWAP_SIZE];", code.index(signature)):]
    swap = swap[:swap.index("char line[160];")].replace("return;", "break;")
    if "copy_bytes(&row_bytes" not in setup or "FB_SWAP_END" not in swap:
        raise ValueError("Unsupported diagnostic IOKit source")
    code = code.replace(signature, '''#include "panel.h"
static void command_panel(int argc, char **argv)
{''' + setup + '''
    struct panel p = {0};
#ifdef PANEL_GOODIX_SIM
    struct goodix_tracker tracker = {0};
    say("panel: synthetic Goodix ID 7\\n");
#endif
    if (width != 1125 || height != 2436 || row_bytes != width * 4 ||
        fb_console_init(&p.fb, (void *)base, width, height, row_bytes, 1) ||
        !sysctl_number("hw.activecpu", &p.cores) || !sysctl_number("hw.memsize", &p.memory)) {
        say("panel: unsupported display or missing sysctl\\n");
        return;
    }
    long fd = syscall6(SYS_open, (long)"/dev/hakios-touch", 0, 0, 0, 0, 0);
    if (fd < 0) {
        say("panel: input unavailable\\n");
        return;
    }
    do {
        panel_render(&p);
''' + swap + '''
        say(p.touch ? (p.pressed ? "panel: drag\\n" : "panel: grid\\n") :
            p.page == PANEL_GPU ? "panel: gpu\\n" :
            p.page == PANEL_SETTINGS ? "panel: settings\\n" : "panel: system\\n");
        struct panel_event e;
        do {
            if (syscall6(SYS_read, fd, (long)&e, sizeof(e), 0, 0, 0) != sizeof(e))
                goto finished;
#ifdef PANEL_GOODIX_SIM
        } while (!goodix_simulate(&tracker, &e) || !panel_handle(&p, e));
#else
        } while (!panel_handle(&p, e));
#endif
    } while (1);
finished:
    syscall6(SYS_close, fd, 0, 0, 0, 0, 0);
}

''' + signature + '''
    if (argc == 2 && same(argv[1], "panel")) {
        command_panel(argc, argv);
        return;
    }''')
    if goodix:
        code = code.replace('#include "panel.h"', '#include "panel.h"\n#define PANEL_GOODIX_SIM 1\n#include "goodix_sim.h"')
    path.write_text(code)
    root = work / "panel.apfs"
    subprocess.run(["bash", temp / "tools/qemu-root.sh", root], check=True,
                   env=dict(env, XNU_CLANG_DIR=str(Path(shutil.which("clang", path=env["PATH"])).parent)))
    return root


def exercise(proc, tx, rx, log, work, out, interactive, goodix=False):
    deadline = time.monotonic() + 90
    offset = 0

    def wait(marker):
        nonlocal offset
        while time.monotonic() < deadline and proc.poll() is None:
            serial = log.read_bytes() if log.exists() else b""
            pos = serial.find(marker, offset)
            if pos >= 0:
                offset = pos + len(marker)
                return
            if b"panic(" in serial or b"panel: unsupported" in serial or b"draw: no" in serial:
                break
            time.sleep(.1)
        raise RuntimeError(f"Missing {marker!r}, see {out / 'serial.log'}")

    def capture(state, name):
        wait(b"panel: " + state)
        time.sleep(.4)
        send(tx, rx, "screendump", filename=name)
        shutil.copyfile(work / name, out / name)
        data = (work / name).read_bytes()
        if not data.startswith(b"P6\n916 2034\n255\n") or len(set(data[16:])) < 5:
            raise RuntimeError(f"Invalid panel frame {name}")
        return data

    def pointer(x, y, down):
        events = [{"type": "abs", "data": {"axis": axis, "value": v}}
                  for axis, v in (("x", x), ("y", y))]
        if down is not None:
            events.append({"type": "btn", "data": {"button": "left", "down": down}})
        send(tx, rx, "input-send-event", events=events)

    wait(b"\n# ")
    proc.stdin.write(b"draw panel\n")
    proc.stdin.flush()
    if goodix:
        wait(b"panel: synthetic Goodix ID 7")
    initial = capture(b"system", "01-system.ppm")
    if interactive:
        print("Abra GRAFICOS, AJUSTES ou TESTAR. Use VOLTAR ou H. Feche a janela para sair.", flush=True)
        proc.wait()
        return
    pointer(16384, 30400, True)
    pointer(16384, 30400, False)
    grid = capture(b"grid", "02-grid.ppm")
    pointer(8192, 20480, True)
    start = capture(b"drag", "03-down.ppm")
    pointer(24576, 12288, None)
    end = capture(b"drag", "04-move.ppm")
    pointer(24576, 12288, False)
    released = capture(b"grid", "05-up.ppm")
    # A single jump must leave exactly the two sampled cells highlighted.
    for row in range(8):
        for col in range(8):
            x, y = 145+112*col, 710+132*row
            index = 16 + 3*((y*2034//2436)*916 + x*916//1125)
            expected = "16685e" if (col, row) in ((1, 6), (6, 1)) else "192638"
            if released[index:index+3].hex() != expected:
                raise RuntimeError(f"Wrong coverage at {col},{row}")
    pointer(26000, 7000, True)
    pointer(26000, 7000, False)
    if capture(b"grid", "05-reset.ppm") != grid:
        raise RuntimeError("Clear failed to restore the empty grid")
    # One event per cell. Wait for the guest to present each sample so
    # virtio cannot coalesce the drag into just the endpoints.
    for row in range(8):
        for step in range(8):
            col = 7-step if row % 2 else step
            x = (168+112*col)*32768//1125
            y = (741+132*row)*32768//2436
            pointer(x, y, True if row == step == 0 else None)
            wait(b"panel: drag")
    pointer(x, y, False)
    complete = capture(b"grid", "05-complete.ppm")
    for row in range(8):
        for col in range(8):
            x, y = 145+112*col, 710+132*row
            index = 16 + 3*((y*2034//2436)*916 + x*916//1125)
            if complete[index:index+3].hex() != "16685e":
                raise RuntimeError(f"Missed cell {col},{row}")
    for down in (True, False):
        send(tx, rx, "input-send-event", events=[{
            "type": "key", "data": {"key": {"type": "qcode", "data": "h"}, "down": down}}])
    home = capture(b"system", "06-home.ppm")
    for frame, x, y, color in ((start, 300, 1522, "56edc2"), (end, 862, 913, "56edc2"),
                               (released, 862, 913, "84b8ff")):
        index = 16 + 3*((y*2034//2436)*916 + x*916//1125)
        if frame[index:index+3].hex() != color:
            raise RuntimeError("Incorrect marker position or color")
    for name, state, reference in (("07-reopen.ppm", b"grid", grid), ("08-back.ppm", b"system", initial)):
        pointer(16384, 30400, True)
        pointer(16384, 30400, False)
        if capture(state, name) != reference:
            raise RuntimeError(f"Button navigation failed at {name}")
    if initial != home or len({initial, grid, start, end, released}) != 5:
        raise RuntimeError("Panel did not respond to all events or Home failed")
    def tap(x, y):
        pointer(x*32768//1125, y*32768//2436, True)
        pointer(x*32768//1125, y*32768//2436, False)

    tap(300, 1980)
    gpu_page = capture(b"gpu", "09-gpu.ppm")
    tap(560, 2250)
    if capture(b"system", "10-gpu-back.ppm") != initial:
        raise RuntimeError("GPU navigation failed")
    tap(800, 1980)
    settings = capture(b"settings", "11-settings.ppm")
    tap(300, 800)
    changed = capture(b"settings", "12-settings-white.ppm")
    tap(300, 1100)
    hidden = capture(b"settings", "13-settings-hidden.ppm")
    if len({initial, gpu_page, settings, changed, hidden}) != 5:
        raise RuntimeError("Settings did not respond")
    tap(300, 1100)
    if capture(b"settings", "14-coordinates-restored.ppm") != changed:
        raise RuntimeError("Coordinate setting reset failed")
    tap(300, 800)
    if capture(b"settings", "14-settings-restored.ppm") != settings:
        raise RuntimeError("Settings reset failed")
    tap(560, 2250)
    if capture(b"system", "15-settings-back.ppm") != initial:
        raise RuntimeError("Settings navigation failed")
    send(tx, rx, "quit")
    proc.wait(timeout=10)
    print("OK panel: system, grid, down, move, up, clear, 64 cells, Home, reopen, back, GPU, settings")
