# Spawn NS_RockShatter in the EDITOR world (not PIE), for f4_conetest.sh. Python-spawned systems never activate in PIE
# (Gotchas), but they do in the editor world. Overrides: sys._rs_rv = User.RockVelocity, sys._rs_hn = User.HitNormal,
# sys._rs_yaw = component yaw (PlayShatter uses HitNormal.Rotation()), sys._rs_scale = component scale.
import unreal, sys
w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
s = unreal.load_asset('/Game/Art/FirstPlayable/FX/NS_RockShatter')
rv = getattr(sys, '_rs_rv', unreal.Vector(0, 0, 0))
hn = getattr(sys, '_rs_hn', None)
yaw = getattr(sys, '_rs_yaw', 0.0)
sc = getattr(sys, '_rs_scale', 1.0)
c = unreal.NiagaraFunctionLibrary.spawn_system_at_location(w, s, unreal.Vector(0, 0, 20000), unreal.Rotator(pitch=0.0, yaw=yaw, roll=0.0),
                                                           unreal.Vector(sc, sc, sc), True, True, unreal.NCPoolMethod.NONE, True)
c.set_variable_int('User.Chunks', 12)
c.set_variable_vec3('User.RockVelocity', rv)
if hn is not None:
    c.set_variable_vec3('User.HitNormal', hn)
out('spawned %s active %s rv %s hn %s yaw %s scale %s' % (c.get_name(), c.is_active(), rv, hn, yaw, sc))
