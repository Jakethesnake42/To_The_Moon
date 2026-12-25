# Set NS_DizzyStars' orbit height (the Particles.Position HLSL z, built as 22.0 + bob) to STARS_Z cm. MCP sandbox script:
# python Tools/Tests/mcp_call.py script Tools/Tests/vitals/r5_stars_z.py, then poll GetSystemCompileState, kick, save, dump.
import json
NS = 'NiagaraToolsets.NiagaraToolset_System.'
SYS = {'refPath': '/Game/Art/FirstPlayable/FX/NS_DizzyStars.NS_DizzyStars'}
HLSL = '/Script/NiagaraEditor.NiagaraExt_StackInputData_HlslExpression'
OLD = '22.0 + 2.0 * sin('
NEW = '8.0 + 2.0 * sin('


def T(n, d):
    return execute_tool(NS + n, json.dumps(d))['returnValue']


def run():
    topo = T('GetEmitterTopology', {'emitterRef': {'system': SYS, 'emitterName': 'Stars', 'scriptName': '', 'moduleName': '',
                                                   'rendererIndex': -1, 'inputNameStack': []}})
    out = []
    for m in topo['particleUpdateScript']['modules']:
        vals = T('GetModuleInputValues', {'moduleRef': {'system': SYS, 'emitterName': 'Stars', 'scriptName': 'ParticleUpdateScript',
                                                        'moduleName': m['moduleName'], 'rendererIndex': -1, 'inputNameStack': []}})
        for i in vals['inputs']:
            v = i['value'] if 'value' in i else None
            if v and 'struct' in v and v['struct']['refPath'] == HLSL and i['name'] == 'Particles.Position':
                e = v['value']['hlslExpression']
                e2 = e.replace(OLD, NEW)
                if e2 != e:
                    T('SetStackInputData', {'stackInputRef': {'system': SYS, 'emitterName': 'Stars', 'scriptName': 'ParticleUpdateScript',
                                                              'moduleName': m['moduleName'], 'rendererIndex': -1, 'inputNameStack': [i['name']]},
                                            'inputData': {'struct': {'refPath': HLSL}, 'value': {'hlslExpression': e2}}})
                out.append({'module': m['moduleName'], 'before': e, 'after': e2})
    return {"position": out}
