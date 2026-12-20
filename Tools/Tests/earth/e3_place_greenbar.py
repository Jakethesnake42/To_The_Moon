"""Earth launch E3: the cleared stop bar (SM_Field_StopBar_Clear, tag StopBarGreen) on E2_StopBar's transform, ground layer,
NoCollision. UGibbyGroundComponent shows it after the clearance (and the red one until then). Idempotent. Run in the editor
(bridge_runpy.sh), once per level. Prints E3 lines."""
import unreal
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
for a in eas.get_all_level_actors():
    if a.get_actor_label() == 'E2_StopBar_Clear':
        eas.destroy_actor(a)
red = [a for a in eas.get_all_level_actors() if a.get_actor_label() == 'E2_StopBar'][0]
a = eas.spawn_actor_from_class(unreal.StaticMeshActor, red.get_actor_location(), red.get_actor_rotation())
c = a.static_mesh_component
c.set_mobility(unreal.ComponentMobility.MOVABLE)
c.set_static_mesh(unreal.load_asset('/Game/Art/FirstPlayable/Meshes/SM_Field_StopBar_Clear'))
c.set_collision_profile_name('NoCollision')
a.set_actor_scale3d(red.get_actor_scale3d())
a.set_actor_label('E2_StopBar_Clear')
a.tags = [unreal.Name('ShipExterior_Ground'), unreal.Name('StopBarGreen')]
a.set_folder_path(red.get_folder_path())
out('E3 green bar at %s yaw %.1f (red at %s)' % (a.get_actor_location(), a.get_actor_rotation().yaw, red.get_actor_location()))
