"""Test only: fixed exposure on each local player's camera post-process (PIE). EV = EV100 (min = max), or None to clear.
Prepend 'EV=<value>' and exec (see evshot.sh)."""
import unreal, cargo_driver as d

def set_ev(ev):
    for name in ('server', 'client'):
        pawn = d.pc(name).get_controlled_pawn()
        cam = pawn.get_component_by_class(unreal.CameraComponent)
        s = cam.get_editor_property('post_process_settings')
        on = ev is not None
        for k in ('auto_exposure_min_brightness', 'auto_exposure_max_brightness', 'auto_exposure_speed_up', 'auto_exposure_speed_down'):
            s.set_editor_property('override_' + k, on)
        if on:
            s.set_editor_property('auto_exposure_min_brightness', ev)
            s.set_editor_property('auto_exposure_max_brightness', ev)
            s.set_editor_property('auto_exposure_speed_up', 20.0)
            s.set_editor_property('auto_exposure_speed_down', 20.0)
        cam.set_editor_property('post_process_settings', s, unreal.PropertyAccessChangeNotifyMode.NEVER)
        cam.set_editor_property('post_process_blend_weight', 1.0, unreal.PropertyAccessChangeNotifyMode.NEVER)
        out('%s camera ev %s' % (name, ev))
set_ev(EV)
