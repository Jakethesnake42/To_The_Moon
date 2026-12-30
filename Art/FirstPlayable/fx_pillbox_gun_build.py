# Pillbox P2, the Rock-Buster gun's effects (Docs/Art/Pillbox_Brief.md "Effects and sounds", Docs/Pillbox_Plan.md
# section 6, Docs/RewardLoop_Plan.md section 12 "P2: the gun"). Four one-shot systems, all from meshes that are already
# imported (no new Blender meshes, no mesh import):
#
#   NS_PillboxMuzzle  the muzzle flash: one SM_Pillbox_Bolt, scale 0.4 -> 0.6 over 0.05 s, 5 cm out of the muzzle.
#                     LOCAL space: SpawnSystemAttached to the barrel's SOCKET Muzzle (+X out), so it rides the ship.
#                     1 particle. Seen from GunnerEye the muzzles sit about 41 deg off the aim line (barrels at Y +-86,
#                     muzzle 100 out), and the ring spans about 34-47 deg off it, so it never covers the gunsight
#                     (ring r 6 at 40 cm, 8.5 deg) or a rock in it; no sparks or puffs in the line of fire.
#   NS_PillboxSpark   the hit spark (the gunner's predicted spark on OnPredictedSpark, and every hit that does not
#                     bust): a camera-facing SM_FX_Spark flash 60 -> 24 cm over 0.1 s and 4 SM_FX_Spark_Orange bits
#                     flying 3-6 m/s for 0.25 s. LOCAL space, so the component scale sizes it: spawn it at the hit
#                     point with scale FMath::Clamp(DistanceM / 60, 1, 8) so a hit at 450 m still shows (4.5 m flash,
#                     about 0.6 deg). 5 particles.
#   NS_PillboxJunkPop galley junk busting in foil confetti: 14 foil shards (70 % SM_FX_Shard_Regolith, 30 %
#                     SM_FX_Shard_Chrome, 6 cm) flying out 2.5-5 m/s with drag 1.5 and a tumble, 0.9-1.3 s, shrinking
#                     away over the last 0.3 s, plus one SM_FX_Spark flash. LOCAL space, spawned at the junk with the
#                     field's DrawScale like NS_RockShatter. 15 particles.
#   NS_PillboxSteam   overheat steam into the cabin: 3 puffs of 4 (at 0, 0.2, 0.4 s) of white SM_FX_Puff_Foam (80 %) and
#                     SM_FX_Puff_Light (20 %) leaving the vent along +X (down into the cabin) at 1.6-2.4 m/s with a
#                     40 cm/s spread, drag 2.5, a 30 cm/s^2 rise (local -X is world up), growing 6 -> 32 cm, shrinking
#                     over the last 0.3 s, life 1.0-1.4 s. LOCAL space: SpawnSystemAttached to the collar's SOCKET
#                     SteamVent, with SFX_PillboxHiss. 12 particles.
#
# Rock busts and splits reuse NS_RockShatter (AAsteroidFieldActor::PlayShatter): User.Chunks 12 for a bust, 4 for a chip
# (the existing BounceChunks), and 6 is a fair choice for a medium splitting into two smalls (the two new rocks carry
# on from there). Every system here is CPU, one burst, Once, fixed bounds, no lights, no shadows, no collision: cheap
# enough for many busts in one field.
#
# Lit, never emissive except the glow meshes (SM_Pillbox_Bolt, SM_FX_Spark*) that carry MI_Palette_Lamp already.
#
# Niagara has no headless authoring API (Docs/Gotchas.md "Niagara authoring"): editor-operator runs this in the OPEN
# editor through the NiagaraToolsets bridge:
#   python Tools/Tests/mcp_call.py script Art/FirstPlayable/fx_pillbox_gun_build.py
# then polls GetSystemCompileState for each system until not compiling and not stale, saves, and checks with
# fx.DumpParticleData in the EDITOR world that Position and Scale move (the stale-stack trap, Gotchas 25 Dec 2026).
# Delete an asset first to rebuild it; set WHICH to build a subset. Helpers follow fx_pillbox_puff_build.py.
# Written without an editor: untested.
import json

WHICH = ['NS_PillboxMuzzle', 'NS_PillboxSpark', 'NS_PillboxJunkPop', 'NS_PillboxSteam']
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
RDIR = 'normalize(float3(rand(2.0) - 1.0, rand(2.0) - 1.0, rand(2.0) - 1.0) + 0.001)'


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


def emitter(name, meshes, bursts, life, loop_s, bounds, facing='Default'):
    """A CPU, local-space, one-shot mesh emitter. bursts = [(count, time s)]; life = an HLSL lifetime expression."""
    T('AddEmitter', {'system': SYS, 'templateEmitter': {'refPath': '/Niagara/DefaultAssets/Templates/Emitters/Minimal.Minimal'},
                     'emitterName': name})
    T('RemoveRenderer', {'rendererToRemove': ref(name, ri=0)})
    r = T('AddRenderer', {'newRendererLocation': ref(name),
                          'rendererClass': {'refPath': '/Script/Niagara.NiagaraMeshRendererProperties'}})
    rd = {'Meshes': [{'mesh': mesh(m)} for m in meshes], 'FacingMode': facing, 'bOverrideMaterials': False,
          'bCastShadows': False}
    T('SetRendererData', {'renderer': ref(name, ri=r['rendererIndex']), 'rendererData': {'propertyValues': json.dumps(rd)}})
    b = bounds
    cap = sum(c for c, _t in bursts)
    ed = {'bLocalSpace': True, 'bDeterminism': False, 'SimTarget': 'CPUSim', 'CalculateBoundsMode': 'Fixed',
          'FixedBounds': {'min': {'x': b[0], 'y': b[1], 'z': b[2]}, 'max': {'x': b[3], 'y': b[4], 'z': b[5]}, 'isValid': True},
          'AllocationMode': 'ManualEstimate', 'PreAllocationCount': cap}
    T('SetEmitterData', {'emitter': ref(name), 'emitterData': {'propertyValues': json.dumps(ed)}})
    enum_in(name, EU, 'EmitterState', 'Life Cycle Mode',
            '/Niagara/Enums/ENiagaraEmitterLifeCycleMode.ENiagaraEmitterLifeCycleMode', 'ENiagaraEmitterLifeCycleMode::NewEnumerator1', 'Self')
    enum_in(name, EU, 'EmitterState', 'Loop Behavior', '/Niagara/Enums/ENiagara_EmitterStateOptions.ENiagara_EmitterStateOptions',
            'ENiagara_EmitterStateOptions::NewEnumerator1', 'Once')
    fl(name, EU, 'EmitterState', 'Loop Duration', loop_s)
    LOOPS.append((name, loop_s))
    for count, t in bursts:
        bm = module(name, EU, '/Niagara/Modules/Emitter/SpawnBurst_Instantaneous')
        in_(name, EU, bm, 'Spawn Count', count)
        if t > 0.0:
            fl(name, EU, bm, 'Spawn Time', t)
    hl(name, PS, 'InitializeParticle', 'Lifetime', life)


KICKS = []
LOOPS = []     # (emitter, loop s): re-set in kick(); an HLSL kick alone left NS_PillboxMuzzle never spawning


def setp(em, script, entries):
    """A Set Parameters module with one HLSL expression per entry; every expression is re-kicked at the end."""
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
        KICKS.append((em, script, mn, n, e))
    return mn


def kick():
    """Rewrite each recorded HLSL input as '(expr) * 1.0' once the stack is complete (the stale-compile trap)."""
    for em, script, mn, inp, expr in KICKS:
        hl(em, script, mn, inp, '(%s) * 1.0' % expr)
    KICKS.clear()
    # The emitter scripts go stale too (editor-operator, 30 Dec 2026): NS_PillboxMuzzle and NS_PillboxJunkPop compiled
    # 'UpToDate' but never spawned until EmitterState was touched. Nudge each Loop Duration and set it back.
    for em, loop_s in LOOPS:
        fl(em, EU, 'EmitterState', 'Loop Duration', loop_s + 0.01)
        fl(em, EU, 'EmitterState', 'Loop Duration', loop_s)
    LOOPS.clear()


def solve(em):
    module(em, PU, '/Niagara/Modules/Solvers/SolveForcesAndVelocity')


def drag(em, k):
    setp(em, PU, [('Particles.Velocity', V3, 'Particles.Velocity * max(1.0 - %f * Engine.DeltaTime, 0.0)' % k)])


def shrink_tail(s, tail):
    """A scale expression s (HLSL float) that shrinks to 0 over the last `tail` share of the life."""
    return '((%s) * saturate((1.0 - %s) / %f)).xxx' % (s, NA, tail)


def spin(em, lo, hi):
    """A random tumble: axis and rate at spawn, the orientation from the age each update."""
    setp(em, PS, [('Particles.SpinAxis', V3, RDIR), ('Particles.SpinRate', FLOAT, 'radians(lerp(%f, %f, rand(1.0)))' % (lo, hi))])
    setp(em, PU, [('Particles.MeshOrientation', QUAT,
                   'normalize(float4(Particles.SpinAxis * sin(0.5 * Particles.SpinRate * Particles.Age), '
                   'cos(0.5 * Particles.SpinRate * Particles.Age)))')])


# ------------------------------------------------------------------------------------------------ the systems

def build_muzzle():
    new_system('NS_PillboxMuzzle')
    em = 'Ring'     # the zap ring, +X out of the muzzle (local space: the socket's frame)
    emitter(em, ['SM_Pillbox_Bolt'], [(1, 0.0)], '0.05', 0.2, (-120, -40, -40, 40, 40, 40))
    setp(em, PS, [('Particles.Position', POS, 'Particles.Position + float3(5.0, 0.0, 0.0)')])
    setp(em, PU, [('Particles.Scale', V3, '(lerp(0.4, 0.6, %s)).xxx' % NA)])


def build_spark():
    new_system('NS_PillboxSpark')
    bb = (-250, -250, -250, 250, 250, 250)
    em = 'Flash'    # SM_FX_Spark is 3 cm across: 60 cm -> 24 cm, facing the camera
    emitter(em, ['SM_FX_Spark'], [(1, 0.0)], '0.1', 0.4, bb, facing='CameraPosition')
    setp(em, PU, [('Particles.Scale', V3, '(lerp(20.0, 8.0, %s)).xxx' % NA)])
    em = 'Bits'     # 4 orange bits, 9 cm, flying out 3-6 m/s
    emitter(em, ['SM_FX_Spark_Orange'], [(4, 0.0)], 'lerp(0.2, 0.3, rand(1.0))', 0.4, bb, facing='CameraPosition')
    setp(em, PS, [('Particles.Velocity', V3, RDIR + ' * lerp(300.0, 600.0, rand(1.0))')])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, '(3.0 * (1.0 - %s)).xxx' % NA)])


def build_junkpop():
    new_system('NS_PillboxJunkPop')
    bb = (-700, -700, -700, 700, 700, 700)
    em = 'Foil'     # 14 shards (4 cm a side, here 6 cm): 70 % dull Regolith foil, 30 % chrome glints
    emitter(em, ['SM_FX_Shard_Regolith', 'SM_FX_Shard_Chrome'], [(14, 0.0)], 'lerp(0.9, 1.3, rand(1.0))', 1.6, bb)
    setp(em, PS, [('Particles.MeshIndex', INT, 'rand(1.0) < 0.3 ? 1 : 0'),
                  ('Particles.Velocity', V3, RDIR + ' * lerp(250.0, 500.0, rand(1.0))')])
    spin(em, 180.0, 540.0)
    drag(em, 1.5)
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, shrink_tail('1.5', 0.25))])
    em = 'Flash'
    emitter(em, ['SM_FX_Spark'], [(1, 0.0)], '0.08', 0.3, bb, facing='CameraPosition')
    setp(em, PU, [('Particles.Scale', V3, '(16.0 * (1.0 - %s)).xxx' % NA)])


def build_steam():
    new_system('NS_PillboxSteam')
    em = 'Puffs'    # +X = down into the cabin (SOCKET SteamVent); local -X = world up
    emitter(em, ['SM_FX_Puff_Foam', 'SM_FX_Puff_Light'], [(4, 0.0), (4, 0.2), (4, 0.4)], 'lerp(1.0, 1.4, rand(1.0))', 2.0,
            (-150, -180, -180, 280, 180, 180))
    setp(em, PS, [('Particles.MeshIndex', INT, 'rand(1.0) < 0.2 ? 1 : 0'),
                  ('Particles.SteamA', FLOAT, '6.28318531 * rand(1.0)')])
    setp(em, PS, [('Particles.Velocity', V3, 'float3(lerp(160.0, 240.0, rand(1.0)), cos(Particles.SteamA) * 40.0, '
                                             'sin(Particles.SteamA) * 40.0)')])
    spin(em, 40.0, 120.0)
    drag(em, 2.5)
    setp(em, PU, [('Particles.Velocity', V3, 'Particles.Velocity + float3(-30.0 * Engine.DeltaTime, 0.0, 0.0)')])
    solve(em)
    # SM_FX_Puff_Foam is 20 cm across: 6 cm -> 32 cm by 60 % of the life, then shrinking over the last 0.3
    setp(em, PU, [('Particles.Scale', V3, shrink_tail('lerp(0.3, 1.6, saturate(%s / 0.6))' % NA, 0.3))])


BUILDERS = {'NS_PillboxMuzzle': build_muzzle, 'NS_PillboxSpark': build_spark, 'NS_PillboxJunkPop': build_junkpop,
            'NS_PillboxSteam': build_steam}


def run():
    res = {}
    for w in WHICH:
        try:
            BUILDERS[w]()
            kick()
            res[w] = 'ok'
        except Exception as e:
            KICKS.clear()
            LOOPS.clear()
            res[w] = 'ERR ' + str(e)[:1500]
            break
    return res
