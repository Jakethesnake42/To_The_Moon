"""Dome terminal Review 7, must-fix X1 (Docs/Art/EarthLaunch_DomeTerminal_Brief.md "Review 7 (dome in game)"):
PPV_DomeExposure, a bounded PostProcessVolume over the dome, GATE 1 and the gangway vault to the rear door's edge, with
a fixed EV100, bloom 0.15 and no lens flares. editor-operator. Run with bridge_runpy.sh in the editor (not in PIE) in
Lvl_CargoRun or Lvl_PassengerRun. Re-runnable: deletes any PPV_DomeExposure first. Wrapper globals: EV (default
below), SAVE (default True). Tagged ShipExterior_Depot with the dome set, folder Depot/Dome.

The box: X -1600..1600, Y -400..4800 (the berth deck's door edge to past the dome's far wall), Z -100..1400. The ship's
cabin is at Y < -400 and never inside it. Blend radius 200, priority 10.
"""
import unreal

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EV = float(globals().get('EV', 10.0))
SAVE = globals().get('SAVE', True)

old = [a for a in eas.get_all_level_actors() if a.get_actor_label() == 'PPV_DomeExposure']
for a in old:
    eas.destroy_actor(a)

X0, X1_, Y0, Y1, Z0, Z1 = -1600.0, 1600.0, -400.0, 4800.0, -100.0, 1400.0
c = unreal.Vector((X0 + X1_) / 2, (Y0 + Y1) / 2, (Z0 + Z1) / 2)
v = eas.spawn_actor_from_class(unreal.PostProcessVolume, c, unreal.Rotator())
v.set_actor_label('PPV_DomeExposure')
v.set_folder_path('Depot/Dome')
v.tags = [unreal.Name('ShipExterior_Depot')]
# the default brush is a 200 cm cube
v.set_actor_scale3d(unreal.Vector((X1_ - X0) / 200.0, (Y1 - Y0) / 200.0, (Z1 - Z0) / 200.0))
v.set_editor_property('unbound', False)
v.set_editor_property('blend_radius', 200.0)
v.set_editor_property('priority', 10.0)
v.set_editor_property('enabled', True)

s = v.get_editor_property('settings')
for prop, val in (('auto_exposure_method', unreal.AutoExposureMethod.AEM_HISTOGRAM),
                  ('auto_exposure_min_brightness', EV), ('auto_exposure_max_brightness', EV),
                  ('auto_exposure_bias', 0.0), ('auto_exposure_speed_up', 3.0), ('auto_exposure_speed_down', 1.0),
                  ('bloom_intensity', 0.15), ('lens_flare_intensity', 0.0)):
    s.set_editor_property(prop, val)
    s.set_editor_property('override_' + prop, True)
v.set_editor_property('settings', s)

o, e = v.get_actor_bounds(False)
w = unreal.EditorLevelLibrary.get_editor_world()
msg = 'X1 PPV_DomeExposure in %s (replaced %d): EV100 %.2f, bloom 0.15, flares 0, X %.0f..%.0f Y %.0f..%.0f Z %.0f..%.0f' % (
    w.get_name(), len(old), EV, o.x - e.x, o.x + e.x, o.y - e.y, o.y + e.y, o.z - e.z, o.z + e.z)
if SAVE:
    msg += '; saved %s' % les.save_current_level()
out(msg)
