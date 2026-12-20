"""Art Review 4: the glass still veiled space because every pane drew as a glint strip. Run INSIDE the open editor
(editor-operator):  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/fix_glass_glints.py"

Cause: the legacy FBX importer's VertexColorImportOption defaults to Ignore for static meshes (engine
BaseEditorPerProjectUserSettings.ini), so the glass meshes came in with no colour buffer; Unreal's VertexColor then reads
white, alpha 1, and M_Windshield_Glass drew every pane at the glint opacity 0.30. The FBX files were always right
(vertex alpha 0 on the panes, 1 on the glints).

This script:
1. rebuilds M_Windshield_Glass (build_glass_material.py): the glint mask is now min(vertex alpha, UV0 mask), so it can't
   veil again even if vertex colours go missing;
2. re-imports the 17 meshes with a glass slot (import_to_unreal.py --set GlassVC) from the new FBX (glint flag also in
   UV0) with VertexColorImportOption = Replace (set on each asset's import data, so later re-imports keep it);
3. checks each mesh: vertex colours present, the glass slot on M_Windshield_Glass. Logs 'GLASSFIX' lines.
Nothing is saved by the import script itself beyond what it always saves; save all afterwards (File > Save All).
"""
import os
import sys
import unreal

HERE = 'C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable'
out = []

# 1. the material
gp = HERE + '/build_glass_material.py'
gg = {'__name__': 'glass_lib', '__file__': gp}
exec(compile(open(gp, encoding='utf-8').read(), gp, 'exec'), gg)
gl = []
gg['build_windshield_glass'](gl)
out += gl

# 2. the meshes
ip = HERE + '/import_to_unreal.py'
argv_ = sys.argv
sys.argv = [ip, '--set', 'GlassVC']
ig = {'__name__': '__main__', '__file__': ip}
try:
    exec(compile(open(ip, encoding='utf-8').read(), ip, 'exec'), ig)
finally:
    sys.argv = argv_
names = ig['SETS']['GlassVC']

# 3. the check
sub = None
try:
    sub = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
except Exception:
    pass
glass = unreal.load_asset('/Game/Art/FirstPlayable/Materials/M_Windshield_Glass')
bad = 0
for n in names:
    sm = unreal.load_asset('/Game/Art/FirstPlayable/Meshes/' + n)
    if sm is None:
        out.append(f'GLASSFIX {n}: MISSING')
        bad += 1
        continue
    vc = None
    for fn in (getattr(sub, 'has_vertex_colors', None), getattr(unreal.EditorStaticMeshLibrary, 'has_vertex_colors', None)):
        if fn is not None:
            try:
                vc = fn(sm)
                break
            except Exception:
                pass
    aid = sm.get_editor_property('asset_import_data')
    opt = aid.get_editor_property('vertex_color_import_option') if isinstance(aid, unreal.FbxStaticMeshImportData) else '?'
    on_glass = any(s.material_interface == glass for s in sm.static_materials)
    ok = vc is not False and on_glass
    bad += 0 if ok else 1
    out.append(f'GLASSFIX {n}: vertex colours {vc}, import option {opt}, glass slot {on_glass}{"" if ok else "  CHECK"}')
out.append(f'GLASSFIX done: {len(names)} meshes, {bad} to check. Now File > Save All, then re-shoot Cruise space.')
for line in out:
    unreal.log_warning(line)
