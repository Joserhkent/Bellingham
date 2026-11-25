#!/usr/bin/env bash
# Genera dist/grafiK-windows.zip (grafiK.exe + recursos, listo para descomprimir y abrir) desde Linux con Docker.
# No incluye data/ (fotos y material privado del equipo), .git ni fuentes de Blender.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build-mingw dist
docker build -q -t grafik-mingw - >/dev/null <<'D'
FROM debian:trixie
RUN apt-get update && apt-get install -y --no-install-recommends g++-mingw-w64-x86-64-posix cmake ninja-build ca-certificates git
D
docker run --rm -u "$(id -u):$(id -g)" -e HOME=/tmp -v "$PWD":/src:ro -v "$PWD/build-mingw":/b grafik-mingw bash -c \
  'cmake -S /src -B /b -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_TOOLCHAIN_FILE=/src/cmake/mingw-w64.cmake && ninja -C /b grafiK && x86_64-w64-mingw32-strip /b/grafiK.exe'
python3 - <<'P'
import zipfile, pathlib
root = pathlib.Path('.')
files = [p for d in ('assets', 'shaders', 'external/espeak-ng-data', 'models/whisper') for p in (root / d).rglob('*') if p.is_file()]
skip = lambda p: p.suffix in ('.blend', '.blend1') or 'provisional_backup' in p.parts or p.suffix == '.part' or 'faces' in p.parts or 'photos' in p.parts or 'recordings' in p.parts
with zipfile.ZipFile('dist/grafiK-windows.zip', 'w', zipfile.ZIP_DEFLATED) as z:
    z.write('build-mingw/grafiK.exe', 'grafiK/grafiK.exe')
    z.write('docs/EJECUTAR.md', 'grafiK/LEEME.md')
    for p in files:
        if not skip(p): z.write(p, 'grafiK/' + p.as_posix())
P
ls -lh dist/grafiK-windows.zip
