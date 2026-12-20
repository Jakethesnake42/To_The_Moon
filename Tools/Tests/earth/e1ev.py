"""Fix pass helper: set PPV_FieldExposure's Min/Max EV100 in both PIE worlds (runtime only, for an A/B shot)."""
import unreal
import cargo_driver as d

def set_ev(ev):
    for who in ('server', 'client'):
        for v in unreal.GameplayStatics.get_all_actors_with_tag(d.pc(who), 'PPV_FieldExposure'):
            s = v.settings
            s.auto_exposure_min_brightness = ev
            s.auto_exposure_max_brightness = ev
            v.settings = s
            unreal.log('[E1EV] %s EV100 %.2f weight %.2f' % (who, v.settings.auto_exposure_min_brightness, v.blend_weight))
