"""Earth launch art Review 2, M1: the unbound fixed-EV field volume PPV_FieldExposure (priority 10) in the open level.
Idempotent (replaces an existing one). EV from the gate-deck VisualizeHDR reading: E = -1.49, Min = Max = E - 0.5 = -1.99 first; the final pass (darker Tarmac #2F323B) moved it to E = -1.49 (closer to the tarmac band from the seat and the deck).
The blend weight is driven at runtime by ULaunchSequenceComponent (1 at HomeDock/Ground, 0 in Space/Depot)."""
import unreal
EV = -1.49
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
for a in eas.get_all_level_actors():
    if isinstance(a, unreal.PostProcessVolume) and 'PPV_FieldExposure' in [str(t) for t in a.tags]:
        eas.destroy_actor(a)
v = eas.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, -388, 300), unreal.Rotator(0, 0, 0))
v.set_actor_label('PPV_FieldExposure')
v.tags = [unreal.Name('PPV_FieldExposure')]
v.set_folder_path('EarthField')
v.unbound = True
v.priority = 10.0
v.blend_weight = 1.0
s = unreal.PostProcessSettings()
s.override_auto_exposure_method = True
s.auto_exposure_method = unreal.AutoExposureMethod.AEM_HISTOGRAM
s.override_auto_exposure_min_brightness = True
s.auto_exposure_min_brightness = EV
s.override_auto_exposure_max_brightness = True
s.auto_exposure_max_brightness = EV
s.override_auto_exposure_bias = True
s.auto_exposure_bias = 0.0
s.override_auto_exposure_speed_up = True
s.auto_exposure_speed_up = 3.0
s.override_auto_exposure_speed_down = True
s.auto_exposure_speed_down = 1.0
v.settings = s
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
out('PPV_FieldExposure in %s: unbound %s prio %.0f EV %.2f..%.2f bias %.1f speed %.0f/%.0f' % (w.get_name(), v.unbound, v.priority,
    v.settings.auto_exposure_min_brightness, v.settings.auto_exposure_max_brightness, v.settings.auto_exposure_bias,
    v.settings.auto_exposure_speed_up, v.settings.auto_exposure_speed_down))
