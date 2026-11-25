"""Paso 2b — Marcar UNA VEZ qué vértice de la malla base de MPFB corresponde a cada landmark iBUG-68.

Uso (Blender con interfaz, sobre cualquier <clave>_01_base.blend):
  1. Seleccionar la malla base, entrar en Edit Mode, modo vértice, deseleccionar todo.
  2. Hacer clic (Shift+clic) en los vértices EN EL ORDEN de comun.LANDMARKS_CLAVE:
       0 sien izq. del personaje · 4 ángulo mandíbula izq. · 8 mentón · 12 ángulo mandíbula der. · 16 sien der.
       17/21 ceja izq. ext./int. · 22/26 ceja der. int./ext. · 27 puente nasal · 30 punta de la nariz
       31/35 aletas nasales izq./der. · 33 base de la nariz · 36/39 ojo izq. ext./int. · 42/45 ojo der. int./ext.
       48 comisura izq. · 51 labio sup. centro externo · 54 comisura der. · 57 labio inf. centro externo
       62 labio sup. centro interno · 66 labio inf. centro interno
     ("izq." = izquierda de la PANTALLA en la vista frontal de Blender (Numpad 1), igual que en la foto:
      iBUG numera desde el lado izquierdo de la imagen, que es el lado derecho del sujeto.
      ajustar_rostro.py avisa si el residuo de alineación es alto, síntoma de pares izq./der. cruzados.)
  3. Ejecutar este script desde el Text Editor (Alt+P). Escribe tools/avatares_mpfb/landmarks_mpfb.json.

Como la topología de MPFB es idéntica para todos los humanos, el archivo sirve para los 5 integrantes.
"""
import json
import os
import sys

import bmesh
import bpy

sys.path.insert(0, os.path.dirname(os.path.abspath(bpy.context.space_data.text.filepath))
                if getattr(bpy.context, "space_data", None) and getattr(bpy.context.space_data, "text", None)
                else os.path.dirname(os.path.abspath(__file__)))
import comun  # noqa: E402

obj = bpy.context.edit_object
if obj is None:
    raise SystemExit("Entrar en Edit Mode sobre la malla base")
bm = bmesh.from_edit_mesh(obj.data)
orden = [e.index for e in bm.select_history if isinstance(e, bmesh.types.BMVert)]
if len(orden) != len(comun.LANDMARKS_CLAVE):
    raise SystemExit(f"Se seleccionaron {len(orden)} vértices en orden; se esperaban {len(comun.LANDMARKS_CLAVE)}")
data = {"malla": "MPFB2 basemesh (hm08)", "convencion": "ibug68",
        "vertices": {str(k): v for k, v in zip(comun.LANDMARKS_CLAVE, orden)}}
with open(comun.MAPA_LANDMARKS, "w") as f:
    json.dump(data, f, indent=1)
print(f"[OK] {len(orden)} landmarks -> {comun.MAPA_LANDMARKS}")
