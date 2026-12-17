# F4 NS_RockShatter (Docs/Art/AsteroidField_Brief.md section 2). Paste f3_fx_lib.py, then this file, into
# ProgrammaticToolset.execute_tool_script. Then poll GetSystemCompileState until not compiling/stale, then save.
# Departure: PlayShatter spawns with the field actor's rotation and no velocity, so chunks fly out in a sphere
# (3-12 m/s), not a 70 deg cone away from the hull, and carry none of the rock's velocity. Local space, so the
# component scale (the field's depth-compression DrawScale) shrinks the burst with the rock.
PS, PU, EU = 'ParticleSpawnScript', 'ParticleUpdateScript', 'EmitterUpdateScript'
NA = 'Particles.NormalizedAge'
RDIR = 'normalize(float3(rand(2.0) - 1.0, rand(2.0) - 1.0, rand(2.0) - 1.0) + 0.001)'


def once(em, d=0.6):
    enum_in(em, EU, 'EmitterState', 'Loop Behavior', '/Niagara/Enums/ENiagara_EmitterStateOptions.ENiagara_EmitterStateOptions',
            'ENiagara_EmitterStateOptions::NewEnumerator1', 'Once')
    fl(em, EU, 'EmitterState', 'Loop Duration', d)


def pw(a, b, k):
    return 'float3(1.0, 1.0, 1.0) * max(min(lerp(%s, %s, %s / %s), lerp(%s, 0.0, (%s - %s) / %s)), 0.0)' % (
        a, b, NA, k, b, NA, k, round(1.0 - k, 4))


def build_rockshatter():
    new_system('NS_RockShatter')
    T('AddUserVariables', {'system': SYS, 'variablesToAdd': [{
        'name': 'User.Chunks', 'description': '12 shatter, 4 bounce chip', 'type': {'classStructOrEnum': {'refPath': INT}},
        'defaultValue': {'struct': {'refPath': INT}, 'value': {'value': 12}}}]})
    bb = (-1500, -1500, -1500, 1500, 1500, 1500)
    em = 'Chunks'
    emitter(em, ['SM_FX_RockChunk', 'SM_FX_RockChunk_Dark'], local=True, bounds=bb, cap=12)
    once(em)
    b = module(em, EU, '/Niagara/Modules/Emitter/SpawnBurst_Instantaneous')
    hl(em, EU, b, 'Spawn Count', 'min(User.Chunks, 12)')
    lifetime(em, 'lerp(1.5, 2.5, rand(1.0))')
    setp(em, PS, [('Particles.MeshIndex', INT, 'rand(1.0) < 0.5 ? 1 : 0'),
                  ('Particles.ChunkS', FLOAT, 'lerp(0.5, 2.0, rand(1.0))'),
                  ('Particles.ChipAxis', V3, RDIR),
                  ('Particles.ChipRate', FLOAT, 'radians(lerp(90.0, 360.0, rand(1.0))) * (rand(1.0) < 0.5 ? -1.0 : 1.0)'),
                  ('Particles.Velocity', V3, RDIR + ' * lerp(300.0, 1200.0, rand(1.0))')])
    solve(em)
    setp(em, PU, [('Particles.MeshOrientation', QUAT,
                   'float4(Particles.ChipAxis * sin(0.5 * Particles.ChipRate * Particles.Age), cos(0.5 * Particles.ChipRate * Particles.Age))'),
                  ('Particles.Scale', V3, '(Particles.ChunkS * saturate((Particles.Lifetime - Particles.Age) / 0.4)).xxx')])
    em = 'Dust'
    emitter(em, ['SM_FX_Puff_Light'], local=True, bounds=bb, cap=4)
    once(em)
    b = module(em, EU, '/Niagara/Modules/Emitter/SpawnBurst_Instantaneous')
    in_(em, EU, b, 'Spawn Count', 4)
    lifetime(em, '1.0')
    setp(em, PS, [('Particles.Velocity', V3, RDIR + ' * 200.0'), ('Particles.MeshOrientation', QUAT, RQUAT)])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, pw('0.5', '2.5', 0.4))])
    em = 'Flash'
    emitter(em, ['SM_FX_Spark'], facing='CameraPosition', local=True, bounds=bb, cap=1)
    once(em)
    b = module(em, EU, '/Niagara/Modules/Emitter/SpawnBurst_Instantaneous')
    in_(em, EU, b, 'Spawn Count', 1)
    lifetime(em, '0.08')
    setp(em, PU, [('Particles.Scale', V3, '(20.0 * (1.0 - %s)).xxx' % NA)])


def run():
    try:
        build_rockshatter()
        s = T('GetSystemSummary', {'system': SYS})
        return {'ok': {e['emitterName']: stacks(e['emitterName']) for e in s['emitters']}}
    except Exception as e:
        return {'err': str(e)[:2000]}
