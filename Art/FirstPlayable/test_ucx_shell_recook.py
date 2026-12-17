"""Checks that a UCX_SHELL mesh (SM_ShipExt_NoseCone) gets working simple collision from import_to_unreal.py.

EDITOR ONLY (a headless commandlet world makes no physics bodies, so every trace misses there). Saves nothing:
  1. File > New Level > Empty Level (leave it unsaved: the script refuses to run in a saved level).
  2. Console:  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/test_ucx_shell_recook.py"
  3. Wait ~5 s for "UCX shell recook test: RESULT" in the Output Log, then close the empty level without saving.
It imports a scratch copy of the FBX to /Game/_PipelineTest (never saved; deleted at the end) and works on that copy,
so the real SM_ShipExt_NoseCone is not touched.

The probe is a simple-only line trace (trace_complex False) straight down through the cone, on an actor spawned fresh
for each step and traced a few frames later. Simple traces hit the cooked UCX hulls when the flag is Default, and the
render triangles under Complex-as-Simple; a body cooked under Complex-as-Simple and then flipped to Default has neither.
  A  Complex-as-Simple, recooked                                      -> hit
  B  flag flipped to Default, no recook (the old importer)            -> miss (the bug the retest found)
  C  recook_collision()                                               -> hit
  D  back to Complex-as-Simple (the editor stopgap), then ucx_default_flag() BEFORE a reimport, no recook -> hit
  E  + recook_collision() after the reimport (what the importer does) -> hit
RESULT PASS needs A, C, D, E to hit; B is reported as the bug reproduced or not.
Also writes <project>/Saved/Logs/test_ucx_shell_recook.txt."""
import os
import unreal

HERE = 'C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable'
NAME = 'SM_ShipExt_NoseCone'
FBX = f'{HERE}/FBX/{NAME}.fbx'
SCRATCH = '/Game/_PipelineTest'
DEST = SCRATCH + '/UcxShell'
CAS = unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE
DEF = unreal.CollisionTraceFlag.CTF_USE_DEFAULT
WAIT_TICKS = 4
ORIGIN = unreal.Vector(0.0, 0.0, 100000.0)     # 1 km up, clear of anything in the level
log = []


def ucx_default_flag(sm):      # the same calls as import_to_unreal.py
    body = sm.get_editor_property('body_setup')
    old = body.get_editor_property('collision_trace_flag')
    if old != DEF:
        sm.modify()
        body.set_editor_property('collision_trace_flag', DEF)
    return old


def recook_collision(sm):      # the same calls as import_to_unreal.py
    sm.modify()
    sm.set_editor_property('support_physical_material_masks', sm.get_editor_property('support_physical_material_masks'),
                           unreal.PropertyAccessChangeNotifyMode.ALWAYS)


def set_flag(sm, flag):
    sm.modify()
    sm.get_editor_property('body_setup').set_editor_property('collision_trace_flag', flag)


def do_import():
    ui = unreal.FbxImportUI()
    ui.set_editor_property('import_mesh', True)
    ui.set_editor_property('import_as_skeletal', False)
    ui.set_editor_property('import_materials', False)
    ui.set_editor_property('import_textures', False)
    ui.set_editor_property('import_animations', False)
    ui.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_STATIC_MESH)
    sd = ui.static_mesh_import_data
    sd.set_editor_property('combine_meshes', True)
    sd.set_editor_property('auto_generate_collision', False)
    sd.set_editor_property('one_convex_hull_per_ucx', True)
    sd.set_editor_property('convert_scene_unit', True)
    t = unreal.AssetImportTask()
    t.set_editor_property('filename', FBX)
    t.set_editor_property('destination_path', DEST)
    t.set_editor_property('automated', True)
    t.set_editor_property('replace_existing', True)
    t.set_editor_property('save', False)
    t.set_editor_property('options', ui)
    unreal.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 0')
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    unreal.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 1')
    return unreal.load_asset(f'{DEST}/{NAME}')


world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
eal = unreal.EditorAssetLibrary
st = {'sm': None, 'i': 0, 'act': None, 'wait': 0, 'res': {}, 'handle': None, 'busy': False}


def s_a():
    st['sm'] = do_import()
    agg = st['sm'].get_editor_property('body_setup').get_editor_property('agg_geom')
    log.append(f'imported a scratch {NAME}: {len(agg.get_editor_property("convex_elems"))} convex hulls')
    set_flag(st['sm'], CAS); recook_collision(st['sm'])


def s_b():
    set_flag(st['sm'], DEF)                       # the old importer: flip only


def s_c():
    recook_collision(st['sm'])


def s_d():
    set_flag(st['sm'], CAS); recook_collision(st['sm'])     # the editor stopgap, cooked
    ucx_default_flag(st['sm'])                              # the new importer: before the import
    st['sm'] = do_import()


def s_e():
    ucx_default_flag(st['sm']); recook_collision(st['sm'])  # the new importer: after the import


STAGES = [('A', 'Complex-as-Simple, recooked', s_a, True),
          ('B', 'Default, not recooked (old importer)', s_b, False),
          ('C', 'Default, recook_collision()', s_c, True),
          ('D', 'ucx_default_flag() before reimport, no recook', s_d, True),
          ('E', '+ recook_collision() after reimport (new importer)', s_e, True)]


def spawn():
    act = eas.spawn_actor_from_class(unreal.StaticMeshActor, ORIGIN)
    act.static_mesh_component.set_static_mesh(st['sm'])
    act.static_mesh_component.set_collision_profile_name('BlockAll')
    return act


def probe(key, tag, want_hit):
    act = st['act']
    comp = act.static_mesh_component
    b = st['sm'].get_bounds()
    c = ORIGIN + b.origin
    top = unreal.Vector(c.x, c.y, c.z + b.box_extent.z * 3.0)
    bot = unreal.Vector(c.x, c.y, c.z - b.box_extent.z * 3.0)

    def trace(cx):
        h = unreal.SystemLibrary.line_trace_single(world, top, bot, unreal.TraceTypeQuery.ECC_VISIBILITY, cx, [],
                                                   unreal.DrawDebugTrace.NONE, True)
        t = h.to_tuple() if h is not None else None
        return bool(t and t[0] and t[10] == comp)
    simple, cplx = trace(False), trace(True)
    flag = st['sm'].get_editor_property('body_setup').get_editor_property('collision_trace_flag')
    st['res'][key] = simple
    ok = simple == want_hit
    log.append(f'{"PASS" if ok else "FAIL"} {key} {tag}: flag {flag.name}, simple trace {"hit" if simple else "missed"} '
               f'(want {"hit" if want_hit else "miss"}); complex trace {"hit" if cplx else "missed"}')


def finish():
    r = st['res']
    if all(r.get(k) for k in 'ACDE'):
        verdict = 'PASS'
    elif not any(r.values()):
        verdict = 'NO DATA (no trace hit at all: is this the editor, with physics?)'
    else:
        verdict = 'FAIL'
    log.append(f'RESULT {verdict}; B (old importer) {"missed: bug reproduced" if r.get("B") is False else "hit"}')
    try:
        eal.delete_directory(SCRATCH)
        log.append(f'deleted {SCRATCH} (never saved)')
    except Exception as e_:
        log.append(f'could not delete {SCRATCH} ({e_}): delete it without saving')
    out = '\n'.join(log)
    unreal.log('UCX shell recook test:\n' + out)
    p = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), 'Logs',
                     'test_ucx_shell_recook.txt')
    with open(p, 'w') as f:
        f.write(out + '\n')


def tick(dt):
    if st['busy']:
        return   # an FBX import pumps Slate and re-enters this callback
    st['busy'] = True
    try:
        if st['act'] is not None:
            st['wait'] -= 1
            if st['wait'] > 0:
                return
            key, tag, _, want = STAGES[st['i']]
            probe(key, tag, want)
            eas.destroy_actor(st['act'])
            st['act'] = None
            st['i'] += 1
            return
        if st['i'] >= len(STAGES):
            unreal.unregister_slate_post_tick_callback(st['handle'])
            finish()
            return
        STAGES[st['i']][2]()
        st['act'] = spawn()
        st['wait'] = WAIT_TICKS
    except Exception:
        import traceback
        unreal.unregister_slate_post_tick_callback(st['handle'])
        log.append('ERROR ' + traceback.format_exc())
        if st['act'] is not None:
            eas.destroy_actor(st['act'])
        finish()
    finally:
        st['busy'] = False


pkg = world.get_path_name() if world else ''
if not pkg.startswith('/Temp/'):
    unreal.log_error(f'UCX shell recook test: open a new unsaved level first (this level is {pkg}); nothing was done')
else:
    st['handle'] = unreal.register_slate_post_tick_callback(tick)
    unreal.log('UCX shell recook test: running over the next frames')
