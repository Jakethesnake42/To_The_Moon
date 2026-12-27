"""Switch-on S3 placement (Docs/SwitchOn_Plan.md 6.1, 6.7 and 4.2), for editor-operator. In /Game/Maps/Test/Lvl_PassengerRun:
  1. the Gibby Dispatch Console (ADispatchConsole, label S3_DispatchConsole) on the Gate 3 deck beside the OPEN THE GATE
     lever (R2_GateLever at (-210, 870, 35) yaw -90 in r2_place.py): at CONSOLE, its front (+X) toward the deck, about 1 m
     to the lever's right as you face the terminal, so the two read as one control desk;
  2. C-02 (BP_Crate_Standard, ManifestId C-02) on the spot it has in Lvl_CargoRun, with RunTypeMask Cargo (1): it flies on
     freight runs only, so a cargo run has 4 crates and a combo run keeps 3;
  3. bUsePoppedTieDown on the hold's wall zone actor (AShipWallZoneActor, Zone CargoHold), and its TieDownRelative copied
     from Lvl_CargoRun's (S1 spec 4.2).
Reads Lvl_CargoRun first (C-02's transform, the hold zone's tie-down), then loads Lvl_PassengerRun, places and saves it.
Idempotent: an earlier S3_DispatchConsole, and a C-02 already in the passenger level, are replaced.
Run from the bridge in the open editor:
  import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mission'); import s3_place_console as s; s.place()
or headless with the editor CLOSED:
  UnrealEditor-Cmd.exe ToTheMoon.uproject -run=pythonscript -script="<this file>" -unattended -nop4 -nosplash
(then it calls place() itself; -script="<this file> report" runs report() and clearance(); "move" only moves the
console to CONSOLE and saves; "clearance" prints the console's gaps). Lines also go to Saved/S3Place.txt. Logs [S3P] lines; s.report() lists what is there.
Not run by gameplay-coder: check the console sits flat on the deck (top z 35), clear of the lever's swing and the rail,
and that C-02's spot in the passenger level is free (the script warns when another crate is within 60 cm)."""
import unreal

CARGO_MAP = '/Game/Maps/Test/Lvl_CargoRun'
PAX_MAP = '/Game/Maps/Test/Lvl_PassengerRun'
# The console's pivot (at floor level) and yaw. S3 polish [Claude, 27 Dec 2026]: moved from the brief's (-440, 880) to
# (-316, 880): at -440 it stood in the passenger level's lounge staff corridor (SM_Lounge_Corridor, X -610..-420, with
# collision) in front of LG_StaffDoor, with LG_MopBucket inside it. At -316 its box (X -401.5..-250.6, Y 877..940.4; the
# bell shelf makes it run -85.5..+65.4 about the pivot) sits centred in the strip between the corridor (X -420) and the
# lever's post (X -232); clearance() prints the gaps.
CONSOLE = ((-316.0, 880.0, 35.0), -90.0)
CONSOLE_LABEL = 'S3_DispatchConsole'
CRATE_BP = '/Game/Cargo/BP_Crate_Standard'
CRATE_ID = 'C-02'
MASK_CARGO = 1                              # ECargoRunTypeMask::Cargo
FREE_RADIUS = 60.0


_LINES = []


def _log(s):
    # warning level: a commandlet drops plain unreal.log lines
    unreal.log_warning('[S3P] ' + s)
    _LINES.append(s)


def _write():
    with open(unreal.Paths.project_saved_dir() + 'S3Place.txt', 'w') as f:
        f.write('\n'.join('S3P ' + line for line in _LINES) + '\n')


def _les():
    return unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)


def _eas():
    return unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def _load(path):
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    if world is None or world.get_path_name().split('.')[0] != path:
        # load_level drops unsaved map changes without asking (Docs/Gotchas.md)
        dirty = [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()]
        if dirty:
            raise RuntimeError('[S3P] unsaved map changes in %s: save or discard them first' % ', '.join(dirty))
        # load_map, not LevelEditorSubsystem.load_level: it also loads the map in a -run=pythonscript commandlet
        unreal.EditorLoadingAndSavingUtils.load_map(path)
    return _eas().get_all_level_actors()


def _item(actor):
    return actor.get_component_by_class(unreal.CargoItemComponent)


def _crate(actors, manifest_id):
    for a in actors:
        c = _item(a)
        if c and str(c.get_editor_property('manifest_id')) == manifest_id:
            return a
    return None


def _hold_zone(actors):
    for a in actors:
        if a.get_class().get_name() == 'ShipWallZoneActor' and a.get_editor_property('zone') == unreal.ShipDamageZone.CARGO_HOLD:
            return a
    return None


def place():
    # ---- what Lvl_CargoRun has
    acts = _load(CARGO_MAP)
    src = _crate(acts, CRATE_ID)
    crate_xf = src.get_actor_transform() if src else None
    _log('%s: %s at %s' % (CARGO_MAP, CRATE_ID, crate_xf.translation if crate_xf else 'MISSING'))
    hold = _hold_zone(acts)
    tie = hold.get_editor_property('tie_down_relative').copy() if hold else None
    _log('%s: hold zone %s, bUsePoppedTieDown %s, TieDownRelative %s' % (CARGO_MAP, hold.get_actor_label() if hold else 'MISSING',
         hold.get_editor_property('use_popped_tie_down') if hold else '-', tie.translation if tie else '-'))

    # ---- Lvl_PassengerRun
    acts = _load(PAX_MAP)
    for a in list(acts):
        if a.get_actor_label() == CONSOLE_LABEL:
            _eas().destroy_actor(a)
            _log('removed the earlier %s' % CONSOLE_LABEL)
    (x, y, z), yaw = CONSOLE
    cls = unreal.load_class(None, '/Script/ToTheMoon.DispatchConsole')
    console = _eas().spawn_actor_from_class(cls, unreal.Vector(x, y, z), unreal.Rotator(0.0, 0.0, yaw))
    console.set_actor_label(CONSOLE_LABEL)
    console.modify()
    _log('%s at (%.0f, %.0f, %.0f) yaw %.0f' % (CONSOLE_LABEL, x, y, z, yaw))

    acts = _eas().get_all_level_actors()
    old = _crate(acts, CRATE_ID)
    if old:
        _eas().destroy_actor(old)
        _log('removed the earlier %s in the passenger level' % CRATE_ID)
    if crate_xf is None:
        _log('FAIL no %s in %s: C-02 not placed' % (CRATE_ID, CARGO_MAP))
    else:
        bp = unreal.load_asset(CRATE_BP)
        loc = crate_xf.translation
        for a in _eas().get_all_level_actors():
            c = _item(a)
            if c and (a.get_actor_location() - loc).length() < FREE_RADIUS:
                _log('WARNING %s (%s) is %.0f cm from C-02\'s spot: move one' % (a.get_actor_label(), c.get_editor_property('manifest_id'),
                     (a.get_actor_location() - loc).length()))
        # spawn_actor_from_class with the generated class: spawn_actor_from_object spawns nothing in a commandlet
        crate = _eas().spawn_actor_from_class(bp.generated_class(), loc, crate_xf.rotation.rotator()) if bp else None
        if crate is None:
            raise RuntimeError('[S3P] FAIL %s (%s) did not spawn at %s' % (CRATE_ID, CRATE_BP, loc))
        crate.set_actor_label(CRATE_ID)
        # Each set reruns the construction script and may replace the component: fetch it again every time
        _item(crate).set_editor_property('manifest_id', CRATE_ID)
        _item(crate).set_editor_property('run_type_mask', MASK_CARGO)
        crate.modify()
        item = _item(crate)
        if str(item.get_editor_property('manifest_id')) != CRATE_ID or item.get_editor_property('run_type_mask') != MASK_CARGO:
            _log('FAIL %s did not keep its id and mask' % CRATE_ID)
        _log('%s (%s) at %s, run_type_mask %s' % (CRATE_ID, CRATE_BP, loc, item.get_editor_property('run_type_mask')))

    hold = _hold_zone(_eas().get_all_level_actors())
    if hold is None:
        _log('FAIL no hold wall zone actor in %s: bUsePoppedTieDown not set' % PAX_MAP)
    else:
        hold.set_editor_property('use_popped_tie_down', True)
        if tie is not None:
            hold.set_editor_property('tie_down_relative', tie)
        hold.modify()
        _log('%s: bUsePoppedTieDown on, TieDownRelative %s' % (hold.get_actor_label(), hold.get_editor_property('tie_down_relative').translation))

    ok = unreal.EditorLoadingAndSavingUtils.save_current_level()
    _log('saved %s: %s' % (unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_path_name(), ok))


def _box(a):
    o, e = a.get_actor_bounds(False)
    return (o.x - e.x, o.y - e.y, o.z - e.z, o.x + e.x, o.y + e.y, o.z + e.z)


def _gaps(a, b):
    """Per-axis separation of two boxes (negative on all three = they overlap)."""
    return [max(b[i] - a[i + 3], a[i] - b[i + 3]) for i in range(3)]


def clearance(acts=None):
    """The console's box against every other actor within 40 cm, the host's standing spot in front of it (60 cm deep),
    the lever, the rail line (Y 1000) and C-02."""
    acts = acts if acts is not None else _load(PAX_MAP)
    con = [a for a in acts if a.get_actor_label() == CONSOLE_LABEL]
    if not con:
        _log('FAIL no %s' % CONSOLE_LABEL)
        return
    cb = _box(con[0])
    stand = (cb[0] + 20.0, cb[1] - 60.0, cb[2], cb[3] - 20.0, cb[1] - 1.0, cb[2] + 180.0)
    _log('console box (%.1f, %.1f, %.1f)..(%.1f, %.1f, %.1f); the rail line Y 1000 is %.1f cm behind it' % (cb + (1000.0 - cb[4],)))
    for a in acts:
        if a == con[0] or a.get_class().get_name() in ('NavMeshBoundsVolume', 'PostProcessVolume', 'LightmassImportanceVolume'):
            continue
        try:
            b = _box(a)
        except Exception:
            continue
        if b[3] - b[0] > 3000.0 or b[4] - b[1] > 3000.0:
            continue                                    # the deck and the station shells
        g = _gaps(cb, b)
        gs = _gaps(stand, b)
        lab = a.get_actor_label()
        if max(g) < 40.0 or max(gs) < 0.0 or lab in ('R2_GateLever', CRATE_ID):
            _log('%s %s (%s): box gaps x %.1f y %.1f z %.1f%s' % ('OVERLAP' if max(g) < 0.0 else 'near', lab, a.get_class().get_name(), g[0], g[1], g[2],
                 '; IN THE HOST\'S SPOT' if max(gs) < 0.0 else ''))


def move():
    """Moves the existing console to CONSOLE (nothing else changes) and saves."""
    acts = _load(PAX_MAP)
    con = [a for a in acts if a.get_actor_label() == CONSOLE_LABEL]
    if len(con) != 1:
        raise RuntimeError('[S3P] FAIL want one %s, found %d' % (CONSOLE_LABEL, len(con)))
    (x, y, z), yaw = CONSOLE
    con[0].modify()
    con[0].set_actor_location_and_rotation(unreal.Vector(x, y, z), unreal.Rotator(0.0, 0.0, yaw), False, True)
    _log('%s moved to (%.0f, %.0f, %.0f) yaw %.0f' % (CONSOLE_LABEL, x, y, z, yaw))
    clearance(_eas().get_all_level_actors())
    ok = unreal.EditorLoadingAndSavingUtils.save_current_level()
    _log('saved: %s' % ok)


def report():
    acts = _load(PAX_MAP)
    for a in acts:
        lab = a.get_actor_label()
        c = _item(a)
        if lab == CONSOLE_LABEL or (c and c.get_editor_property('counts_on_manifest')):
            _log('%s at %s rot %s%s' % (lab, a.get_actor_location(), a.get_actor_rotation(),
                 ', %s mask %s' % (c.get_editor_property('manifest_id'), c.get_editor_property('run_type_mask')) if c else ''))
    hold = _hold_zone(acts)
    _log('hold zone %s: bUsePoppedTieDown %s, TieDownRelative %s' % (hold.get_actor_label() if hold else 'MISSING',
         hold.get_editor_property('use_popped_tie_down') if hold else '-', hold.get_editor_property('tie_down_relative') if hold else '-'))
    _log('consoles: %d' % sum(1 for a in acts if a.get_class().get_name() == 'DispatchConsole'))


if __name__ == '__main__':
    import sys
    if 'report' in sys.argv[1:]:
        report()
        clearance()
    elif 'clearance' in sys.argv[1:]:
        clearance()
    elif 'move' in sys.argv[1:]:
        move()
    else:
        place()
    _write()
