#!/usr/bin/env bash
# Convierte las grabaciones de un integrante (cualquier formato: m4a, ogg, mp3, wav...) al formato que usa
# voice_eval: WAV PCM 16 kHz mono 16 bits en data/voz/<hablante>/.
# Los archivos de origen se llaman con el número de la frase: 5.m4a (bloque A o C) o L5.m4a (bloque B, formulación
# libre). Un info.txt en la carpeta de origen se copia tal cual. Ver docs/GUIONES_VOZ.md.
#
# Uso: tools/voz/convertir.sh <carpeta_origen> <hablante>
#      tools/voz/convertir.sh ~/Descargas/audios_jean jean            # bloques A y B
#      tools/voz/convertir.sh ~/Descargas/jean_cafeteria jean_ruido   # bloque C (ruido real)
set -euo pipefail
src="${1:?carpeta de origen}"
who="${2:?hablante: joserh|jean|joaquin|alex|arnold, con _ruido para el bloque C}"
if ! [[ "$who" =~ ^[a-z][a-z0-9_]*$ ]]; then echo "Nombre de hablante no válido (minúsculas, sin tildes ni espacios): $who" >&2; exit 1; fi
# ffmpeg o, si no está, GStreamer (viene con GNOME)
if command -v ffmpeg >/dev/null; then
  conv() { ffmpeg -nostdin -loglevel error -y -i "$1" -ar 16000 -ac 1 -sample_fmt s16 "$2"; }
elif command -v gst-launch-1.0 >/dev/null; then
  conv() { gst-launch-1.0 -q filesrc location="$1" ! decodebin ! audioconvert ! audioresample ! audio/x-raw,format=S16LE,rate=16000,channels=1 ! wavenc ! filesink location="$2"; }
else
  echo "Falta ffmpeg (sudo apt install ffmpeg)" >&2; exit 1
fi
root="$(cd "$(dirname "$0")/../.." && pwd)"
dst="$root/data/voz/$who"
mkdir -p "$dst"
n=0
for f in "$src"/*; do
  [ -f "$f" ] || continue
  base="$(basename "$f")"; num="${base%.*}"
  if [ "$base" = "info.txt" ]; then cp "$f" "$dst/info.txt"; echo "Ficha del hablante copiada"; continue; fi
  if ! [[ "$num" =~ ^[Ll]?[0-9]+$ ]]; then echo "Omitido (el nombre no es N ni LN): $base"; continue; fi
  pre=""; if [[ "$num" =~ ^[Ll] ]]; then pre="L"; num="${num:1}"; fi
  out="$dst/$pre$((10#$num)).wav"
  if ! conv "$f" "$out"; then echo "No se pudo convertir: $base" >&2; rm -f "$out"; continue; fi
  n=$((n + 1))
done
echo "$n archivos convertidos en $dst"
