# F6b Niagara systems (Art/FirstPlayable/README.md "EVA jobs" > Niagara systems): NS_MalletClang, NS_RivetSparks,
# NS_RivetDone, NS_JunkPeel, NS_PryCreak, NS_LeakOut. The job point spawns them at its location turned to its +X (out of the
# hull), no user parameters: local-space cones round +X. Run: python Tools/Tests/mcp_call.py script Tools/Tests/fx/f6b_fx_build.py
# (helpers copied from f6_fx_build.py; delete an asset first to rebuild it), poll GetSystemCompileState, then save.
import json

WHICH = ['NS_MalletClang', 'NS_RivetSparks', 'NS_RivetDone', 'NS_JunkPeel', 'NS_PryCreak', 'NS_LeakOut']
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


def chips(em, meshes, n, speed, angle, life, scale, cap, bb):
    """n mesh chips out of the surface (+X local) in a cone, spinning 360 deg/s, shrinking over the last 30 %."""
    emitter(em, meshes, local=True, bounds=bb, cap=cap)
    once(em, 1.0); burst(em, n); lifetime(em, life)
    cone(em, speed, angle)
    idx = HALF if len(meshes) == 2 else '(int)(rand(%d.0) - 0.001)' % len(meshes) if len(meshes) > 2 else '0'
    setp(em, PS, [('Particles.MeshIndex', INT, idx)] + spin_spawn(300.0, 420.0))
    setp(em, PU, [('Particles.MeshOrientation', QUAT, spin_q(0))])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, '(%s * saturate((1.0 - %s) / 0.3)).xxx' % (scale, NA))])


def ring(em, n, speed, life, s0, s1, cap, bb):
    """Puffs flat on the surface (the local YZ plane), out from the centre."""
    emitter(em, ['SM_FX_Puff_Light'], local=True, bounds=bb, cap=cap)
    once(em, 0.6); burst(em, n); lifetime(em, life)
    setp(em, PS, [('Particles.RingA', FLOAT, 'rand(6.2832)')])
    setp(em, PS, [('Particles.Velocity', V3, 'float3(5.0, cos(Particles.RingA), sin(Particles.RingA)) * %s' % speed),
                  ('Particles.MeshOrientation', QUAT, RQUAT)])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, pw(s0, s1, 0.5))])


def star(em, scale, life, cap, bb):
    emitter(em, ['SM_FX_Spark'], facing='CameraPosition', local=True, bounds=bb, cap=cap)
    once(em, 0.6); burst(em, 1); lifetime(em, life)
    setp(em, PS, [('Particles.MeshOrientation', QUAT, ROLLQ), ('Particles.Position', POS, 'float3(3.0, 0.0, 0.0)')])
    setp(em, PU, [('Particles.Scale', V3, '(%s).xxx' % scale)])


def build_malletclang():
    """Each mallet hit: Chips (3 cream + 3 slate shards), Ring (4 puffs flat on the hull), Star (one spark). Cap 11."""
    new_system('NS_MalletClang')
    bb = (-200, -200, -200, 200, 200, 200)
    chips('Chips', ['SM_FX_Shard', 'SM_FX_Shard_Slate'], 6, 'lerp(60.0, 140.0, rand(1.0))', 60.0, '0.8', '1.0', 6, bb)
    ring('Ring', 4, '50.0', '0.4', '0.3', '0.9', 4, bb)
    star('Star', '2.5', '0.06', 1, bb)


def build_rivetsparks():
    """Each rivet: Sparks (10, 120-260 cm/s in a 90 deg cone out of the plate, 0.4 s, scale 1.2 to 0), Pop (one big spark
    and 2 puffs). Cap 13."""
    new_system('NS_RivetSparks')
    bb = (-200, -200, -200, 200, 200, 200)
    emitter('Sparks', ['SM_FX_Spark', 'SM_FX_Spark_Orange'], facing='CameraPosition', local=True, bounds=bb, cap=10)
    once('Sparks', 0.6); burst('Sparks', 10); lifetime('Sparks', '0.4')
    cone('Sparks', 'lerp(120.0, 260.0, rand(1.0))', 45.0)
    setp('Sparks', PS, [('Particles.MeshIndex', INT, HALF), ('Particles.MeshOrientation', QUAT, ROLLQ)])
    solve('Sparks')
    setp('Sparks', PU, [('Particles.Scale', V3, '(1.2 * (1.0 - %s)).xxx' % NA)])
    star('Pop', '3.0', '0.08', 1, bb)
    emitter('PopPuff', ['SM_FX_Puff'], local=True, bounds=bb, cap=2)
    once('PopPuff', 0.6); burst('PopPuff', 2); lifetime('PopPuff', '0.5')
    cone('PopPuff', '40.0', 60.0)
    setp('PopPuff', PS, [('Particles.MeshOrientation', QUAT, RQUAT)])
    solve('PopPuff')
    setp('PopPuff', PU, [('Particles.Scale', V3, pw('0.3', '0.8', 0.4))])


def build_rivetdone():
    """At Fixed (riveted): 10 puffs round the plate's edge (r 50) flying out at 80 cm/s, 0.5 s; 8 sparks. Cap 18."""
    new_system('NS_RivetDone')
    bb = (-250, -250, -250, 250, 250, 250)
    em = 'Puffs'
    emitter(em, ['SM_FX_Puff_Light'], local=True, bounds=bb, cap=10)
    once(em, 0.6); burst(em, 10); lifetime(em, '0.5')
    setp(em, PS, [('Particles.RingA', FLOAT, 'rand(6.2832)')])
    setp(em, PS, [('Particles.Position', POS, 'float3(4.0, cos(Particles.RingA), sin(Particles.RingA)) * float3(1.0, 50.0, 50.0)'),
                  ('Particles.Velocity', V3, 'float3(10.0, cos(Particles.RingA), sin(Particles.RingA)) * 80.0'),
                  ('Particles.MeshOrientation', QUAT, RQUAT)])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, pw('0.5', '1.5', 0.5))])
    em = 'Sparks'
    emitter(em, ['SM_FX_Spark', 'SM_FX_Spark_Orange'], facing='CameraPosition', local=True, bounds=bb, cap=8)
    once(em, 0.6); burst(em, 8); lifetime(em, '0.4')
    cone(em, 'lerp(100.0, 220.0, rand(1.0))', 60.0)
    setp(em, PS, [('Particles.MeshIndex', INT, HALF), ('Particles.MeshOrientation', QUAT, ROLLQ)])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, '(1.0 - %s).xxx' % NA)])


def build_junkpeel():
    """Third stroke on a junk piece (the piece's own tumble is physics-netcode's cosmetic tumbler): 6 flakes in the three
    junk colours, 60 cm/s out of the glass, 1 s. Cap 6."""
    new_system('NS_JunkPeel')
    bb = (-200, -200, -200, 200, 200, 200)
    chips('Flakes', ['SM_FX_Shard_Teal', 'SM_FX_Shard_Walnut', 'SM_FX_Shard_Regolith'], 6, 'lerp(40.0, 80.0, rand(1.0))',
          70.0, '1.0', '0.8', 6, bb)


def build_prycreak():
    """Looping on the pod tip while it is pried: 2/s slate shards and 1/s puffs, world space. Max 4."""
    new_system('NS_PryCreak')
    bb = (-300, -300, -300, 300, 300, 300)
    em = 'Shards'
    emitter(em, ['SM_FX_Shard_Slate'], bounds=bb, cap=3)
    rate_expr(em, '2.0'); lifetime(em, '0.9')
    setp(em, PS, [('Particles.Velocity', V3, 'normalize(float3(rand(2.0) - 1.0, rand(2.0) - 1.0, rand(2.0) - 1.0) + 0.001) * 50.0')]
         + spin_spawn(200.0, 400.0))
    setp(em, PU, [('Particles.MeshOrientation', QUAT, spin_q(0))])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, '(0.9 * saturate((1.0 - %s) / 0.3)).xxx' % NA)])
    em = 'Puff'
    emitter(em, ['SM_FX_Puff'], bounds=bb, cap=1)
    rate_expr(em, '1.0'); lifetime(em, '0.8')
    setp(em, PS, [('Particles.Velocity', V3, 'normalize(float3(rand(2.0) - 1.0, rand(2.0) - 1.0, rand(2.0) - 1.0) + 0.001) * 25.0'),
                  ('Particles.MeshOrientation', QUAT, RQUAT)])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, pw('0.3', '0.9', 0.4))])


def build_leakout():
    """A plate blown off a holed zone: a burst of air out of the hull (+X) with streaks and a few sparks of frost. Cap 16."""
    new_system('NS_LeakOut')
    bb = (-400, -400, -400, 400, 400, 400)
    em = 'Puffs'
    emitter(em, ['SM_FX_Puff_Light'], local=True, bounds=bb, cap=8)
    once(em, 0.6); burst(em, 8); lifetime(em, '0.9')
    cone(em, 'lerp(180.0, 320.0, rand(1.0))', 30.0)
    setp(em, PS, [('Particles.MeshOrientation', QUAT, RQUAT)])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, pw('0.3', '1.3', 0.4))])
    em = 'Streaks'
    emitter(em, ['SM_FX_Streak', 'SM_FX_Streak_Ink'], facing='Velocity', local=True, bounds=bb, cap=8)
    once(em, 0.6); burst(em, 8); lifetime(em, '0.3')
    cone(em, '450.0', 20.0)
    setp(em, PS, [('Particles.MeshIndex', INT, HALF)])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, '(1.0 - 0.5 * %s).xxx' % NA)])


BUILDERS = {'NS_MalletClang': build_malletclang, 'NS_RivetSparks': build_rivetsparks, 'NS_RivetDone': build_rivetdone,
            'NS_JunkPeel': build_junkpeel, 'NS_PryCreak': build_prycreak, 'NS_LeakOut': build_leakout}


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
