# F6d: preview the crew look's suit and uniform parts on the mannequin in the open editor level (no PIE), to tune the
# EvaCrewLook bone offsets by eye. Spawns ZZ_LookPreview_* actors (a SKM_Manny_Simple in its ref pose plus each part on its
# bone with OFFS[name]); LOOKPREVIEW_CLEAN = True in the globals removes them instead. Never save the level with them.
#   Tools/Tests/bridge_runpy.sh C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6d_lookpreview.py 60
import unreal
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
for a in eas.get_all_level_actors():
    if a.get_actor_label().startswith('ZZ_LookPreview'):
        eas.destroy_actor(a)
if globals().get('LOOKPREVIEW_CLEAN'):
    out('look preview removed')
else:
    T = unreal.Transform
    def TF(loc=(0, 0, 0), rot=(0, 0, 0)):
        return T(unreal.Vector(*loc), unreal.Rotator(pitch=rot[0], yaw=rot[1], roll=rot[2]), unreal.Vector(1, 1, 1))
    # (pitch, yaw, roll) / (x, y, z) in the bone's frame
    OFFS = globals().get('LOOKPREVIEW_OFFS') or {
        'GloveL': TF(), 'GloveR': TF(rot=(0, 180, 0)),
        'BootL': TF(), 'BootR': TF(rot=(0, 180, 0)),
        'KneeL': TF((4, 0, 0)), 'KneeR': TF((-4, 0, 0), (0, 180, 0)),
        'Collar': TF(), 'CuffL': TF((20, 0, 0)), 'CuffR': TF((-20, 0, 0), (0, 180, 0))}
    PARTS = (('GloveL', 'SM_Suit_Glove_L', 'hand_l'), ('GloveR', 'SM_Suit_Glove_R', 'hand_r'),
             ('BootL', 'SM_Suit_Boot_L', 'foot_l'), ('BootR', 'SM_Suit_Boot_R', 'foot_r'),
             ('KneeL', 'SM_Suit_KneePad', 'calf_l'), ('KneeR', 'SM_Suit_KneePad', 'calf_r'),
             ('Collar', 'SM_Uniform_Collar', 'neck_01'), ('CuffL', 'SM_Uniform_Cuff', 'lowerarm_l'),
             ('CuffR', 'SM_Uniform_Cuff', 'lowerarm_r'))
    AT = globals().get('LOOKPREVIEW_AT', (600, 300, 35))
    sk = eas.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(*AT), unreal.Rotator(0, 0, 0))
    sk.set_actor_label('ZZ_LookPreview_Body')
    smc = sk.skeletal_mesh_component
    smc.set_skeletal_mesh_asset(unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple'))
    for name, mesh, bone in PARTS:
        a = eas.spawn_actor_from_object(unreal.load_asset('/Game/Art/FirstPlayable/Meshes/' + mesh), unreal.Vector(*AT), unreal.Rotator(0, 0, 0))
        a.set_actor_label('ZZ_LookPreview_' + name)
        b = smc.get_socket_transform(bone, unreal.RelativeTransformSpace.RTS_WORLD)
        b = unreal.Transform(b.translation, b.rotation.rotator(), unreal.Vector(1, 1, 1))
        a.set_actor_transform(unreal.MathLibrary.compose_transforms(OFFS[name], b), False, False)   # offset in the bone's frame
        out('%-7s %-10s bone at (%.1f,%.1f,%.1f) X->(%.2f,%.2f,%.2f) Z->(%.2f,%.2f,%.2f)' % (name, bone, b.translation.x, b.translation.y, b.translation.z,
            *[getattr(b.rotation.get_axis_x(), k) for k in 'xyz'], *[getattr(b.rotation.get_axis_z(), k) for k in 'xyz']))
