from pathlib import Path
import subprocess
import sys

lines = []
def probe(*args):
    try:
        p = subprocess.run(['wsl.exe', *args], stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT, timeout=25)
    except (OSError, subprocess.TimeoutExpired) as exc:
        lines.append(str(exc))
        return False
    data = p.stdout
    lines.append(data.decode('utf-16-le' if b'\0' in data else 'utf8',
                             errors='replace').strip())
    return p.returncode == 0

lines.append('Distribuicoes WSL:')
ok = probe('--list', '--verbose')
if ok:
    lines.append('Ambiente selecionado: Ubuntu-24.04')
    ok = probe('-d', 'Ubuntu-24.04', '--exec', '/bin/bash', '-lc', """
    echo "Distribuicao: $WSL_DISTRO_NAME"
    echo "Usuario: $(id -un)"
    pwd
    for t in qemu-system-aarch64 clang clang-20 ld.lld ld.lld-20 ld64.lld-20 python3; do
        command -v "$t" || echo "Fora do PATH: $t"
    done
    ls -d /usr/lib/llvm-*/bin/ld64.lld /home/felli/xnu-build/xnu-* 2>/dev/null || true
    for d in "$HOME/xnu-build" /home/felli/xnu-build ./hakios-cybert ./upstream/hakios-xnu-kernel; do
        if test -d "$d"; then echo "OK: $d"; else echo "Nao localizado: $d"; fi
    done
    """)
report = Path(__file__).resolve().parents[1] / 'logs' / 'diagnostico-wsl.log'
report.parent.mkdir(exist_ok=True)
report.write_text('\n'.join(lines), encoding='utf8')
print(report.read_text(encoding='utf8'))
print('Registro:', report)
sys.exit(0 if ok else 1)
