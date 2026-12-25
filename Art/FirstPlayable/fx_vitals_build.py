# Stage 17 V5 NS_DizzyStars (Docs/Art/Brief_Stage17V5_Vitals.md section 4b): three SM_FX_DizzyStar meshes circling a
# blacked-out crewmate's head (r 18 cm, 22 cm above the attach point, 1 rev/s, each bobbing 2 cm). Lit, never emissive.
# Niagara has no headless authoring API (Docs/Gotchas.md): editor-operator runs this in the OPEN editor through the
# NiagaraToolsets bridge, after SM_FX_DizzyStar is imported (import_to_unreal.py --set Vitals):
#   python Tools/Tests/mcp_call.py script Art/FirstPlayable/fx_vitals_build.py
# then polls GetSystemCompileState until not compiling and not stale, saves, and checks with fx.DumpParticleData in the
# EDITOR world that Position moves (Tools/Tests/eva/f6e3_pdump.py pattern). Delete the asset first to rebuild it.
# kick() rewrites each emitter's last HLSL input after the stack is complete (the stale-compile trap, Gotchas 25 Dec).
# Helpers copied from fx_f6e_build.py (itself from Tools/Tests/fx/f6_fx_build.py). Written without an editor: untested.
#
# The code (gameplay-coder): attach one component to the head bone (or the HelmetSocket), local space, while the body is
# Blacked out and through woozy, on every machine; on death use DeactivateImmediate (the halo replaces it). The three
# particles live until the component is deactivated (no respawn loop), so Activate(true) on each new blackout.
import json

WHICH = ['NS_DizzyStars']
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


KICKS = []


def kick_later(em, script, mn, inp, expr):
    KICKS.append((em, script, mn, inp, expr))


def kick():
    """Rewrite each recorded HLSL input as '(expr) * 1.0': a real text change, the same value, so the stack's scripts
    are dirtied and recompiled after the whole stack exists (the fix editor-operator found by hand)."""
    for em, script, mn, inp, expr in KICKS:
        hl(em, script, mn, inp, '(%s) * 1.0' % expr)
    KICKS.clear()


def scale_set(em, expr):
    mn = setp(em, PU, [('Particles.Scale', V3, expr)])
    kick_later(em, PU, mn, 'Particles.Scale', expr)


def build_dizzystars():
    new_system('NS_DizzyStars')
    em = 'Stars'
    emitter(em, ['SM_FX_DizzyStar'], local=True, bounds=(-60, -60, -40, 60, 60, 60), cap=3)
    once(em, 100000.0)
    burst(em, 3)
    lifetime(em, '100000.0')
    # index 0, 1, 2 (no integer %), the orbit angle (1 rev/s), the bob (2 cm at 1.5 Hz, out of phase per star)
    idx = '((float)Particles.UniqueID - 3.0 * floor((float)Particles.UniqueID / 3.0))'
    ang = '(Particles.Age * 6.2832 + %s * 2.0944)' % idx
    setp(em, PS, [('Particles.Scale', V3, 'float3(1.0, 1.0, 1.0)')])
    pos = 'float3(18.0 * cos(%s), 18.0 * sin(%s), 22.0 + 2.0 * sin(Particles.Age * 9.4248 + %s * 2.0944))' % (ang, ang, idx)
    rot = 'float4(0.0, 0.0, sin(0.5 * %s), cos(0.5 * %s))' % (ang, ang)     # the star faces out of the orbit
    mn = setp(em, PU, [('Particles.Position', POS, pos), ('Particles.MeshOrientation', QUAT, rot)])
    kick_later(em, PU, mn, 'Particles.Position', pos)
    kick()


BUILDERS = {'NS_DizzyStars': build_dizzystars}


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
