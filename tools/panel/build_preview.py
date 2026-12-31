"""Compile the same panel for an offline browser preview."""
import base64
from pathlib import Path
import shutil
import subprocess
import tempfile

src = Path(__file__).resolve().parent
root = src.parents[1]
with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    shutil.copyfile(root / "payload/fbdiag/fb_console.c", work / "fb_console.inc")
    subprocess.run(["clang-20", "--target=wasm32", "-Oz", "-nostdlib", "-ffreestanding",
                    "-fno-builtin", "-I", work, "-I", root / "payload/fbdiag",
                    "-Wl,--no-entry,--export=frame,--export-memory,--strip-all",
                    src / "preview.c", "-o", work / "panel.wasm"], check=True)
    wasm = base64.b64encode((work / "panel.wasm").read_bytes()).decode()
    dest = root / "out/Cybert.html"
    dest.parent.mkdir(exist_ok=True)
    dest.write_text((src / "preview.html").read_text().replace("WASM_BASE64", wasm))
    print(dest)
