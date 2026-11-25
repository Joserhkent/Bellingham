#!/usr/bin/env bash
# Convierte las grabaciones de un integrante (cualquier formato: m4a, ogg, mp3, wav...) al formato que usa
# voice_eval: WAV PCM 16 kHz mono 16 bits en data/voz/<integrante>/<n>.wav.
# Los archivos de origen deben llamarse con el número de la frase (p. ej. 5.m4a); ver docs/GUIONES_VOZ.md.
#
# Uso: tools/voz/convertir.sh <carpeta_origen> <integrante>
#      tools/voz/convertir.sh ~/Descargas/audios_jean jean
set -euo pipefail
src="${1:?carpeta de origen}"
who="${2:?integrante: joserh|jean|joaquin|alex|arnold}"
case "$who" in joserh|jean|joaquin|alex|arnold) ;; *) echo "Integrante desconocido: $who" >&2; exit 1 ;; esac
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
  if ! [[ "$num" =~ ^[0-9]+$ ]]; then echo "Omitido (el nombre no es un número): $base"; continue; fi
  if ! conv "$f" "$dst/$((10#$num)).wav"; then echo "No se pudo convertir: $base" >&2; rm -f "$dst/$((10#$num)).wav"; continue; fi
  n=$((n + 1))
done
echo "$n archivos convertidos en $dst"
