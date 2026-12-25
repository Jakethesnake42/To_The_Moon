# F6e-3 Niagara systems for the Gibby Jets (Docs/Art/Brief_F6e_GibbyJets.md section 4): NS_GibbyJet (steady stream, and
# the sputter look with User.Thin = 1) and NS_GibbyJetCutOut (one shot at Jet_Down_L / Jet_Down_R on unclip).
# Niagara has no headless Python authoring API (Docs/Gotchas.md "Niagara authoring"): editor-operator runs this in the
# open editor through the NiagaraToolsets bridge, like Tools/Tests/fx/f6_fx_build.py (the helpers are copied from it):
#   python Tools/Tests/mcp_call.py script Art/FirstPlayable/fx_f6e_build.py
# then polls GetSystemCompileState until not compiling and not stale, THEN saves (Gotchas). Delete an asset first to
# rebuild it. Written by pipeline-artist without an editor: untested until editor-operator runs it.
import json

WHICH = ['NS_GibbyJet', 'NS_GibbyJetCutOut']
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


def build_gibbyjet():
    """One component per nozzle socket (+X = the gas direction), active while its pair's bit is set. Activation fires a
    3-puff onset burst; the steady stream is 18/s, 80 % SM_FX_Puff_Light / 20 % SM_FX_Puff, 240 cm/s along +X in a 10 deg
    cone, drag 4, scale 0.08 -> 0.35 -> 0, spin 90 deg/s, life 0.25 s (about 6 alive). User.Thin = 1 (the sputter): no
    stream; each on-pulse (the code re-activates the component) bursts 2 light puffs at 0.2 and 1 slate at 0.25, life
    0.2 s. World space, so the plume stays behind a moving wearer. Lit, never emissive."""
    new_system('NS_GibbyJet')
    user_var('User.Thin', FLOAT, 0.0)
    bb = (-150, -150, -150, 150, 150, 150)
    em = 'Gas'
    emitter(em, ['SM_FX_Puff_Light', 'SM_FX_Puff'], bounds=bb, cap=8)
    fl(em, EU, 'EmitterState', 'Loop Duration', 1000.0)          # one onset burst per activation, not per loop
    rate_expr(em, '18.0 * (1.0 - saturate(User.Thin))')
    burst(em, 3)
    lifetime(em, 'User.Thin > 0.5 ? 0.2 : 0.25')
    cone(em, 'lerp(220.0, 260.0, rand(1.0))', 10.0)
    setp(em, PS, [('Particles.MeshIndex', INT,
                   'User.Thin > 0.5 ? ((float)Particles.UniqueID - 3.0 * floor((float)Particles.UniqueID / 3.0) > 1.5 ? 1 : 0)'
                   ' : (rand(1.0) < 0.8 ? 0 : 1)')] + spin_spawn(90.0, 90.0))
    setp(em, PU, [('Particles.Velocity', V3, 'Particles.Velocity * max(1.0 - 4.0 * Engine.DeltaTime, 0.0)'),
                  ('Particles.MeshOrientation', QUAT, spin_q(0))])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, 'User.Thin > 0.5 ? (Particles.MeshIndex == 1 ? 0.25 : 0.2).xxx * (1.0 - %s) : %s'
                   % (NA, pw('0.08', '0.35', 0.6)))])


def build_gibbyjet_cutout():
    """One shot at each Jet_Down socket when the jets cut out on unclip: a cough of 4 slate puffs (150 cm/s, scale 0.3),
    then a wisp of 6 small slate puffs (scale 0.15) drifting at 30 cm/s with a slow curl, spin 40 deg/s, fading over
    1.5 s. Cap 10. World space."""
    new_system('NS_GibbyJetCutOut')
    bb = (-200, -200, -200, 200, 200, 200)
    em = 'Cough'
    emitter(em, ['SM_FX_Puff'], bounds=bb, cap=4)
    once(em, 0.6); burst(em, 4); lifetime(em, '0.5')
    cone(em, 'lerp(130.0, 170.0, rand(1.0))', 25.0)
    setp(em, PS, [('Particles.MeshOrientation', QUAT, RQUAT)])
    setp(em, PU, [('Particles.Velocity', V3, 'Particles.Velocity * max(1.0 - 3.0 * Engine.DeltaTime, 0.0)')])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, pw('0.15', '0.3', 0.3))])
    em = 'Wisp'
    emitter(em, ['SM_FX_Puff'], bounds=bb, cap=6)
    once(em, 2.0)
    b = module(em, EU, '/Niagara/Modules/Emitter/SpawnBurst_Instantaneous')
    in_(em, EU, b, 'Spawn Count', 6)
    fl(em, EU, b, 'Spawn Time', 0.15)
    lifetime(em, '1.5')
    cone(em, 'lerp(25.0, 35.0, rand(1.0))', 30.0)
    setp(em, PS, [('Particles.CurlPhase', FLOAT, 'rand(6.2832)')] + spin_spawn(40.0, 40.0))
    setp(em, PU, [('Particles.Velocity', V3, 'Particles.Velocity + float3(0.0, sin(Particles.Age * 3.0 + Particles.CurlPhase), '
                   'cos(Particles.Age * 3.0 + Particles.CurlPhase)) * 20.0 * Engine.DeltaTime'),
                  ('Particles.MeshOrientation', QUAT, spin_q(0))])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, '(0.15 * (1.0 - %s)).xxx' % NA)])


BUILDERS = {'NS_GibbyJet': build_gibbyjet, 'NS_GibbyJetCutOut': build_gibbyjet_cutout}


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
