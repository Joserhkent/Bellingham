#!/usr/bin/env bash
# Ejecuta el pipeline completo de un integrante: ./tools/avatares_mpfb/generar_avatar.sh joserh
# Requiere data/avatares/<clave>/perfil.json, las fotos y landmarks_<vista>.json (paso 2) y
# tools/avatares_mpfb/landmarks_mpfb.json (auto_landmarks_mpfb.py, una vez para todo el equipo).
set -euo pipefail
cd "$(dirname "$0")/../.."
C=$1; D=data/avatares/$C; T=tools/avatares_mpfb
paso() { echo "== $1"; shift; blender -b "$@" 2>&1 | grep -E "^\[|^  |Error|Traceback|SystemExit" || true; }
paso "1 base MPFB"      -P $T/mpfb_crear_base.py -- $D/perfil.json
paso "3 rostro"         $D/${C}_01_base.blend      -P $T/ajustar_rostro.py  -- $D/perfil.json
paso "4 textura fotos"  $D/${C}_02_rostro.blend    -P $T/proyectar_fotos.py -- $D/perfil.json
paso "4b vestuario"     $D/${C}_03_textura.blend   -P $T/vestuario.py       -- $D/perfil.json
paso "5 visemas"        $D/${C}_03b_vestuario.blend -P $T/visemas.py        -- $D/perfil.json
paso "6 clips"          $D/${C}_04_visemas.blend   -P $T/retarget_clips.py  -- $D/perfil.json
paso "7 exportar"       $D/${C}_05_clips.blend     -P $T/exportar_glb.py    -- $D/perfil.json
python3 $T/validar_glb.py assets/avatars/${C}_mpfb.glb
