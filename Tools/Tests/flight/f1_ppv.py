"""F1: bounded PostProcessVolume over the flight deck that holds auto exposure to about 1 EV around the cabin's own value
(cabin measured at EV100 about -1.5 with f1_evbracket.sh; the deck's windshield view went to about -4 without it).
Idempotent: replaces FD_CockpitExposure. Prepend LVL='/Game/Maps/Test/<level>' or run on the open level."""
import unreal
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
EV_MIN, EV_MAX = -2.0, -1.0
for a in eas.get_all_level_actors():
    if a.get_actor_label() == 'FD_CockpitExposure':
        eas.destroy_actor(a)
v = eas.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, -1490, 205), unreal.Rotator(0, 0, 0))
v.set_actor_label('FD_CockpitExposure')
v.set_actor_scale3d(unreal.Vector(2.0, 1.25, 1.7))      # default brush 200 cm cube: x +-200, y -1365..-1615, z 35..375
v.set_editor_property('unbound', False)
v.set_editor_property('priority', 1.0)
v.set_editor_property('blend_radius', 40.0)
s = v.get_editor_property('settings')
s.set_editor_property('override_auto_exposure_min_brightness', True)
s.set_editor_property('override_auto_exposure_max_brightness', True)
s.set_editor_property('auto_exposure_min_brightness', EV_MIN)
s.set_editor_property('auto_exposure_max_brightness', EV_MAX)
v.set_editor_property('settings', s)
out('FD_CockpitExposure EV %.1f..%.1f' % (EV_MIN, EV_MAX))
