# Pillbox Review 2 section 3 (Docs/Art/Pillbox_Brief.md): NS_PillboxFitPuff, the puff when the Rock-Buster is fitted
# or removed. One burst round the ceiling hatch: 20 Regolith dust puffs (SM_FX_Puff_Regolith, 15 cm at spawn growing to
# 50 cm) and 6 chrome clatter chips (SM_FX_Shard_Chrome at 3 cm), spawned on a ring r 45 cm, 60-120 cm/s down and
# outward, drag 2, life 0.9 s. Lit, never emissive. World space, +Z up: the code spawns it once at the collar's
# SOCKET_LadderTop (the ceiling hatch centre, HF 342), scale 1, with SFX_FitOutClatter (replacing the two
# NS_FitOutPuff calls at scale 1.5 in APillboxTurret).
#
# The brief's "opacity 0.85 fading to 0 over the last 0.5 s" needs a translucent material: the kit's particle meshes
# are opaque MI_Palette, so here the puffs shrink away over the last 0.5 s instead (as NS_FitOutPuff does). For a real
# fade, a translucent dust material that reads Particles.Color alpha is needed (an editor-made material; say if wanted).
#
# Niagara has no headless authoring API (Docs/Gotchas.md "Niagara authoring"): editor-operator runs this in the OPEN
# editor through the NiagaraToolsets bridge, after --set PillboxR2 has imported the two meshes:
#   python Tools/Tests/mcp_call.py script Art/FirstPlayable/fx_pillbox_puff_build.py
# then polls GetSystemCompileState until not compiling and not stale, saves, and checks with fx.DumpParticleData in the
# EDITOR world that Position moves. Delete the asset first to rebuild it. Helpers copied from fx_reward_r2_build.py.
# Written without an editor: untested.
import json

WHICH = ['NS_PillboxFitPuff']
NS = 'NiagaraToolsets.NiagaraToolset_System.'
DIR = '/Game/Art/FirstPlayable/FX'
MESH = '/Game/Art/FirstPlayable/Meshes/'
FLOAT = '/Script/Niagara.NiagaraFloat'
INT = '/Script/Niagara.NiagaraInt32'
V3 = '/Script/CoreUObject.Vector3f'
POS = '/Script/Niagara.NiagaraPosition'
QUAT = '/Script/CoreUObject.Quat4f'
HLSL = '/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression'
ENUMV = '/Script/NiagaraEditor.NiagaraExt_StackInputData_Enum'
PS, PU, EU = 'ParticleSpawnScript', 'ParticleUpdateScript', 'EmitterUpdateScript'
NA = 'Particles.NormalizedAge'
SYS = {'refPath': ''}
RQUAT = 'normalize(float4(rand(2.0) - 1.0, rand(2.0) - 1.0, rand(2.0) - 1.0, rand(2.0) - 1.0))'
BOUNDS = (-220, -220, -360, 220, 220, 80)      # ring 45 + about 60 of travel + the 50 cm puff; chips fall under gravity

# the brief's numbers (cm, s)
RING_R = 45.0
SPEED = (60.0, 120.0)
DRAG = 2.0
LIFE = 0.9
FADE = 0.5 / LIFE                               # the last 0.5 s, as a fraction of the life
PUFF_S0, PUFF_S1 = 0.75, 2.5                    # SM_FX_Puff_Regolith is 20 cm across: 15 cm -> 50 cm
CHIP_S = 0.75                                   # SM_FX_Shard_Chrome is 4 cm a side: 3 cm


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


def setv(em, script, module, inp, struct, value):
    T('SetStackInputData', {'stackInputRef': ref(em, script, module, [inp]),
                            'inputData': {'struct': {'refPath': struct}, 'value': value}})


def hl(em, script, module, inp, expr):
    setv(em, script, module, inp, HLSL, {'hlslExpression': expr})


def fl(em, script, module, inp, v):
    setv(em, script, module, inp, FLOAT, {'value': v})


def in_(em, script, module, inp, v):
    setv(em, script, module, inp, INT, {'value': v})


def enum_in(em, script, module, inp, enum, name, disp):
    setv(em, script, module, inp, ENUMV, {'enum': {'refPath': enum}, 'enumName': name, 'displayName': disp})


def module(em, script, path):
    n = path.split('/')[-1]
    return T('AddModule', {'moduleLocationRef': ref(em, script), 'moduleAsset': {'refPath': path + '.' + n}})['moduleName']


def emitter(name, meshes, cap):
    T('AddEmitter', {'system': SYS, 'templateEmitter': {'refPath': '/Niagara/DefaultAssets/Templates/Emitters/Minimal.Minimal'},
                     'emitterName': name})
    T('RemoveRenderer', {'rendererToRemove': ref(name, ri=0)})
    r = T('AddRenderer', {'newRendererLocation': ref(name),
                          'rendererClass': {'refPath': '/Script/Niagara.NiagaraMeshRendererProperties'}})
    rd = {'Meshes': [{'mesh': mesh(m)} for m in meshes], 'FacingMode': 'Default', 'bOverrideMaterials': False,
          'bCastShadows': False}
    T('SetRendererData', {'renderer': ref(name, ri=r['rendererIndex']), 'rendererData': {'propertyValues': json.dumps(rd)}})
    b = BOUNDS
    ed = {'bLocalSpace': False, 'bDeterminism': False, 'SimTarget': 'CPUSim', 'CalculateBoundsMode': 'Fixed',
          'FixedBounds': {'min': {'x': b[0], 'y': b[1], 'z': b[2]}, 'max': {'x': b[3], 'y': b[4], 'z': b[5]}, 'isValid': True},
          'AllocationMode': 'ManualEstimate', 'PreAllocationCount': cap}
    T('SetEmitterData', {'emitter': ref(name), 'emitterData': {'propertyValues': json.dumps(ed)}})
    enum_in(name, EU, 'EmitterState', 'Life Cycle Mode',
            '/Niagara/Enums/ENiagaraEmitterLifeCycleMode.ENiagaraEmitterLifeCycleMode', 'ENiagaraEmitterLifeCycleMode::NewEnumerator1', 'Self')
    enum_in(name, EU, 'EmitterState', 'Loop Behavior', '/Niagara/Enums/ENiagara_EmitterStateOptions.ENiagara_EmitterStateOptions',
            'ENiagara_EmitterStateOptions::NewEnumerator1', 'Once')
    fl(name, EU, 'EmitterState', 'Loop Duration', LIFE + 0.3)
    bm = module(name, EU, '/Niagara/Modules/Emitter/SpawnBurst_Instantaneous')
    in_(name, EU, bm, 'Spawn Count', cap)
    hl(name, PS, 'InitializeParticle', 'Lifetime', '%f' % LIFE)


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


KICKS = []


def kick_later(em, script, mn, inp, expr):
    KICKS.append((em, script, mn, inp, expr))


def kick():
    """Rewrite each recorded HLSL input as '(expr) * 1.0' once the stack is complete (the stale-compile trap)."""
    for em, script, mn, inp, expr in KICKS:
        hl(em, script, mn, inp, '(%s) * 1.0' % expr)
    KICKS.clear()


def ring_spawn(em, down):
    """Spawn on the ring r 45 round the hatch, moving out and down (down = the downward share before normalizing)."""
    setp(em, PS, [('Particles.RingAng', FLOAT, 'rand(6.2831853)')])
    vel = ('normalize(float3(cos(Particles.RingAng), sin(Particles.RingAng), 0.0) + float3(0.0, 0.0, -%f)) * '
           'lerp(%f, %f, rand(1.0))' % (down, SPEED[0], SPEED[1]))
    mn = setp(em, PS, [('Particles.Position', POS, 'Particles.Position + float3(cos(Particles.RingAng), sin(Particles.RingAng), 0.0) * %f' % RING_R),
                       ('Particles.Velocity', V3, vel),
                       ('Particles.MeshOrientation', QUAT, RQUAT)])
    kick_later(em, PS, mn, 'Particles.Velocity', vel)


def drag(em):
    expr = 'Particles.Velocity * max(1.0 - %f * Engine.DeltaTime, 0.0)' % DRAG
    mn = setp(em, PU, [('Particles.Velocity', V3, expr)])
    kick_later(em, PU, mn, 'Particles.Velocity', expr)


def scale(em, expr):
    mn = setp(em, PU, [('Particles.Scale', V3, expr)])
    kick_later(em, PU, mn, 'Particles.Scale', expr)


def build_puff():
    new_system('NS_PillboxFitPuff')
    # 20 dust puffs: out and down (about 50 deg below level), growing 15 -> 50 cm, shrinking away over the last 0.5 s
    em = 'Puff'
    emitter(em, ['SM_FX_Puff_Regolith'], 20)
    ring_spawn(em, 1.2)
    drag(em)
    module(em, PU, '/Niagara/Modules/Solvers/SolveForcesAndVelocity')
    fade = 'saturate((1.0 - %s) / %f)' % (NA, FADE)
    scale(em, '(lerp(%f, %f, saturate(%s / %f)) * %s).xxx' % (PUFF_S0, PUFF_S1, NA, 1.0 - FADE, fade))
    # 6 chrome chips: flatter and faster out, falling under gravity, random orientation, gone at the end of their life
    em = 'Chips'
    emitter(em, ['SM_FX_Shard_Chrome'], 6)
    ring_spawn(em, 0.6)
    drag(em)
    module(em, PU, '/Niagara/Modules/Update/Forces/GravityForce')
    module(em, PU, '/Niagara/Modules/Solvers/SolveForcesAndVelocity')
    scale(em, '(%f * saturate((1.0 - %s) / 0.15)).xxx' % (CHIP_S, NA))
    kick()


BUILDERS = {'NS_PillboxFitPuff': build_puff}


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
