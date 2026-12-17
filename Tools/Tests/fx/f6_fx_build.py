# F6a Niagara systems (Art/FirstPlayable/README.md "EVA" > Niagara systems): NS_SuitPuff, NS_CycleHiss, NS_HatchBurst.
# Run with: python Tools/Tests/mcp_call.py script Tools/Tests/fx/f6_fx_build.py (the helpers are copied from f5_fx_build.py;
# delete an asset first to rebuild it). Then poll GetSystemCompileState until not compiling or stale, THEN save.
import json

WHICH = ['NS_SuitPuff', 'NS_CycleHiss', 'NS_HatchBurst']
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



def cone_world(em, strength_expr, angle, axis_expr):
    m = module(em, PS, '/Niagara/Modules/Spawn/Velocity/AddVelocityInCone')
    hl(em, PS, m, 'Velocity Strength', strength_expr)
    fl(em, PS, m, 'Cone Angle', angle)
    hl(em, PS, m, 'Cone Axis', axis_expr)
    enum_in(em, PS, m, 'Cone Axis Coordinate Space', CS_ENUM, 'ENiagaraCoordinateSpace::World', 'World')


def build_suitpuff():
    """One shot at the backpack's Puff socket. User.Direction = the gas direction (world); User.Burst = 1 for a push-off
    (counts x1.5). No gravity, drag 3, world space (the wearer moves on)."""
    new_system('NS_SuitPuff')
    user_var('User.Direction', V3, (1.0, 0.0, 0.0))
    user_var('User.Burst', FLOAT, 0.0)
    bb = (-300, -300, -300, 300, 300, 300)
    em = 'Gas'   # 5 Puff_Light + 3 Puff (x1.5 on a push-off: 12)
    emitter(em, ['SM_FX_Puff_Light', 'SM_FX_Puff'], bounds=bb, cap=12)
    once(em, 0.6)
    b = module(em, EU, '/Niagara/Modules/Emitter/SpawnBurst_Instantaneous')
    hl(em, EU, b, 'Spawn Count', '(int)(8.0 * (1.0 + 0.5 * saturate(User.Burst)) + 0.5)')
    lifetime(em, '0.5')
    cone_world(em, 'lerp(180.0, 260.0, rand(1.0))', 25.0, 'normalize(User.Direction + float3(0.0, 0.0, 0.0001))')
    setp(em, PS, [('Particles.MeshIndex', INT, '(int)(frac((float)Particles.UniqueID / 8.0) * 8.0 + 0.5) < 5 ? 0 : 1')] + spin_spawn(120.0, 120.0))
    setp(em, PU, [('Particles.Velocity', V3, 'Particles.Velocity * max(1.0 - 3.0 * Engine.DeltaTime, 0.0)'),
                  ('Particles.MeshOrientation', QUAT, spin_q(0))])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, pw('0.2', '0.9', 0.7))])
    em = 'Lines'   # 2 Streak + 2 Streak_Ink, velocity-aligned
    emitter(em, ['SM_FX_Streak', 'SM_FX_Streak_Ink'], facing='Velocity', bounds=bb, cap=4)
    once(em, 0.6); burst(em, 4); lifetime(em, '0.15')
    cone_world(em, '400.0', 10.0, 'normalize(User.Direction + float3(0.0, 0.0, 0.0001))')
    setp(em, PS, [('Particles.MeshIndex', INT, HALF)])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, '(1.0 - 0.5 * %s).xxx' % NA)])


def hiss_streaks(em, m):
    """Mode 1: born on a shell r 60-140 round the vent, sucked in at 200 cm/s, gone within 10 cm. Mode 2: thrown out."""
    emitter(em, [m], facing='Velocity', local=True, bounds=(-200, -200, -200, 200, 200, 200), cap=6)
    rate_expr(em, '8.0 * (User.Mode > 0 ? 1.0 : 0.0)')
    lifetime(em, '0.7')
    setp(em, PS, [('Particles.ShellD', V3, 'normalize(float3(rand(2.0) - 1.0, rand(2.0) - 1.0, rand(2.0) - 1.0) + 0.001)'),
                  ('Particles.ShellR', FLOAT, 'lerp(60.0, 140.0, rand(1.0))')])
    setp(em, PS, [('Particles.Position', POS, 'User.Mode == 1 ? Particles.ShellD * Particles.ShellR : Particles.ShellD * 10.0'),
                  ('Particles.Velocity', V3, 'User.Mode == 1 ? Particles.ShellD * -200.0 : Particles.ShellD * 200.0')])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, '((User.Mode == 1 && length(Particles.Position) < 10.0) ? 0.0 : 0.8).xxx')])


def build_cyclehiss():
    """At the room's Vent_1 / Vent_2 (+X down) while cycling. User.Mode: 1 = air out (sucked into the vent), 2 = air in
    (puffs out along +X and streaks flying outward), 0 = off. Max 12 a vent."""
    new_system('NS_CycleHiss')
    user_var('User.Mode', INT, 1)
    hiss_streaks('Streaks', 'SM_FX_Streak')
    hiss_streaks('Streaks_Ink', 'SM_FX_Streak_Ink')
    em = 'Puffs'
    emitter(em, ['SM_FX_Puff_Light'], local=True, bounds=(-200, -200, -200, 200, 200, 200), cap=6)
    rate_expr(em, '6.0 * (User.Mode == 2 ? 1.0 : 0.0)')
    lifetime(em, '0.8')
    setp(em, PS, [('Particles.Velocity', V3, 'float3(120.0, rand(30.0) - 15.0, rand(30.0) - 15.0)'),
                  ('Particles.MeshOrientation', QUAT, RQUAT)])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, pw('0.3', '1.2', 0.5))])


def build_hatchburst():
    """One shot at the hatch frame's HatchPlane (+X out) when it opens: the last of the air freezing."""
    new_system('NS_HatchBurst')
    bb = (-400, -400, -400, 400, 400, 400)
    em = 'Puffs'
    emitter(em, ['SM_FX_Puff_Light'], local=True, bounds=bb, cap=10)
    once(em, 0.6); burst(em, 10); lifetime(em, '1.2')
    cone(em, 'lerp(150.0, 300.0, rand(1.0))', 40.0)
    setp(em, PS, [('Particles.MeshOrientation', QUAT, RQUAT)])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, pw('0.4', '1.4', 0.3))])
    em = 'Sparks'
    emitter(em, ['SM_FX_Spark'], facing='CameraPosition', local=True, bounds=bb, cap=12)
    once(em, 0.6); burst(em, 12); lifetime(em, '1.2')
    cone(em, 'lerp(150.0, 300.0, rand(1.0))', 40.0)
    setp(em, PS, [('Particles.MeshOrientation', QUAT, ROLLQ)])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, '(0.4 * (1.0 - %s)).xxx' % NA)])


BUILDERS = {'NS_SuitPuff': build_suitpuff, 'NS_CycleHiss': build_cyclehiss, 'NS_HatchBurst': build_hatchburst}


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
