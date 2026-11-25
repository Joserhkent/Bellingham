# Pipeline de avatares: MPFB2 + fotos → GLB para el motor

Este pipeline reemplaza las cabezas y cuerpos modelados a mano por la malla base de MakeHuman (MPFB2).
Esa malla trae topología limpia en quads, loops de ojos y boca, UV ordenadas y un rig con pesos. Sobre ella
se ajustan el rostro y la textura a partir de las fotos de cada integrante. Todos los pasos crean archivos
**nuevos** en `data/avatares/<clave>/`, que git ignora. El GLB final se escribe como
`assets/avatars/<clave>_mpfb.glb`. No se modifica ningún `.blend`, `_real.glb` ni dato exportado.

> **Privacidad:** no ejecutar los pasos 2 a 4 con las fotos de un integrante sin su consentimiento firmado
> (`docs/avatares/GUIA_DIGITALIZACION_AVATARES.md` §1). El GLB final lleva incrustada la textura del rostro:
> decidir con el integrante si se versiona.

| Paso | Script | Entrada → salida | Rúbrica |
|---|---|---|---|
| 0 | (manual) | instalar MPFB2 + `makehuman_system_assets` (CC0); clonar 3DDFA_V2 (MIT) | — |
| 1 | `mpfb_crear_base.py` | `perfil.json` → `<clave>_01_base.blend` | malla, ropa/cabello modulares, rig con pesos |
| 2 | `landmarks_3ddfa.py` (fuera de Blender) | `<clave>_frente/izq/der.jpg` → `landmarks_<vista>.json` | captura |
| 2b | `marcar_landmarks.py` (una vez para todo el equipo) | 24 vértices clicados → `landmarks_mpfb.json` | — |
| 3 | `ajustar_rostro.py` | → `<clave>_02_rostro.blend` (forma del rostro, RBF) | malla desde fotos |
| 4 | `proyectar_fotos.py` | → `<clave>_piel.png`, `<clave>_03_textura.blend` | UV + texturas |
| 5 | `visemas.py` | → `<clave>_04_visemas.blend` (8 shape keys) | ≥ 6 visemas |
| 6 | `retarget_clips.py` | clips de `<clave>_real.glb` → `<clave>_05_clips.blend` | reposo, desplazamiento, giro, reacción |
| 7 | `exportar_glb.py` | → `assets/avatars/<clave>_mpfb.glb` + `_manifest.json` | GLB para Assimp |
| 8 | `validar_glb.py` | comprueba ≥ 20 huesos (≤ 100), clips, visemas, ≤ 4 influencias | evidencia |

## Comandos (ejemplo: joserh)

```bash
D=data/avatares/joserh; T=tools/avatares_mpfb
mkdir -p $D && cp $T/perfil_ejemplo.json $D/perfil.json   # editar macros, assets y ropa
blender -b -P $T/mpfb_crear_base.py -- $D/perfil.json
# 3DDFA_V2 en su venv (ver cabecera de landmarks_3ddfa.py), una vez por vista:
python $T/landmarks_3ddfa.py --repo ~/refs/3DDFA_V2 --foto $D/joserh_frente.jpg --vista frente --salida $D/landmarks_frente.json
blender -b $D/joserh_01_base.blend    -P $T/ajustar_rostro.py   -- $D/perfil.json
blender -b $D/joserh_02_rostro.blend  -P $T/proyectar_fotos.py  -- $D/perfil.json
blender -b $D/joserh_03_textura.blend -P $T/visemas.py          -- $D/perfil.json
blender -b $D/joserh_04_visemas.blend -P $T/retarget_clips.py   -- $D/perfil.json
blender -b $D/joserh_05_clips.blend   -P $T/exportar_glb.py     -- $D/perfil.json
python3 $T/validar_glb.py assets/avatars/joserh_mpfb.glb
```

Revisar cada `.blend` intermedio en Blender antes de seguir. Los que más conviene revisar son el
02 (rostro) y el 04 (visemas: mover cada shape key a 1.0).

## Por qué estas decisiones

- **Rig `game_engine` de MPFB y no `default`.** El `default` tiene 163 huesos y el shader solo admite
  `MAX_BONES = 100` (`shaders/model.vert`). El `game_engine` cumple el mínimo de 20 de la rúbrica y trae
  pesos de MakeHuman.
- **Visemas con campos geométricos (`visemas.py`) y no con face rig.** Son 5 deformaciones paramétricas
  (mandíbula, estirar, redondear, presionar y F/V) definidas a partir de los landmarks de la boca. Se aplican
  igual a la piel, los dientes y la lengua, y producen exactamente los nombres que usa el motor
  (`viseme_rest, A, E, I, O, U, MBP, FV`). En el formato de Oculus equivalen a aa, E, I, O, U, PP y FF. Las
  recetas están en `RECETAS` y se pueden afinar mirando cada shape key.
- **3DDFA_V2 y no DECA.** DECA necesita CUDA, PyTorch3D y el modelo FLAME, cuya licencia es no comercial y
  exige registro. Este equipo tiene una GPU AMD integrada y no tiene PyTorch. 3DDFA_V2 corre en CPU con
  ONNX y da los 68 landmarks 3D que se necesitan.
- **Clips reutilizados.** `retarget_clips.py` copia la orientación en mundo de cada hueso, corrigiendo la
  diferencia de pose de reposo (pose A o T). Se verificó con los 5 clips de `joserh_real.glb` sobre un rig
  con los brazos en pose T: el error angular máximo fue de 0,87°.

## Estado de verificación (23/11/2026)

- Verificado de punta a punta **con un personaje sustituto** (sin MPFB): pasos 5 a 8 y la carga en el motor.
  La clase `Model` encuentra 24 huesos, los 5 clips y 8 visemas, y reproduce `walk` + `viseme_A`.
- **Sin probar todavía:** los pasos 1 a 4. MPFB2 no está instalado y no hay fotos con consentimiento. La API de
  servicios de MPFB no es estable: si cambia una firma, el paso 1 se detiene indicando cuál.

## Estado (23/11/2026)

- Pipeline completo probado de punta a punta con `./tools/avatares_mpfb/generar_avatar.sh <clave>` (~45 s por integrante):
  1 base MPFB → 3 ajuste de rostro → 4 proyección/bake de piel → 4b vestuario → 5 visemas → 6 retarget de clips → 7 export + validación.
- `auto_landmarks_mpfb.py` generó `landmarks_mpfb.json` automáticamente (render ortográfico + 3DDFA_V2 + raycast); `marcar_landmarks.py` queda como alternativa manual.
- 3DDFA_V2 se usa por la ruta PyTorch en CPU (la conversión ONNX falla con torch ≥ 2.9).
- Orientación: el rig de origen (`<clave>_real.glb`) mira a +Y y MPFB a −Y; `retarget_clips.py` aplica un giro en Z y refleja muslos/canillas del clip `sit` (venían con las rodillas hacia atrás). `exportar_glb.py` gira el armature 180° para que el modelo mire a −Z glTF, como espera el motor (`yaw = atan2(-x, -z)`).
- Calibración de altura (macro `height` de MPFB, hombre adulto): 0.3 → 1.55 m, 0.5 → 1.69 m, 0.7 → 1.96 m.
- Integrantes SIN fotos aún (jean, joaquin, alex, arnold): `ajustar_rostro.py` conserva el rostro MPFB y `proyectar_fotos.py` usa `piel_color` del perfil. Al tener `<clave>_frente.jpg` basta con correr `landmarks_3ddfa.py` y volver a ejecutar `generar_avatar.sh`.

## Cambios en el motor
- `Model.cpp`: morph targets como deltas (Assimp entrega posiciones absolutas), lectura de `alphaMode/alphaCutoff/doubleSided` y normal maps solo para glTF, aviso si hay > 100 huesos.
- `Mesh`: `alphaMask`, `alphaCutoff`, `doubleSided`; normal map propio en la unidad 7.
- `model.frag` y `shadow_depth.*`: alpha test (`u_AlphaMask`, `u_AlphaCutoff`).
- `Avatar.cpp`: prioridad a `assets/avatars/<clave>_mpfb.glb` y tabla de alias de huesos (rig anterior ↔ `game_engine`).
