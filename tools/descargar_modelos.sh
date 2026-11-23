#!/usr/bin/env bash
# Descarga los modelos de Whisper usados por la consola de voz (no se versionan: ~240 MB).
# Fuente oficial: https://huggingface.co/ggerganov/whisper.cpp
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p models/whisper
base="https://huggingface.co/ggerganov/whisper.cpp/resolve/main"
for m in ggml-small-q5_1.bin ggml-base-q5_1.bin; do
    if [ -s "models/whisper/$m" ]; then echo "ya existe: $m"; continue; fi
    echo "descargando $m ..."
    curl -L --fail -o "models/whisper/$m.part" "$base/$m"
    mv "models/whisper/$m.part" "models/whisper/$m"
done
echo "listo: $(ls models/whisper)"
