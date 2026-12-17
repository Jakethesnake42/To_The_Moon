# F5 Niagara systems (Art/FirstPlayable/README.md "Inside repairs" > Niagara systems). Paste the whole file as the
# ProgrammaticToolset.execute_tool_script script, set WHICH, run. New systems are created from scratch (delete the asset
# first to rebuild); the NS_Fire_Small / NS_Hiss edits change the saved systems in place (run them once).
# Afterwards poll GetSystemCompileState per system until not compiling or stale, THEN save (Docs/Gotchas.md).
import json

WHICH = ['NS_WeldArc', 'NS_WeldDone', 'NS_TapePeel', 'NS_FoamJet', 'NS_Steam', 'NS_Zap', 'fire_size', 'hiss_mode']
NS = 'NiagaraToolsets.NiagaraToolset_System.'
DIR = '/Game/Art/FirstPlayable/FX'
MESH = '/Game/Art/FirstPlayable/Meshes/'
FLOAT = '/Script/Niagara.NiagaraFloat'
INT = '/Script/Niagara.NiagaraInt32'
BOOL = '/Script/Niagara.NiagaraBool'
V3 = '/Script/CoreUObject.Vector3f'
POS = '/Script/Niagara.NiagaraPosition'
QUAT = '/Script/CoreUObject.Quat4f'
HLSL = '/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression'
ENUMV = '/Script/NiagaraEditor.NiagaraExt_StackInputData_Enum'
CS_ENUM = '/Script/Niagara.ENiagaraCoordinateSpace'
PS, PU, EU = 'ParticleSpawnScript', 'ParticleUpdateScript', 'EmitterUpdateScript'
NA = 'Particles.NormalizedAge'
SYS = {'refPath': ''}
RQUAT = 'normalize(float4(rand(2.0) - 1.0, rand(2.0) - 1.0, rand(2.0) - 1.0, rand(2.0) - 1.0))'
ROLLQ = 'normalize(float4(rand(2.0) - 1.0, 0.0, 0.0, rand(2.0) - 1.0) + float4(0.0, 0.0, 0.0, 0.001))'
HALF = '(int)(frac((float)Particles.UniqueID * 0.5) * 2.0 + 0.5)'   # 50/50 mesh index (no integer %)
BIG = (-150, -150, -150, 150, 150, 150)


def T(n, d):
    return execute_tool(NS + n, json.dumps(d))['returnValue']


def mesh(n):
    return MESH + n + '.' + n


def ref(em, script='', module='', inputs=None, ri=-1):
    return {'system': SYS, 'emitterName': em, 'scriptName': script, 'moduleName': module,
            'rendererIndex': ri, 'inputNameStack': inputs or []}


def use(name):
    SYS['refPath'] = DIR + '/' + name + '.' + name


def new_system(name):
    use(name)
    T('CreateNiagaraSystem', {'assetName': name, 'assetPath': DIR,
                              'templateSystem': {'refPath': '/Niagara/DefaultAssets/DefaultSystem.DefaultSystem'}})
    for e in T('GetSystemSummary', {'system': SYS})['emitters']:
        T('RemoveEmitter', {'emitterToRemove': ref(e['emitterName'])})


def emitter(name, meshes, facing='Default', local=False, bounds=BIG, cap=16):
    T('AddEmitter', {'system': SYS, 'templateEmitter': {'refPath': '/Niagara/DefaultAssets/Templates/Emitters/Minimal.Minimal'},
                     'emitterName': name})
    T('RemoveRenderer', {'rendererToRemove': ref(name, ri=0)})
    r = T('AddRenderer', {'newRendererLocation': ref(name),
                          'rendererClass': {'refPath': '/Script/Niagara.NiagaraMeshRendererProperties'}})
    rd = {'Meshes': [{'mesh': mesh(m)} for m in meshes], 'FacingMode': facing, 'bOverrideMaterials': False,
          'bCastShadows': False}
    T('SetRendererData', {'renderer': ref(name, ri=r['rendererIndex']), 'rendererData': {'propertyValues': json.dumps(rd)}})
    ed = {'bLocalSpace': local, 'bDeterminism': False, 'SimTarget': 'CPUSim', 'CalculateBoundsMode': 'Fixed',
          'FixedBounds': {'min': {'x': bounds[0], 'y': bounds[1], 'z': bounds[2]},
                          'max': {'x': bounds[3], 'y': bounds[4], 'z': bounds[5]}, 'isValid': True},
          'AllocationMode': 'ManualEstimate', 'PreAllocationCount': cap}
    T('SetEmitterData', {'emitter': ref(name), 'emitterData': {'propertyValues': json.dumps(ed)}})
    enum_in(name, EU, 'EmitterState', 'Life Cycle Mode',
            '/Niagara/Enums/ENiagaraEmitterLifeCycleMode.ENiagaraEmitterLifeCycleMode', 'ENiagaraEmitterLifeCycleMode::NewEnumerator1', 'Self')


def setv(em, script, module, inp, struct, value):
    T('SetStackInputData', {'stackInputRef': ref(em, script, module, [inp]),
                            'inputData': {'struct': {'refPath': struct}, 'value': value}})


def hl(em, script, module, inp, expr):
    setv(em, script, module, inp, HLSL, {'hlslExpression': expr})


def fl(em, script, module, inp, v):
    setv(em, script, module, inp, FLOAT, {'value': v})


def in_(em, script, module, inp, v):
    setv(em, script, module, inp, INT, {'value': v})


def vec(em, script, module, inp, x, y, z):
    setv(em, script, module, inp, V3, {'x': x, 'y': y, 'z': z})


def enum_in(em, script, module, inp, enum, name, disp):
    setv(em, script, module, inp, ENUMV, {'enum': {'refPath': enum}, 'enumName': name, 'displayName': disp})


def module(em, script, path):
    n = path.split('/')[-1]
    return T('AddModule', {'moduleLocationRef': ref(em, script), 'moduleAsset': {'refPath': path + '.' + n}})['moduleName']


def setp(em, script, entries):
    params = []
    for n, t, e in entries:
        dv = {'struct': {'refPath': FLOAT}, 'value': {'value': 0.0}} if t == FLOAT else \
             {'struct': {'refPath': INT}, 'value': {'value': 0}} if t == INT else \
             {'struct': {'refPath': POS}, 'value': {'x': 0, 'y': 0, 'z': 0}} if t == POS else \
             {'struct': {'refPath': V3}, 'value': {'x': 0, 'y': 0, 'z': 0}} if t == V3 else \
             {'struct': {'refPath': QUAT}, 'value': {'x': 0, 'y': 0, 'z': 0, 'w': 1}}
        params.append({'variable': {'name': n, 'type': {'classStructOrEnum': {'refPath': t}}}, 'defaultValue': dv})
    mn = T('AddSetParametersModule', {'moduleLocationRef': ref(em, script), 'parameters': params})['moduleName']
    for n, t, e in entries:
        hl(em, script, mn, n, e)
    return mn


def user_var(name, t, v):
    dv = {'value': v} if t in (FLOAT, INT) else {'x': v[0], 'y': v[1], 'z': v[2]}
    T('AddUserVariables', {'system': SYS, 'variablesToAdd': [{
        'name': name, 'description': '', 'type': {'classStructOrEnum': {'refPath': t}},
        'defaultValue': {'struct': {'refPath': t}, 'value': dv}}]})


def rate_expr(em, expr):
    m = module(em, EU, '/Niagara/Modules/Emitter/SpawnRate')
    hl(em, EU, m, 'SpawnRate', expr)


def burst(em, n):
    b = module(em, EU, '/Niagara/Modules/Emitter/SpawnBurst_Instantaneous')
    in_(em, EU, b, 'Spawn Count', n)


def once(em, dur):
    enum_in(em, EU, 'EmitterState', 'Loop Behavior', '/Niagara/Enums/ENiagara_EmitterStateOptions.ENiagara_EmitterStateOptions',
            'ENiagara_EmitterStateOptions::NewEnumerator1', 'Once')
    fl(em, EU, 'EmitterState', 'Loop Duration', dur)


def lifetime(em, expr):
    hl(em, PS, 'InitializeParticle', 'Lifetime', expr)


def solve(em):
    module(em, PU, '/Niagara/Modules/Solvers/SolveForcesAndVelocity')


def cone(em, strength_expr, angle):
    m = module(em, PS, '/Niagara/Modules/Spawn/Velocity/AddVelocityInCone')
    hl(em, PS, m, 'Velocity Strength', strength_expr)
    fl(em, PS, m, 'Cone Angle', angle)
    vec(em, PS, m, 'Cone Axis', 1, 0, 0)
    enum_in(em, PS, m, 'Cone Axis Coordinate Space', CS_ENUM, 'ENiagaraCoordinateSpace::Local', 'Local')


def gravity(em):
    module(em, PU, '/Niagara/Modules/Update/Forces/GravityForce')


def spin_q(rate_deg):
    """Spin about a random axis at rate_deg (+-) per second; needs Particles.SpinAxis / SpinRate set at spawn."""
    return 'float4(Particles.SpinAxis * sin(0.5 * Particles.SpinRate * Particles.Age), cos(0.5 * Particles.SpinRate * Particles.Age))'


def spin_spawn(lo, hi):
    return [('Particles.SpinAxis', V3, 'normalize(float3(rand(2.0) - 1.0, rand(2.0) - 1.0, rand(2.0) - 1.0) + 0.001)'),
            ('Particles.SpinRate', FLOAT, 'radians(lerp(%f, %f, rand(1.0))) * (rand(1.0) < 0.5 ? -1.0 : 1.0)' % (lo, hi))]


def pw(a, b, k):
    return 'float3(1.0, 1.0, 1.0) * max(min(lerp(%s, %s, %s / %s), lerp(%s, 0.0, (%s - %s) / %s)), 0.0)' % (
        a, b, NA, k, b, NA, k, round(1.0 - k, 4))


def sparks(em, cap, count_rate, speed, angle, life, scale, once_n=0):
    emitter(em, ['SM_FX_Spark', 'SM_FX_Spark_Orange'], facing='CameraPosition', cap=cap)
    if once_n:
        once(em, 0.6); burst(em, once_n)
    else:
        rate_expr(em, count_rate)
    lifetime(em, life)
    cone(em, speed, angle)
    setp(em, PS, [('Particles.MeshIndex', INT, HALF), ('Particles.MeshOrientation', QUAT, ROLLQ)])
    gravity(em); solve(em)
    setp(em, PU, [('Particles.Scale', V3, '(%s * (1.0 - %s)).xxx' % (scale, NA))])


def build_weldarc():
    new_system('NS_WeldArc')
    em = 'Core'   # one star at the arc: 12/s x 0.12 s keeps 1-2 alive, new roll and +-20 % size every frame
    emitter(em, ['SM_FX_Spark'], facing='CameraPosition', local=True, cap=3)
    rate_expr(em, '12.0'); lifetime(em, '0.12')
    setp(em, PU, [('Particles.Scale', V3, '(4.0 * lerp(0.8, 1.2, rand(1.0))).xxx'), ('Particles.MeshOrientation', QUAT, ROLLQ)])
    sparks('Sparks', 16, '25.0', 'lerp(150.0, 350.0, rand(1.0))', 70.0, 'lerp(0.3, 0.5, rand(1.0))', '1.5')
    em = 'Fume'
    emitter(em, ['SM_FX_Puff'], cap=4)
    rate_expr(em, '3.0'); lifetime(em, '1.0')
    setp(em, PS, [('Particles.Velocity', V3, 'float3(0.0, 0.0, 40.0)'), ('Particles.MeshOrientation', QUAT, RQUAT)])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, '(lerp(0.2, 0.8, %s) * min(1.0, (1.0 - %s) * 5.0)).xxx' % (NA, NA))])


def build_welddone():
    new_system('NS_WeldDone')
    em = 'Ring'
    emitter(em, ['SM_FX_Puff_Light'], local=True, cap=10)
    once(em, 0.6); burst(em, 10); lifetime(em, '0.5')
    setp(em, PS, [('Particles.RingA', FLOAT, '0.62831853 * (float)Particles.UniqueID')])
    setp(em, PS, [('Particles.Position', POS, 'float3(1.0, cos(Particles.RingA) * 30.0, sin(Particles.RingA) * 30.0)'),
                  ('Particles.Velocity', V3, 'float3(0.0, cos(Particles.RingA) * 80.0, sin(Particles.RingA) * 80.0)'),
                  ('Particles.MeshOrientation', QUAT, RQUAT)])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, 'max(%s < 0.4 ? lerp(0.5, 1.5, %s / 0.4) : lerp(1.5, 0.0, (%s - 0.4) / 0.6), 0.0).xxx' % (NA, NA, NA))])
    em = 'Flash'
    emitter(em, ['SM_FX_Spark'], facing='CameraPosition', local=True, cap=1)
    once(em, 0.6); burst(em, 1); lifetime(em, '0.08')
    setp(em, PU, [('Particles.Scale', V3, '(8.0).xxx')])
    sparks('Sparks', 12, '', 'lerp(150.0, 400.0, rand(1.0))', 70.0, 'lerp(0.35, 0.6, rand(1.0))', '1.5', once_n=12)


def build_tapepeel():
    new_system('NS_TapePeel')
    em = 'Strips'
    emitter(em, ['SM_FX_TapeStrip'], local=True, bounds=(-100, -100, -100, 100, 100, 100), cap=5)
    once(em, 0.6); burst(em, 5); lifetime(em, '1.2')
    setp(em, PS, [('Particles.RingA', FLOAT, '1.25663706 * (float)Particles.UniqueID + rand(0.5)')] + spin_spawn(180.0, 360.0))
    setp(em, PS, [('Particles.Position', POS, 'float3(0.0, cos(Particles.RingA) * 15.0, sin(Particles.RingA) * 15.0)'),
                  ('Particles.Velocity', V3, 'float3(lerp(100.0, 180.0, rand(1.0)), cos(Particles.RingA) * lerp(40.0, 90.0, rand(1.0)), sin(Particles.RingA) * lerp(40.0, 90.0, rand(1.0)))')])
    # After 0.25 s: pulled back into the hole (point attraction to the origin, about 1,200 cm/s2); gone within 8 cm.
    setp(em, PU, [('Particles.Velocity', V3,
                   'Particles.Velocity - (Particles.Age > 0.25 ? normalize(Particles.Position + 0.001) * 1200.0 * Engine.DeltaTime : float3(0.0, 0.0, 0.0))'),
                  ('Particles.MeshOrientation', QUAT, spin_q(0))])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, '(lerp(1.0, 0.6, %s) * (Particles.Age > 0.3 && length(Particles.Position) < 8.0 ? 0.0 : 1.0)).xxx' % NA)])
    em = 'Puffs'
    emitter(em, ['SM_FX_Puff_Light'], local=True, bounds=(-100, -100, -100, 100, 100, 100), cap=2)
    once(em, 0.6); burst(em, 2); lifetime(em, '0.6')
    cone(em, '50.0', 60.0)
    setp(em, PS, [('Particles.MeshOrientation', QUAT, RQUAT)])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, pw('0.3', '1.0', 0.4))])


def foam(em, m, rate, cap):
    emitter(em, [m], bounds=(-400, -400, -400, 400, 400, 400), cap=cap)
    rate_expr(em, '%f * saturate(User.Pressure)' % rate)
    lifetime(em, 'lerp(0.55, 0.7, rand(1.0))')
    cone(em, 'lerp(550.0, 700.0, rand(1.0)) * saturate(User.Pressure)', 20.0)
    setp(em, PS, spin_spawn(90.0, 90.0))
    setp(em, PU, [('Particles.Velocity', V3,
                   'Particles.Velocity * max(1.0 - 2.0 * Engine.DeltaTime, 0.0) + float3(0.0, 0.0, -150.0 * Engine.DeltaTime)'),
                  ('Particles.MeshOrientation', QUAT, spin_q(0))])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, 'max(min(lerp(0.15, 1.0, saturate(%s / 0.6)), saturate((1.0 - %s) / 0.15)), 0.0).xxx' % (NA, NA))])


def build_foamjet():
    new_system('NS_FoamJet')
    user_var('User.Pressure', FLOAT, 1.0)
    foam('Foam', 'SM_FX_Puff_Foam', 24.0, 18)
    foam('Foam_Blue', 'SM_FX_Puff_FoamBlue', 16.0, 12)
    em = 'Core'
    emitter(em, ['SM_FX_Streak'], facing='Velocity', bounds=(-400, -400, -400, 400, 400, 400), cap=3)
    rate_expr(em, '15.0 * saturate(User.Pressure)')
    lifetime(em, '0.12')
    cone(em, '700.0 * saturate(User.Pressure)', 4.0)
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, '(1.2).xxx')])


def build_steam():
    new_system('NS_Steam')
    em = 'Puffs'
    emitter(em, ['SM_FX_Puff_Foam', 'SM_FX_Puff_Light'], bounds=(-200, -200, -50, 200, 200, 350), cap=12)
    once(em, 0.6); burst(em, 12)
    lifetime(em, 'lerp(1.2, 1.6, rand(1.0))')
    setp(em, PS, [('Particles.MeshIndex', INT, 'rand(1.0) < 0.3 ? 1 : 0'), ('Particles.SteamA', FLOAT, '6.28318531 * rand(1.0)')] + spin_spawn(40.0, 120.0))
    setp(em, PS, [('Particles.Velocity', V3, 'float3(cos(Particles.SteamA) * 30.0, sin(Particles.SteamA) * 30.0, lerp(90.0, 140.0, rand(1.0)))')])
    setp(em, PU, [('Particles.MeshOrientation', QUAT, spin_q(0))])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, pw('0.3', '2.0', 0.5))])


def build_zap():
    new_system('NS_Zap')
    user_var('User.Target', V3, (0.0, 0.0, 0.0))
    bb = (-200, -200, -200, 200, 200, 200)
    em = 'Flash'
    emitter(em, ['SM_FX_Spark'], facing='CameraPosition', bounds=bb, cap=1)
    once(em, 0.6); burst(em, 1); lifetime(em, '0.1')
    setp(em, PU, [('Particles.Scale', V3, '(10.0).xxx')])
    em = 'Bolts'   # world space: random points on the first 60 % of the line from the box to User.Target
    emitter(em, ['SM_FX_Bolt'], bounds=bb, cap=8)
    once(em, 0.6); burst(em, 8)
    lifetime(em, 'lerp(0.15, 0.25, rand(1.0))')
    setp(em, PS, [('Particles.ZapDir', V3, 'normalize(User.Target - Engine.Owner.Position + float3(0.001, 0.0, 0.0))'),
                  ('Particles.ZapRoll', FLOAT, '6.28318531 * rand(1.0)')])
    setp(em, PS, [('Particles.Position', POS, 'Engine.Owner.Position + (User.Target - Engine.Owner.Position) * rand(0.6)'),
                  ('Particles.MeshOrientation', QUAT,
                   'normalize(float4(0.0, -Particles.ZapDir.z, Particles.ZapDir.y, 1.0 + Particles.ZapDir.x + 0.0001))'),
                  ('Particles.Scale', V3, 'lerp(1.0, 1.6, rand(1.0)).xxx')])
    sparks('Sparks', 16, '', 'lerp(200.0, 450.0, rand(1.0))', 90.0, 'lerp(0.35, 0.6, rand(1.0))', '2.0', once_n=16)
    em = 'Smoke'
    emitter(em, ['SM_FX_Puff'], bounds=bb, cap=3)
    once(em, 0.6); burst(em, 3); lifetime(em, '1.0')
    setp(em, PS, [('Particles.Velocity', V3, 'float3(rand(20.0) - 10.0, rand(20.0) - 10.0, lerp(30.0, 60.0, rand(1.0)))'),
                  ('Particles.MeshOrientation', QUAT, RQUAT)])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, pw('0.3', '1.2', 0.4))])


def setp_module(em, script, param):
    topo = T('GetEmitterTopology', {'emitterRef': ref(em)})
    key = {'ParticleSpawnScript': 'particleSpawnScript', 'ParticleUpdateScript': 'particleUpdateScript'}[script]
    for m in topo[key]['modules']:
        for i in m['inputs']:
            if i['name'] == param:
                return m['moduleName']
    raise RuntimeError('no %s in %s %s' % (param, em, script))


def setparam(em, script, param, expr):
    hl(em, script, setp_module(em, script, param), param, expr)


FLAME_SCALE = ('(User.Size * 1.5 * (%s < 0.3 ? lerp(0.6, 1.2, %s / 0.3) : lerp(1.2, 0.0, (%s - 0.3) / 0.7)) * '
               '(1.0 + 0.15 * sin(50.2654825 * Particles.Age))).xxx' % (NA, NA, NA))


def fire_size():
    """NS_Fire_Small: User.Size (default 1) scales every flame's spawn rate and mesh scale and the smoke's height."""
    use('NS_Fire_Small')
    user_var('User.Size', FLOAT, 1.0)
    for em, r in (('Flame_Orange', 9.0), ('Flame_Red', 6.0), ('Flame_Core', 3.0)):
        hl(em, EU, 'SpawnRate', 'SpawnRate', '%f * max(User.Size, 0.0)' % r)
        setparam(em, PU, 'Particles.Scale', FLAME_SCALE)
    setparam('Smoke', PS, 'Particles.Position', 'Engine.Owner.Position + float3(0.0, 0.0, 75.0 * User.Size)')


def hiss_mode():
    """NS_Hiss: User.Mode (int, default 1): 1 = as before, 2 = only the new EdgeWhistle ring, 0 = off."""
    use('NS_Hiss')
    user_var('User.Mode', INT, 1)
    for em, r in (('Streaks', 24.0), ('Streaks_Ink', 24.0), ('Swirl', 2.0)):
        hl(em, EU, 'SpawnRate', 'SpawnRate', '%f * (User.Mode == 1 ? 1.0 : 0.0)' % r)
    em = 'EdgeWhistle'
    emitter(em, ['SM_FX_Streak', 'SM_FX_Streak_Ink'], facing='Velocity', local=True, bounds=(-100, -100, -100, 100, 100, 100), cap=8)
    rate_expr(em, '8.0 * (User.Mode == 2 ? 1.0 : 0.0)')
    lifetime(em, '0.12')
    setp(em, PS, [('Particles.MeshIndex', INT, HALF), ('Particles.EdgeA', FLOAT, '6.28318531 * rand(1.0)'),
                  ('Particles.EdgeR', FLOAT, 'lerp(38.0, 42.0, rand(1.0))')])
    setp(em, PS, [('Particles.Position', POS, 'float3(8.0, cos(Particles.EdgeA) * Particles.EdgeR, sin(Particles.EdgeA) * Particles.EdgeR)'),
                  ('Particles.Velocity', V3, 'float3(0.0, -cos(Particles.EdgeA) * 120.0, -sin(Particles.EdgeA) * 120.0)')])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, '(0.6 * (1.0 - 0.5 * %s)).xxx' % NA)])


BUILDERS = {'NS_WeldArc': build_weldarc, 'NS_WeldDone': build_welddone, 'NS_TapePeel': build_tapepeel,
            'NS_FoamJet': build_foamjet, 'NS_Steam': build_steam, 'NS_Zap': build_zap,
            'fire_size': fire_size, 'hiss_mode': hiss_mode}


def run():
    res = {}
    for w in WHICH:
        try:
            BUILDERS[w]()
            res[w] = 'ok'
        except Exception as e:
            res[w] = 'ERR ' + str(e)[:1500]
            break
    return res
