# F6d: write the crew look's bone offsets onto BP_FirstPersonCharacter's EvaCrewLook component (the BP's override of the
# native component), compile and save the BP. Tuned by eye on SKM_Manny_Simple with f6d_lookpreview.py (18 Dec), from the
# bone frames: the left arm's X runs down the arm (hand_l X toward the fingers, +Y the back of the hand), the right arm's
# X runs back up it; the legs are the other way round (foot_l / calf_l X up, +Y forward; foot_r / calf_r X down, +Y back);
# neck_01 X up, +Y forward. Parts: glove +X fingers / +Z back of hand; boot +X toe / +Z up; knee pad +X out of the knee /
# +Z up; collar +X forward / +Z up (scaled 1.3: the mannequin's neck is thicker than the brief's); cuff +X toward the hand.
# Editor only, no PIE.  Tools/Tests/bridge_runpy.sh C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6d_crewlook_set.py 120
import unreal
V = unreal.Vector


def XZ(x, z, loc=(0, 0, 0), sc=1.0):
    return unreal.Transform(V(*loc), unreal.MathLibrary.make_rot_from_xz(V(*x), V(*z)), V(sc, sc, sc))


OFFS = {
    'glove_offset_l': XZ((1, 0, 0), (0, 1, 0)),
    'glove_offset_r': XZ((-1, 0, 0), (0, -1, 0)),
    'first_person_glove_offset_l': XZ((1, 0, 0), (0, 1, 0)),
    'first_person_glove_offset_r': XZ((-1, 0, 0), (0, -1, 0)),
    'boot_offset_l': XZ((0, 1, 0), (1, 0, 0)),
    'boot_offset_r': XZ((0, -1, 0), (-1, 0, 0)),
    'knee_offset_l': XZ((0, 1, 0), (1, 0, 0), (0, 7, 0)),
    'knee_offset_r': XZ((0, -1, 0), (-1, 0, 0), (0, -7, 0)),
    'collar_offset': XZ((0, 1, 0), (1, 0, 0), (1, 1, 0), 1.3),
    'cuff_offset_l': XZ((1, 0, 0), (0, 0, 1), (20, 0, 0)),
    'cuff_offset_r': XZ((-1, 0, 0), (0, 0, 1), (-20, 0, 0)),
}
OFFS.update(globals().get('CREWLOOK_OVERRIDE', {}))
bp = unreal.load_asset('/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter')
cdo = unreal.get_default_object(bp.generated_class())
look = cdo.get_components_by_class(unreal.EvaCrewLookComponent)[0]
look.modify()
for k, t in OFFS.items():
    look.set_editor_property(k, t)
    r = t.rotation.rotator()
    out('%-28s loc (%.0f,%.0f,%.0f) rot P %.0f Y %.0f R %.0f scale %.2f' % (k, t.translation.x, t.translation.y, t.translation.z,
        r.pitch, r.yaw, r.roll, t.scale3d.x))
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
ok = unreal.EditorAssetLibrary.save_loaded_asset(bp, False)
cdo = unreal.get_default_object(bp.generated_class())
look = cdo.get_components_by_class(unreal.EvaCrewLookComponent)[0]
t = look.get_editor_property('boot_offset_r')
out('saved %s; after compile boot_offset_r rot %s' % (ok, t.rotation.rotator()))
