#!/usr/bin/env bash
set -e

# Directorio base del proyecto
PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$PROJECT_DIR"

# Si la carpeta se copió o movió desde otro equipo, el caché de CMake ya no sirve
if [ -f build/CMakeCache.txt ] && ! grep -qxF "CMAKE_HOME_DIRECTORY:INTERNAL=$PROJECT_DIR" build/CMakeCache.txt; then
    echo "[run.sh] build/ viene de otra ubicación: se configura de nuevo en build-local/"
    BUILD=build-local
fi
BUILD="${BUILD:-build}"

# 1. Configurar build si no existe
if [ ! -d "$BUILD" ] || [ ! -f "$BUILD/CMakeCache.txt" ]; then
    echo "[run.sh] Configurando entorno CMake por primera vez..."
    cmake -B "$BUILD" -S . -DCMAKE_BUILD_TYPE=Release
fi

# 2. Compilar rápidamente aprovechando todos los núcleos de CPU
echo "[run.sh] Compilando..."
cmake --build "$BUILD" -j"$(nproc 2>/dev/null || sysctl -n hw.ncpu)"

# 3. Ejecutar inmediatamente
echo "[run.sh] Ejecutando el motor gráfico..."
"./$BUILD/grafiK" "$@"
