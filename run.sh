#!/usr/bin/env bash
set -e

# Directorio base del proyecto
PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$PROJECT_DIR"

# 1. Configurar build si no existe
if [ ! -d "build" ] || [ ! -f "build/Makefile" ]; then
    echo "[run.sh] Configurando entorno CMake por primera vez..."
    cmake -B build -S . -DCMAKE_BUILD_TYPE=Release
fi

# 2. Compilar rápidamente aprovechando todos los núcleos de CPU
echo "[run.sh] Compilando..."
cmake --build build -j"$(nproc)"

# 3. Ejecutar inmediatamente
echo "[run.sh] Ejecutando el motor gráfico..."
./build/grafiK "$@"
