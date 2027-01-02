@echo off
setlocal
cd /d "%~dp0"
if /i "%~1"=="previa" goto preview
echo Abrindo o painel no QEMU via WSL. Use H para voltar ao inicio.
wsl.exe --exec python3 -B tools/test_stage1_xnu.py --window --cpus 4
if not errorlevel 1 exit /b 0
echo Nao foi possivel iniciar a janela. Abrindo a previa offline.
:preview
if not exist "out\Cybert.html" wsl.exe --exec make panel-preview
if not exist "out\Cybert.html" (
  echo Falha ao gerar a previa. Verifique LLVM 20 e o WSL.
  pause
  exit /b 1
)
start "" "%~dp0out\Cybert.html"
