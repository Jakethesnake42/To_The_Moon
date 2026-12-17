# F3 round 3: Niagara part of round 2 fix 5 (Docs/Art/DamageZones_Brief.md "F3 round 2"), NS_Sparks only.
# Paste as the ProgrammaticToolset.execute_tool_script script; then poll GetSystemCompileState until it is not
# compiling or stale, then save (Docs/Gotchas.md).
# Sparks: one emitter with a two-mesh renderer (0 = SM_FX_Spark white, 1 = SM_FX_Spark_Orange). The burst stays
# 10-16; MeshIndex alternates by Particles.UniqueID, so each burst is split floor/ceil = 5-8 white and 5-8 orange
# (50/50, was rand < 0.3 orange). Integer % fails the VM compile ("not an allowed operation on ES 2"): use frac. Mesh scale 1 -> 2. Flash scale 4 -> 5. Loop rates and the 32 cap unchanged.
import json
NS = 'NiagaraToolsets.NiagaraToolset_System.'
HLSL = '/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression'
NA = 'Particles.NormalizedAge'
SYS = {'refPath': '/Game/Art/FirstPlayable/FX/NS_Sparks.NS_Sparks'}


def T(n, d):
    return execute_tool(NS + n, json.dumps(d))['returnValue']


def ref(em, script='', module='', inputs=None):
    return {'system': SYS, 'emitterName': em, 'scriptName': script, 'moduleName': module,
            'rendererIndex': -1, 'inputNameStack': inputs or []}


def hl(em, script, module, inp, expr):
    T('SetStackInputData', {'stackInputRef': ref(em, script, module, [inp]),
                            'inputData': {'struct': {'refPath': HLSL}, 'value': {'hlslExpression': expr}}})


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


def run():
    res = {}
    try:
        hl('Sparks', 'EmitterUpdateScript', 'SpawnBurst_Instantaneous', 'Spawn Count', '10 + (int)(rand(1.0) * 6.99)')
        setparam('Sparks', 'ParticleSpawnScript', 'Particles.MeshIndex', '(int)(frac((float)Particles.UniqueID * 0.5) * 2.0 + 0.5)')
        setparam('Sparks', 'ParticleUpdateScript', 'Particles.Scale', '(2.0 * (1.0 - %s)).xxx' % NA)
        setparam('Flash', 'ParticleUpdateScript', 'Particles.Scale', '(5.0 * (1.0 - %s)).xxx' % NA)
        res['edit'] = 'ok'
    except Exception as e:
        res['edit'] = 'ERR ' + str(e)[:800]
    res['compile'] = T('GetSystemCompileState', {'system': SYS})
    return res
