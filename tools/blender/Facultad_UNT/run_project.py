"""Run with Blender's Scripting > Run Script in a fresh scene/file.
Rebuilds the project from the scripts and the three bundled PNG textures.
Preserves existing scenes; refuses to overwrite an existing UNT_FACULTAD scene.
"""
import importlib.util, sys
from pathlib import Path
root=Path(__file__).resolve().parent
def load(name,file):
    spec=importlib.util.spec_from_file_location(name,root/file)
    mod=importlib.util.module_from_spec(spec);sys.modules[name]=mod;spec.loader.exec_module(mod);return mod
u=load('unt_builder','build_unt.py')
for phase in (u.phase1,u.phase2,u.phase3,u.phase4,u.phase5,u.phase6):phase()
u.setup_presentation()
fix=load('unt_refine','refine.py');fix.run(u);fix.clear_portals(u);fix.interior_finishes(u)
nav=load('unt_navigation','navigation.py');u.NAV_REPORT=nav.bake(u)
finish=load('unt_finalize','finalize.py');finish.export(u)
