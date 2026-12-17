# F3 Niagara systems (Art/FirstPlayable/README.md "Niagara systems"). Paste after f3_fx_lib.py into
# ProgrammaticToolset.execute_tool_script, set WHICH, and run. Each build recreates nothing: delete the asset first
# to rebuild. Particle attributes are written with SetParameters + HLSL expressions (no curve assets).
PS, PU, EU = 'ParticleSpawnScript', 'ParticleUpdateScript', 'EmitterUpdateScript'
CS_ENUM = '/Script/Niagara.ENiagaraCoordinateSpace'
NA = 'Particles.NormalizedAge'
# Yaw-only random quaternion (world up flames) and roll-about-X (sparks)
YAWQ = 'normalize(float4(0.0, 0.0, rand(2.0) - 1.0, rand(2.0) - 1.0) + float4(0.0, 0.0, 0.0, 0.001))'
ROLLQ = 'normalize(float4(rand(2.0) - 1.0, 0.0, 0.0, rand(2.0) - 1.0) + float4(0.0, 0.0, 0.0, 0.001))'


def cone(em, strength_expr, angle, local=True):
    m = module(em, PS, '/Niagara/Modules/Spawn/Velocity/AddVelocityInCone')
    hl(em, PS, m, 'Velocity Strength', strength_expr)
    fl(em, PS, m, 'Cone Angle', angle)
    vec(em, PS, m, 'Cone Axis', 1, 0, 0)
    if local:
        enum_in(em, PS, m, 'Cone Axis Coordinate Space', CS_ENUM, 'ENiagaraCoordinateSpace::Local', 'Local')
    return m


def gravity(em):
    module(em, PU, '/Niagara/Modules/Update/Forces/GravityForce')


def sparks_emitter(em, count_expr, loop_expr):
    """Starburst sparks, one emitter with a two-mesh renderer (white, orange 30%)."""
    emitter(em, ['SM_FX_Spark', 'SM_FX_Spark_Orange'], facing='CameraPosition', bounds=(-150, -150, -150, 150, 150, 150), cap=32)
    if loop_expr:
        hl(em, EU, 'EmitterState', 'Loop Duration', loop_expr)
        bo(em, EU, 'EmitterState', 'Recalculate Duration Each Loop', True)
    b = module(em, EU, '/Niagara/Modules/Emitter/SpawnBurst_Instantaneous')
    hl(em, EU, b, 'Spawn Count', count_expr)
    lifetime(em, 'lerp(0.35, 0.6, rand(1.0))')
    cone(em, 'lerp(150.0, 400.0, rand(1.0))', 60.0)
    setp(em, PS, [
        ('Particles.MeshIndex', INT, 'rand(1.0) < 0.3 ? 1 : 0'),
        ('Particles.Velocity', V3, 'Particles.Velocity'),
        ('Particles.MeshOrientation', QUAT, ROLLQ),
    ])
    gravity(em)
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, '(1.0 - %s).xxx' % NA)])


def flash_emitter(em, loop_expr, scale, life):
    """One camera-facing star per loop (README Flash). Its loop is rolled separately from the sparks' loop: an
    ExecIndex() == 0 flash inside the sparks emitter was tried first and did not work on the CPU VM."""
    emitter(em, ['SM_FX_Spark'], facing='CameraPosition', bounds=(-150, -150, -150, 150, 150, 150), cap=2)
    if loop_expr:
        hl(em, EU, 'EmitterState', 'Loop Duration', loop_expr)
        bo(em, EU, 'EmitterState', 'Recalculate Duration Each Loop', True)
    b = module(em, EU, '/Niagara/Modules/Emitter/SpawnBurst_Instantaneous')
    in_(em, EU, b, 'Spawn Count', 1)
    lifetime(em, '%f' % life)
    setp(em, PS, [('Particles.MeshOrientation', QUAT, ROLLQ)])
    setp(em, PU, [('Particles.Scale', V3, '(%f * (1.0 - %s)).xxx' % (scale, NA))])


def pw(a, b, k):
    """Scale a -> b over normalized age [0, k], then b -> 0 (no ternary; the saved assets use this form)."""
    return 'float3(1.0, 1.0, 1.0) * max(min(lerp(%s, %s, %s / %s), lerp(%s, 0.0, (%s - %s) / %s)), 0.0)' % (
        a, b, NA, k, b, NA, k, round(1.0 - k, 4))


def build_sparks():
    new_system('NS_Sparks')
    user_float('User.Rate', 0.0)
    # Loop length: lerp(1.5-3.0 s, 0.6-1.2 s, User.Rate), re-rolled each loop. 10-16 sparks per burst + 1 flash per loop.
    sparks_emitter('Sparks', '10 + (int)(rand(1.0) * 6.99)', 'lerp(lerp(1.5, 3.0, rand(1.0)), lerp(0.6, 1.2, rand(1.0)), saturate(User.Rate))')
    flash_emitter('Flash', 'lerp(lerp(1.5, 3.0, rand(1.0)), lerp(0.6, 1.2, rand(1.0)), saturate(User.Rate))', 4.0, 0.08)


def flame(em, m, rate, rmin, rmax, cap):
    emitter(em, [m], bounds=(-60, -60, -10, 60, 60, 200), cap=cap)
    spawn_rate(em, rate)
    lifetime(em, 'lerp(0.5, 0.8, rand(1.0))')
    # Flat disc / ring in world XY round the owner, whatever the socket faces (emitter in world space).
    setp(em, PS, [('Particles.FireA', FLOAT, '6.28318531 * rand(1.0)'),
                  ('Particles.FireR', FLOAT, 'sqrt(lerp(%f, %f, rand(1.0)))' % (rmin * rmin, rmax * rmax))])
    setp(em, PS, [('Particles.Position', POS,
                   'Engine.Owner.Position + float3(cos(Particles.FireA) * Particles.FireR, sin(Particles.FireA) * Particles.FireR, 0.0)'),
                  ('Particles.Velocity', V3, 'float3(0.0, 0.0, lerp(40.0, 80.0, rand(1.0)))'),
                  ('Particles.MeshOrientation', QUAT, YAWQ)])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3,
                   '((%s < 0.3 ? lerp(0.6, 1.2, %s / 0.3) : lerp(1.2, 0.0, (%s - 0.3) / 0.7)) * '
                   '(1.0 + 0.15 * sin(50.2654825 * Particles.Age))).xxx' % (NA, NA, NA))])


def build_fire():
    new_system('NS_Fire_Small')
    flame('Flame_Orange', 'SM_FX_Flame_Orange', 6.0, 0.0, 22.0, 12)
    flame('Flame_Red', 'SM_FX_Flame_Red', 3.6, 13.0, 22.0, 7)
    flame('Flame_Core', 'SM_FX_Flame_Core', 2.4, 0.0, 8.0, 5)
    em = 'Smoke'
    emitter(em, ['SM_FX_Puff'], bounds=(-60, -60, -10, 60, 60, 200), cap=12)
    spawn_rate(em, 5.0)
    lifetime(em, 'lerp(1.5, 2.0, rand(1.0))')
    setp(em, PS, [('Particles.Position', POS, 'Engine.Owner.Position + float3(0.0, 0.0, 50.0)'),
                  ('Particles.Velocity', V3, 'float3(0.0, 0.0, 60.0)'),
                  ('Particles.MeshOrientation', QUAT, RQUAT)])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, pw('1.0', '3.0', 0.8))])


def wisp(em, m, rate, cap):
    emitter(em, [m], bounds=(-80, -80, 0, 80, 80, 120), cap=cap)
    spawn_rate(em, rate)
    lifetime(em, '1.5')
    cone(em, '30.0', 0.0)                      # along the socket's +X (up), 30 cm/s
    setp(em, PS, [('Particles.MeshOrientation', QUAT, RQUAT)])
    c = module(em, PU, '/Niagara/Modules/Update/Forces/V2/CurlNoiseForce')
    fl(em, PU, c, 'Noise Strength', 15.0)
    fl(em, PU, c, 'Noise Frequency', 0.5)
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, pw('0.4', '1.5', 0.8))])


def build_wisp():
    new_system('NS_SmokeWisp')
    wisp('Wisp', 'SM_FX_Puff', 2.8, 6)
    wisp('Wisp_Light', 'SM_FX_Puff_Light', 1.2, 2)


def ring(em, rmin, rmax):
    """Local-space ring in the socket's YZ plane, 40 cm out along +X."""
    setp(em, PS, [('Particles.HissA', FLOAT, '6.28318531 * rand(1.0)'),
                  ('Particles.HissR', FLOAT, 'lerp(%f, %f, rand(1.0))' % (rmin, rmax))])
    setp(em, PS, [('Particles.Position', POS,
                   'float3(40.0, cos(Particles.HissA) * Particles.HissR, sin(Particles.HissA) * Particles.HissR)')])


def streaks(em, m):
    emitter(em, [m], facing='Velocity', local=True, cap=6)
    spawn_rate(em, 15.0)
    lifetime(em, 'lerp(0.15, 0.25, rand(1.0))')
    ring(em, 50.0, 70.0)
    setp(em, PS, [('Particles.Velocity', V3, '-Particles.Position * (0.95 / Particles.Lifetime)')])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, '(1.0 - %s).xxx' % NA)])


def build_hiss():
    new_system('NS_Hiss')
    streaks('Streaks', 'SM_FX_Streak')
    streaks('Streaks_Ink', 'SM_FX_Streak_Ink')
    em = 'Swirl'
    emitter(em, ['SM_FX_Puff_Light'], local=True, cap=2)
    spawn_rate(em, 2.0)
    lifetime(em, '0.5')
    ring(em, 40.0, 40.0)
    # In toward the hole at 150 plus a 200 cm/s swirl about +X.
    setp(em, PS, [('Particles.Velocity', V3,
                   '-normalize(Particles.Position) * 150.0 + normalize(cross(float3(1.0, 0.0, 0.0), Particles.Position)) * 200.0'),
                  ('Particles.MeshOrientation', QUAT, RQUAT)])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, '(0.3 * (1.0 - %s)).xxx' % NA)])


def once(em):
    enum_in(em, EU, 'EmitterState', 'Loop Behavior', '/Niagara/Enums/ENiagara_EmitterStateOptions.ENiagara_EmitterStateOptions',
            'ENiagara_EmitterStateOptions::NewEnumerator1', 'Once')
    fl(em, EU, 'EmitterState', 'Loop Duration', 0.6)


def burst(em, n):
    b = module(em, EU, '/Niagara/Modules/Emitter/SpawnBurst_Instantaneous')
    in_(em, EU, b, 'Spawn Count', n)


def build_hitburst():
    new_system('NS_HitBurst')
    bb = (-150, -150, -150, 150, 150, 150)
    em = 'Flash'
    emitter(em, ['SM_FX_Spark'], facing='CameraPosition', bounds=bb, cap=1)
    once(em); burst(em, 1); lifetime(em, '0.1')
    setp(em, PU, [('Particles.Scale', V3, '(6.7).xxx')])
    em = 'Sparks'
    emitter(em, ['SM_FX_Spark', 'SM_FX_Spark_Orange'], facing='CameraPosition', bounds=bb, cap=12)
    once(em); burst(em, 12)
    lifetime(em, 'lerp(0.35, 0.6, rand(1.0))')
    cone(em, 'lerp(150.0, 400.0, rand(1.0))', 60.0)
    setp(em, PS, [('Particles.MeshIndex', INT, 'rand(1.0) < 0.3 ? 1 : 0'),
                  ('Particles.MeshOrientation', QUAT, ROLLQ)])
    gravity(em); solve(em)
    setp(em, PU, [('Particles.Scale', V3, '(1.0 - %s).xxx' % NA)])
    em = 'Chips'
    emitter(em, ['SM_FX_Shard'], bounds=bb, cap=6)
    once(em); burst(em, 6)
    lifetime(em, '0.8')
    cone(em, 'lerp(200.0, 350.0, rand(1.0))', 45.0)
    setp(em, PS, [('Particles.ChipAxis', V3, 'normalize(float3(rand(2.0) - 1.0, rand(2.0) - 1.0, rand(2.0) - 1.0) + 0.001)'),
                  ('Particles.ChipRate', FLOAT, 'radians(lerp(180.0, 540.0, rand(1.0))) * (rand(1.0) < 0.5 ? -1.0 : 1.0)')])
    gravity(em); solve(em)
    setp(em, PU, [('Particles.MeshOrientation', QUAT,
                   'float4(Particles.ChipAxis * sin(0.5 * Particles.ChipRate * Particles.Age), cos(0.5 * Particles.ChipRate * Particles.Age))')])
    em = 'Puffs'
    emitter(em, ['SM_FX_Puff'], bounds=bb, cap=3)
    once(em); burst(em, 3)
    lifetime(em, '0.6')
    cone(em, '40.0', 60.0)
    setp(em, PS, [('Particles.MeshOrientation', QUAT, RQUAT)])
    solve(em)
    setp(em, PU, [('Particles.Scale', V3, pw('0.3', '1.0', 0.4))])


BUILDERS = {'NS_Sparks': build_sparks, 'NS_Fire_Small': build_fire, 'NS_SmokeWisp': build_wisp,
            'NS_Hiss': build_hiss, 'NS_HitBurst': build_hitburst}



def run():
    res = {}
    for w in WHICH:
        try:
            BUILDERS[w]()
            s = T('GetSystemSummary', {'system': SYS})
            res[w] = {e['emitterName']: stacks(e['emitterName']) for e in s['emitters']}
        except Exception as e:
            res[w] = 'ERR ' + str(e)[:1500]
            break
    return res
