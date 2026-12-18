# Stage 11 (Docs/Art/Brief_Stage11_Blowout.md 5b): works out FloatRingSocket on SKM_Manny_Simple's pelvis (the passenger
# and the crew share this mesh; HelmetSocket is already on it). Ring centre 95 cm above the feet, ring +Z = the wearer's
# up, ring +X = the wearer's forward (Manny faces mesh +Y). Python can't create skeletal sockets (Gotchas), so this only
# prints the bone-relative transform; the socket is added with the MCP SkeletalMeshTools add_socket + set_socket_transform.
#   Tools/Tests/bridge_runpy.sh C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_float_socket.py 60
import unreal
P = '/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple'
RING_Z = 95.0
sk = unreal.load_asset(P)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
tmp = eas.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(0, 0, -5000), unreal.Rotator())
c = tmp.skeletal_mesh_component
c.set_skeletal_mesh_asset(sk) if hasattr(c, 'set_skeletal_mesh_asset') else c.set_skeletal_mesh(sk)
pel = c.get_socket_transform('pelvis', unreal.RelativeTransformSpace.RTS_COMPONENT)
want = unreal.Transform(unreal.Vector(pel.translation.x, pel.translation.y, RING_Z), unreal.Rotator(roll=0, pitch=0, yaw=90), unreal.Vector(1, 1, 1))
rel = unreal.MathLibrary.make_relative_transform(want, pel)
eas.destroy_actor(tmp)
r = rel.rotation.rotator()
out('pelvis comp %s rot %s' % (pel.translation, pel.rotation.rotator()))
out('REL %.3f %.3f %.3f | pitch %.3f yaw %.3f roll %.3f' % (rel.translation.x, rel.translation.y, rel.translation.z, r.pitch, r.yaw, r.roll))
