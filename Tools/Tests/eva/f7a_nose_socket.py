# F7a (Docs/ShipFlightDamage_Plan.md F7a.5, Art/FirstPlayable/README.md "F7a"): adds the HullCam_Nose socket to the
# loaded SM_ShipExt_NoseCone in place, so AHullCamMount (channel 5 NOSE) can snap SM_ShipExt_NoseCam under the nose.
# Geometry, collision and the other sockets are left alone (no re-import). Idempotent: an existing HullCam_Nose is moved.
# Run in the editor (editor-operator):  py "C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f7a_nose_socket.py"
# The numbers are build_f7a.py's (NC_X, the belly under it): mesh space cm = HF cm (the cone's pivot is the HF origin).
import unreal

MESH = '/Game/Art/FirstPlayable/Meshes/SM_ShipExt_NoseCone'
NAME = 'HullCam_Nose'
LOC = unreal.Vector(2490.0, 0.0, 9.0)        # +X straight ahead (level), +Z up; the pod hangs below
ROT = unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0)

sm = unreal.load_asset(MESH)
if sm is None:
    raise RuntimeError('missing ' + MESH)
so = sm.find_socket(NAME)
if so is None:
    so = unreal.StaticMeshSocket(sm)
    so.set_editor_property('socket_name', NAME)
    sm.add_socket(so)
    what = 'added'
else:
    what = 'moved'
so.set_editor_property('relative_location', LOC)
so.set_editor_property('relative_rotation', ROT)
so.set_editor_property('relative_scale', unreal.Vector(1.0, 1.0, 1.0))
sm.modify()
saved = unreal.EditorAssetLibrary.save_loaded_asset(sm, only_if_is_dirty=False)
unreal.log_warning('[f7a_nose_socket] %s %s at %s, saved %s' % (what, NAME, LOC, saved))
