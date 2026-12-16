# Stage 12 wiring, part 2 (Lvl_PassengerRun): Gibby Fizz dispenser (galley nook, starboard wall aft of row 3), seat belt
# NB: unreal.Rotator(roll, pitch, yaw).
# sign switch (cockpit console, 25 cm right of the gyro), cockpit point (aisle between row 1 and the console). Idempotent.
import unreal
EAL = unreal.EditorAssetLibrary
try:
    out
except NameError:
    out = print
w = unreal.EditorLevelLibrary.get_editor_world()
assert 'Lvl_PassengerRun' in w.get_path_name(), w.get_path_name()
acts = {a.get_actor_label(): a for a in unreal.EditorLevelLibrary.get_all_level_actors()}
def place(label, cls, loc, rot, folder):
    a = acts.get(label)
    if a is None:
        a = unreal.EditorLevelLibrary.spawn_actor_from_class(cls, loc, rot)
        a.set_actor_label(label)
    a.set_actor_location_and_rotation(loc, rot, False, False)
    a.set_folder_path(folder)
    return a

d = place('PX_GibbyFizz', unreal.GibbyFizzDispenser, unreal.Vector(165, -800, 35), unreal.Rotator(0, 0, 180), 'Cabin')
d.set_editor_property('cup_class', unreal.BlueprintEditorLibrary.generated_class(unreal.load_asset('/Game/Passengers/BP_PaperCup')))
body = d.get_editor_property('body_mesh')
if not body.static_mesh:
    body.set_static_mesh(unreal.load_asset('/Game/Art/FirstPlayable/Meshes/SM_Galley_FizzDispenser'))
out('dispenser mesh=%s cup=%s pour=%s' % (body.static_mesh.get_name() if body.static_mesh else None, d.get_editor_property('cup_class'), d.get_editor_property('pour_sound')))

sw_cls = unreal.BlueprintEditorLibrary.generated_class(unreal.load_asset('/Game/Passengers/BP_SeatBeltSignSwitch'))
gy = acts['PF_GyroToggle']
s = place('PX_SeatBeltSwitch', sw_cls, gy.get_actor_location() + unreal.Vector(25, 0, 0),
          unreal.Rotator(0, -gy.get_actor_rotation().pitch, gy.get_actor_rotation().yaw - 180), 'Cabin')
# The gyro turned 180 about its own Z: the plate's +X (ON, up the slope) must point up the slope; the kit controls
# are placed with +X down the slope. The arm then rests toward OFF and MovingActiveRotation (copied from the gyro) throws it to ON.
out('switch at %s, %.1f cm from gyro' % (s.get_actor_location(), (s.get_actor_location() - gy.get_actor_location()).length()))

c = place('PX_CockpitPoint', unreal.PassengerCockpitPoint, unreal.Vector(0, -1320, 125), unreal.Rotator(0, 0, 90), "Cabin")
nav = unreal.NavigationSystemV1.get_navigation_system(w)
p = unreal.NavigationSystemV1.project_point_to_navigation(w, unreal.Vector(0, -1320, 40), None, None, unreal.Vector(50, 50, 120))
out('cockpit point nav projection: %s' % p)
