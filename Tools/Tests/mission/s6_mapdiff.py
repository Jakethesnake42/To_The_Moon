"""Switch-on round, check 6 (editor-operator): what gameplay actors and settings Lvl_CargoRun has that Lvl_PassengerRun lacks.

  import s6_mapdiff as s6; s6.dump('CargoRun')        # loads /Game/Maps/Test/Lvl_<name> in the editor (never saves) and
                                                      # writes Saved/Shots/S123/map_<name>.json: actors by class (label,
                                                      # location) plus world settings and the gameplay classes' edited
                                                      # properties (only those that differ from the class default)
  s6.diff('CargoRun', 'PassengerRun')                 # logs classes / counts / labels / settings that differ
Load only with no dirty packages (a dirty map would bring up a save dialog).
"""
import json
import os
import unreal

OUT = 'C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/S123'
SKIP = ('StaticMeshActor', 'Light', 'Fog', 'SkyAtmosphere', 'PostProcessVolume', 'Brush', 'Note', 'TextRenderActor',
        'DecalActor', 'Volume', 'Sky', 'Cloud', 'Reflection', 'WorldDataLayers', 'WorldPartition', 'HLOD', 'Landscape',
        'AbstractNavData', 'RecastNavMesh', 'GameplayDebugger', 'ChaosDebugDraw', 'LevelBounds', 'Info')


def log(m):
    unreal.log('[S6] ' + m)


def _s(v):
    if isinstance(v, (bool, int, float, str)):
        return v
    if v is None:
        return None
    try:
        if isinstance(v, unreal.Object):
            return v.get_path_name()
    except Exception:
        pass
    try:
        if isinstance(v, (list, tuple, unreal.Array)):
            return [_s(x) for x in v]
    except Exception:
        pass
    try:
        return v.export_text()
    except Exception:
        return str(v)


def dump(name, props=True):
    path = '/Game/Maps/Test/Lvl_' + name
    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages() or unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages():
        log('REFUSED: dirty packages, not loading %s' % path)
        return
    les.load_level(path)
    w = unreal.EditorLevelLibrary.get_editor_world()
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    res = {'map': path, 'actors': {}, 'props': {}, 'world': {}}
    for a in actors:
        cn = a.get_class().get_name()
        res['actors'].setdefault(cn, []).append([a.get_actor_label(), [round(x) for x in (a.get_actor_location().x, a.get_actor_location().y, a.get_actor_location().z)]])
        if props and not any(k in cn for k in SKIP):
            p = {}
            for n in ('b_use_popped_tie_down', 'zone', 'template', 'mission_template', 'default_template', 'templates',
                      'label_text', 'destination', 'level_role', 'run_kind', 'mission', 'b_start_hidden', 'tags'):
                try:
                    p[n] = _s(a.get_editor_property(n))
                except Exception:
                    pass
            res['props'][a.get_actor_label()] = {'class': cn, 'p': p}
    ws = w.get_world_settings()
    for n in ('default_game_mode', 'game_mode_override', 'kill_z', 'global_gravity_z', 'b_global_gravity_set',
              'b_enable_world_bounds_checks', 'world_to_meters', 'default_physics_volume_class'):
        try:
            res['world'][n] = _s(ws.get_editor_property(n))
        except Exception as e:
            res['world'][n] = 'n/a'
    try:
        res['world']['ws_class'] = ws.get_class().get_name()
    except Exception:
        pass
    os.makedirs(OUT, exist_ok=True)
    with open('%s/map_%s.json' % (OUT, name), 'w') as f:
        json.dump(res, f, indent=1)
    log('DUMP %s: %d actors, %d classes' % (name, len(actors), len(res['actors'])))


def diff(a, b):
    A = json.load(open('%s/map_%s.json' % (OUT, a)))
    B = json.load(open('%s/map_%s.json' % (OUT, b)))
    for cn in sorted(set(A['actors']) | set(B['actors'])):
        na, nb = len(A['actors'].get(cn, [])), len(B['actors'].get(cn, []))
        if na != nb:
            if any(k in cn for k in SKIP):
                tag = 'DECOR'
            else:
                tag = 'GAME'
            log('CLASS %s %s: %s %d, %s %d %s' % (tag, cn, a, na, b, nb,
                [x[0] for x in A['actors'].get(cn, [])][:12] if na > nb else ''))
    for k in sorted(set(A['world']) | set(B['world'])):
        if A['world'].get(k) != B['world'].get(k):
            log('WORLD %s: %s %s | %s %s' % (k, a, A['world'].get(k), b, B['world'].get(k)))
    for lab, v in sorted(A['props'].items()):
        o = B['props'].get(lab)
        if o and o['p'] != v['p']:
            log('PROP %s (%s): %s %s | %s %s' % (lab, v['class'], a, v['p'], b, o['p']))
    log('DIFF done')
