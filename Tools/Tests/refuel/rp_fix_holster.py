# Holster pose a held nozzle can reach: spout 45 deg down, into the pump front (local -Y), tip in the holster shelf.
# (A held nozzle's aim is clamped to pitch >= -60 and sits 120 cm along the view, so a spout-straight-down holster
#  could never be hung back by hand.) Also: hose segments need bUsedWithInstancedStaticMeshes on the palette material.
eal = unreal.EditorAssetLibrary
L = []
def V(x, y, z): return unreal.Vector(x, y, z)
rot = unreal.Rotator(roll=0, pitch=-45, yaw=-90)
tip = V(-30, 40, 66)
pivot = tip - unreal.MathLibrary.greater_greater_vector_rotator(V(55, 0, 8), rot)
bp = unreal.load_asset('/Game/Refuel/BP_FuelPumpStation'); c = unreal.get_default_object(bp.generated_class())
hs = c.get_editor_property('HolsterSocket'); hs.set_editor_property('relative_location', pivot); hs.set_editor_property('relative_rotation', rot)
unreal.BlueprintEditorLibrary.compile_blueprint(bp); eal.save_loaded_asset(bp, False)
L.append('holster pivot %s rot %s' % (pivot, rot))
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
acts = {a.get_actor_label(): a for a in eas.get_all_level_actors()}
st, noz = acts['RP_PumpStation'], acts['RP_DepotNozzle']
t = st.get_editor_property('HolsterSocket').get_world_transform()
noz.set_actor_location_and_rotation(t.translation, t.rotation.rotator(), False, False)
L.append('nozzle placed at %s %s' % (noz.get_actor_location(), noz.get_actor_rotation()))
unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()
mi = unreal.load_asset('/Game/Art/FirstPlayable/Materials/MI_Palette')
parent = mi.get_editor_property('parent')
while isinstance(parent, unreal.MaterialInstance):
    parent = parent.get_editor_property('parent')
L.append('MI_Palette base material %s ism %s' % (parent.get_path_name(), parent.get_editor_property('used_with_instanced_static_meshes')))
if not parent.get_editor_property('used_with_instanced_static_meshes'):
    parent.set_editor_property('used_with_instanced_static_meshes', True)
    unreal.MaterialEditingLibrary.recompile_material(parent)
    eal.save_loaded_asset(parent, False)
    L.append('set bUsedWithInstancedStaticMeshes and saved %s' % parent.get_path_name())
out('HOLSTER\n' + '\n'.join(L))
