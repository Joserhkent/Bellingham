"""Paso 1 — Humano base con MPFB2: proporciones del integrante, piel, ojos, cejas, pestañas, dientes,
lengua, cabello, ropa y rig 'game_engine' (53 huesos con pesos de MakeHuman, nombres estilo UE).

    blender -b --factory-startup -P tools/avatares_mpfb/mpfb_crear_base.py -- data/avatares/joserh/perfil.json
    # (sin --factory-startup si MPFB está instalado como extensión del usuario)

Lee el perfil (ver perfil_ejemplo.json) y guarda data/avatares/<clave>/<clave>_01_base.blend.
Todo lo que se cree aquí es NUEVO: no se toca ningún .blend ni .glb existente del proyecto.

La API de servicios de MPFB2 (HumanService, TargetService, AssetService) no es pública/estable: si una
llamada cambia de firma entre versiones, el script se detiene con un mensaje que indica cuál revisar.
Probado contra la estructura de MPFB 2.0.x; verificar al instalar.
"""
import json
import os
import sys

import bpy

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import comun  # noqa: E402


def servicio(paquete, modulo, clase):
    import importlib
    return getattr(importlib.import_module(f"{paquete}.services.{modulo}"), clase)


def main():
    args = comun.args_script()
    if not args:
        raise SystemExit("uso: ... -- <perfil.json>")
    perfil_path = os.path.abspath(args[0])
    perfil = json.load(open(perfil_path))
    clave = perfil["clave"]
    carpeta = os.path.dirname(perfil_path)

    _, pkg = comun.importar_mpfb()
    HumanService = servicio(pkg, "humanservice", "HumanService")
    TargetService = servicio(pkg, "targetservice", "TargetService")
    AssetService = servicio(pkg, "assetservice", "AssetService")

    # Escena limpia (sin cubo/cámara/luz de la plantilla)
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)

    # 1. Macros de MakeHuman: género, edad, masa muscular, peso, proporciones, altura, etnia (0..1)
    macros = TargetService.get_default_macro_info_dict()
    for k, v in perfil.get("macros", {}).items():
        if k == "race":
            macros["race"].update(v)
        else:
            macros[k] = v
    try:
        base = HumanService.create_human(mask_helpers=True, detailed_helpers=True, extra_vertex_groups=True,
                                         feet_on_ground=True, scale=0.1, macro_detail_dict=macros)
    except TypeError as e:
        raise SystemExit(f"HumanService.create_human cambió de firma en esta versión de MPFB: {e}")
    base.name = f"{clave}_cuerpo"

    # 2. Ajustes finos opcionales (targets de rostro/cuerpo, p. ej. "nose/nose-scale-horiz-incr": 0.3).
    #    El ajuste fuerte del rostro lo hace ajustar_rostro.py con los landmarks de las fotos.
    for target, valor in perfil.get("targets", {}).items():
        if not hasattr(TargetService, "set_target_value"):
            raise SystemExit("TargetService.set_target_value no existe en esta versión de MPFB: quitar 'targets' del perfil")
        TargetService.set_target_value(base, target, valor)

    # 3. Rig con pesos de MakeHuman. 'game_engine' cabe en MAX_BONES=100 del shader (el 'default' tiene 163).
    HumanService.add_builtin_rig(base, perfil.get("rig", "game_engine"), import_weights=True)

    # 4. Piel y proxies (rutas relativas a la librería de assets de MPFB: makehuman_system_assets, CC0)
    def ruta(rel, sub):
        p = AssetService.find_asset_absolute_path(rel, sub)
        if not p:
            raise SystemExit(f"No se encontró el asset '{rel}' en '{sub}': instalar makehuman_system_assets")
        return p

    if perfil.get("piel"):
        HumanService.set_character_skin(ruta(perfil["piel"], "skins"), base, skin_type="MAKESKIN")
    for tipo, sub in (("ojos", "eyes"), ("cejas", "eyebrows"), ("pestanas", "eyelashes"),
                      ("dientes", "teeth"), ("lengua", "tongue"), ("cabello", "hair")):
        if perfil.get(tipo):
            HumanService.add_mhclo_asset(ruta(perfil[tipo], sub), base, asset_type=sub.capitalize(),
                                         subdiv_levels=0, material_type="MAKESKIN")
    for prenda in perfil.get("ropa", []):
        HumanService.add_mhclo_asset(ruta(prenda, "clothes"), base, asset_type="Clothes",
                                     subdiv_levels=0, material_type="MAKESKIN")

    # MPFB guarda las macros (altura, peso, etnia...) como shape keys. Se hornea la mezcla en la malla:
    # si no, el exportador glTF las sacaría como morph targets y la malla base sería el humano genérico.
    if base.data.shape_keys:
        for o in bpy.context.view_layer.objects:
            o.select_set(False)
        bpy.context.view_layer.objects.active = base
        base.select_set(True)
        bpy.ops.object.shape_key_remove(all=True, apply_mix=True)

    salida = os.path.join(carpeta, f"{clave}_01_base.blend")
    bpy.ops.wm.save_as_mainfile(filepath=salida)
    arm = comun.armature_de(base)
    print(f"[OK] {salida}: {len(base.data.vertices)} vértices, "
          f"{len(arm.data.bones) if arm else 0} huesos, {len(comun.mallas_del_personaje(base))} mallas")


if __name__ == "__main__":
    main()
