# F6d: render what each hull camera sees, in the open editor level (no PIE), to Saved/Shots/F6d/feeds/<prefix>_<n>.png at
# 640 x 480 with the channel's FOV (80 for 1 DOOR, 70 otherwise) from its lens (CameraMesh's Lens socket, aim offset
# included). A temporary SceneCapture2D actor is spawned and destroyed (the level is left as it was). Optional
# AIM_<n> = 'p,y,r' env-free override: set FEEDSHOT_AIM below before running to try an aim without moving the camera.
#   Tools/Tests/bridge_runpy.sh C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6d_feedshot.py 120
import unreal, os
PREFIX = globals().get('FEEDSHOT_PREFIX', 'feed')
TRY = globals().get('FEEDSHOT_AIM', {})          # {channel: (pitch, yaw, roll)} added on top of the lens rotation
DIR = 'C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/F6d/feeds/'
os.makedirs(DIR, exist_ok=True)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
w = unreal.EditorLevelLibrary.get_editor_world()
for x in eas.get_all_level_actors():
    if isinstance(x, unreal.SceneCapture2D) and x.get_actor_label().startswith('SceneCapture2D'):
        eas.destroy_actor(x)   # a leftover from an earlier failed run
rt = unreal.RenderingLibrary.create_render_target2d(w, 640, 480, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
for a in sorted(eas.get_all_level_actors(), key=lambda a: a.get_actor_label()):
    if not isinstance(a, unreal.HullCamMount):
        continue
    cm = [c for c in a.get_components_by_class(unreal.StaticMeshComponent) if c.get_name() == 'CameraMesh'][0]
    t = cm.get_socket_transform('Lens', unreal.RelativeTransformSpace.RTS_WORLD)
    rot = t.rotation.rotator()
    label = a.get_actor_label()
    ch = int(label.split('_')[2])
    if ch in TRY:
        q = unreal.MathLibrary.compose_rotators(unreal.Rotator(pitch=TRY[ch][0], yaw=TRY[ch][1], roll=TRY[ch][2]), rot)
        rot = q
    cap = eas.spawn_actor_from_class(unreal.SceneCapture2D, t.translation, rot)
    try:
        c = cap.capture_component2d
        c.set_editor_property('fov_angle', 80.0 if ch == 1 else 70.0)
        c.set_editor_property('texture_target', rt)
        c.set_editor_property('capture_source', unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
        c.hide_actor_components(a, True)
        c.capture_scene()
        unreal.RenderingLibrary.export_render_target(w, rt, DIR, '%s_%s.png' % (PREFIX, label[7:]))
    finally:
        eas.destroy_actor(cap)
    out('%s lens (%.0f,%.0f,%.0f) rot P %.1f Y %.1f R %.1f -> %s%s_%s.png' % (label, t.translation.x, t.translation.y, t.translation.z,
        rot.pitch, rot.yaw, rot.roll, DIR, PREFIX, label[7:]))
