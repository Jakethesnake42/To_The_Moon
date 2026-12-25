# Re-kick NS_DizzyStars after a stale compile (Docs/Gotchas.md 25 Dec): rewrite the spawn Lifetime and Scale and the update
# Position and MeshOrientation HLSL inputs with a real text change (same value), so every particle script recompiles.
# Run: python Tools/Tests/mcp_call.py script Tools/Tests/vitals/v5_kick_stars.py, then poll GetSystemCompileState and save.
import json
NS = 'NiagaraToolsets.NiagaraToolset_System.'
SYS = {'refPath': '/Game/Art/FirstPlayable/FX/NS_DizzyStars.NS_DizzyStars'}
HLSL = '/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression'
SUFFIX = ' * 1.0'


def T(n, d):
    return execute_tool(NS + n, json.dumps(d))['returnValue']


def ref(script, module, inp):
    return {'system': SYS, 'emitterName': 'Stars', 'scriptName': script, 'moduleName': module, 'rendererIndex': -1,
            'inputNameStack': [inp]}


def run():
    topo = T('GetEmitterTopology', {'emitterRef': {'system': SYS, 'emitterName': 'Stars', 'scriptName': '', 'moduleName': '',
                                                   'rendererIndex': -1, 'inputNameStack': []}})
    done = []
    for key, script in (('particleSpawnScript', 'ParticleSpawnScript'), ('particleUpdateScript', 'ParticleUpdateScript')):
        for m in topo[key]['modules']:
            vals = T('GetModuleInputValues', {'moduleRef': {'system': SYS, 'emitterName': 'Stars', 'scriptName': script,
                                                            'moduleName': m['moduleName'], 'rendererIndex': -1, 'inputNameStack': []}})
            for i in vals['inputs']:
                v = i['value'] if 'value' in i else None
                if v and 'struct' in v and v['struct']['refPath'] == HLSL and i['name'] in ('Lifetime', 'Particles.Scale', 'Particles.Position', 'Particles.MeshOrientation'):
                    e = v['value']['hlslExpression']
                    e2 = e[:-len(SUFFIX)] if e.endswith(SUFFIX) and 'float4' not in e and 'float3' not in e else '(%s)%s' % (e, SUFFIX) if 'float4' not in e else e + ' + float4(0.0, 0.0, 0.0, 0.0)'
                    T('SetStackInputData', {'stackInputRef': ref(script, m['moduleName'], i['name']),
                                            'inputData': {'struct': {'refPath': HLSL}, 'value': {'hlslExpression': e2}}})
                    done.append('%s.%s' % (m['moduleName'][:12], i['name']))
    return {"kicked": done}
