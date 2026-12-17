# F3 round 2 Niagara fixes 6, 7 (Niagara part), 11 (Docs/Art/DamageZones_Brief.md "F3 round 2"). Edits the saved
# systems in place. Paste as the ProgrammaticToolset.execute_tool_script script; then poll GetSystemCompileState per
# system until it is not compiling or stale, then save (Docs/Gotchas.md).
import json
NS = 'NiagaraToolsets.NiagaraToolset_System.'
FLOAT = '/Script/Niagara.NiagaraFloat'
HLSL = '/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression'
NA = 'Particles.NormalizedAge'
SYS = {'refPath': ''}


def T(n, d):
    return execute_tool(NS + n, json.dumps(d))['returnValue']


def ref(em, script='', module='', inputs=None):
    return {'system': SYS, 'emitterName': em, 'scriptName': script, 'moduleName': module,
            'rendererIndex': -1, 'inputNameStack': inputs or []}


def setv(em, script, module, inp, struct, value):
    T('SetStackInputData', {'stackInputRef': ref(em, script, module, [inp]),
                            'inputData': {'struct': {'refPath': struct}, 'value': value}})


def hl(em, script, module, inp, expr):
    setv(em, script, module, inp, HLSL, {'hlslExpression': expr})


def setp_module(em, script, param):
    """Name of the SetParameters module in this script that writes param."""
    topo = T('GetEmitterTopology', {'emitterRef': ref(em)})
    key = {'ParticleSpawnScript': 'particleSpawnScript', 'ParticleUpdateScript': 'particleUpdateScript'}[script]
    for m in topo[key]['modules']:
        for i in m['inputs']:
            if i['name'] == param:
                return m['moduleName']
    raise RuntimeError('no %s in %s %s' % (param, em, script))


def setparam(em, script, param, expr):
    hl(em, script, setp_module(em, script, param), param, expr)


def rate(em, r):
    setv(em, 'EmitterUpdateScript', 'SpawnRate', 'SpawnRate', FLOAT, {'value': r})


def life(em, expr):
    hl(em, 'ParticleSpawnScript', 'InitializeParticle', 'Lifetime', expr)


def cap(em, n):
    T('SetEmitterData', {'emitter': ref(em), 'emitterData': {'propertyValues': json.dumps({'PreAllocationCount': n})}})


def pw(a, b, k):
    return 'float3(1.0, 1.0, 1.0) * max(min(lerp(%s, %s, %s / %s), lerp(%s, 0.0, (%s - %s) / %s)), 0.0)' % (
        a, b, NA, k, b, NA, k, round(1.0 - k, 4))


def use(name):
    SYS['refPath'] = '/Game/Art/FirstPlayable/FX/' + name + '.' + name


def fix6_hiss():
    use('NS_Hiss')
    for em in ('Streaks', 'Streaks_Ink'):
        rate(em, 24.0)
        life(em, 'lerp(0.25, 0.35, rand(1.0))')   # speed = 0.95 x path (61-77 cm) / life: about 175-305 cm/s
        setparam(em, 'ParticleUpdateScript', 'Particles.Scale', 'float3(1.2, 2.5, 2.5) * (1.0 - %s)' % NA)
        cap(em, 8)


FLAME_SCALE = ('(1.5 * (%s < 0.3 ? lerp(0.6, 1.2, %s / 0.3) : lerp(1.2, 0.0, (%s - 0.3) / 0.7)) * '
               '(1.0 + 0.15 * sin(50.2654825 * Particles.Age))).xxx' % (NA, NA, NA))


def fix7_fire():
    use('NS_Fire_Small')
    for em, r, n in (('Flame_Orange', 9.0, 12), ('Flame_Red', 6.0, 8), ('Flame_Core', 3.0, 5)):
        rate(em, r)
        cap(em, n)
        setparam(em, 'ParticleUpdateScript', 'Particles.Scale', FLAME_SCALE)
    em = 'Smoke'
    rate(em, 4.0)
    cap(em, 8)
    setparam(em, 'ParticleSpawnScript', 'Particles.Position', 'Engine.Owner.Position + float3(0.0, 0.0, 75.0)')
    setparam(em, 'ParticleSpawnScript', 'Particles.Velocity', 'float3(0.0, 0.0, 80.0)')
    setparam(em, 'ParticleUpdateScript', 'Particles.Scale', pw('0.8', '2.0', 0.8))


def fix11_wisp():
    use('NS_SmokeWisp')
    for em in ('Wisp', 'Wisp_Light'):
        hl(em, 'ParticleSpawnScript', 'AddVelocityInCone', 'Velocity Strength', '45.0')
        setparam(em, 'ParticleUpdateScript', 'Particles.Scale', pw('0.3', '1.0', 0.8))


def run():
    res = {}
    for f in (fix6_hiss, fix7_fire, fix11_wisp):
        try:
            f()
            res[f.__name__] = 'ok'
        except Exception as e:
            res[f.__name__] = 'ERR ' + str(e)[:800]
            break
    return res
