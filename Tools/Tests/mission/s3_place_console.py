"""Switch-on S3 placement (Docs/SwitchOn_Plan.md 6.1, 6.7 and 4.2), for editor-operator. In /Game/Maps/Test/Lvl_PassengerRun:
  1. the Gibby Dispatch Console (ADispatchConsole, label S3_DispatchConsole) on the Gate 3 deck beside the OPEN THE GATE
     lever (R2_GateLever at (-210, 870, 35) yaw -90 in r2_place.py): at CONSOLE, its front (+X) toward the deck, 230 cm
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
(then it calls place() itself; -script="<this file> report" runs report()). Lines also go to Saved/S3Place.txt. Logs [S3P] lines; s.report() lists what is there.
Not run by gameplay-coder: check the console sits flat on the deck (top z 35), clear of the lever's swing and the rail,
and that C-02's spot in the passenger level is free (the script warns when another crate is within 60 cm)."""
import unreal

CARGO_MAP = '/Game/Maps/Test/Lvl_CargoRun'
PAX_MAP = '/Game/Maps/Test/Lvl_PassengerRun'
CONSOLE = ((-440.0, 880.0, 35.0), -90.0)   # the console's pivot (front centre at floor level) and yaw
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
    else:
        place()
    _write()
