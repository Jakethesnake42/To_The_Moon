# Stage 9 (Docs/Art/Brief_Stage9_Lever.md sections 2 and 6): adds two static-mesh sockets in place, no re-import, to
# meshes the open editor has loaded:
#   SM_Ship_BulkheadA  ExpressLever  the Express Disembarkation lever panel's pivot (its back plate centre on the cabin
#                                    face): HF (1225, +110, 238) = mesh (25, 110, 238), +X out of the cabin face, +Z up.
#                                    World (110, -1625, 273) yaw -90 with the bulkhead at its usual place.
#   SM_Float_Bubble    HatTop        the bubble's top centre (Z +20), +X forward, level: a hat rides there while the
#                                    bubble is on (the snap-brim adds its own 8 deg roll in code).
# Geometry, collision and the other sockets are left alone. Idempotent: an existing socket is moved. Saves both meshes.
# The same sockets are in build_ship.py / build_blowout.py and in the re-exported FBX, so a later re-import keeps them.
# Run in the editor (editor-operator):  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/add_stage9_sockets.py"
import unreal

ROOT = '/Game/Art/FirstPlayable/Meshes/'
SOCKETS = [
    ('SM_Ship_BulkheadA', 'ExpressLever', unreal.Vector(25.0, 110.0, 238.0)),
    ('SM_Float_Bubble', 'HatTop', unreal.Vector(0.0, 0.0, 20.0)),
]

lines = []
for mesh, name, loc in SOCKETS:
    sm = unreal.load_asset(ROOT + mesh)
    if sm is None:
        lines.append('MISSING ' + ROOT + mesh)
        continue
    so = sm.find_socket(name)
    if so is None:
        so = unreal.StaticMeshSocket(sm)
        so.set_editor_property('socket_name', name)
        sm.add_socket(so)
        what = 'added'
    else:
        what = 'moved'
    so.set_editor_property('relative_location', loc)
    so.set_editor_property('relative_rotation', unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0))
    so.set_editor_property('relative_scale', unreal.Vector(1.0, 1.0, 1.0))
    sm.modify()
    saved = unreal.EditorAssetLibrary.save_loaded_asset(sm, only_if_is_dirty=False)
    lines.append('%s %s.%s at %s, saved %s' % (what, mesh, name, loc, saved))
for ln in lines:
    unreal.log_warning('[add_stage9_sockets] ' + ln)
