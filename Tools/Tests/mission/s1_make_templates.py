# Switch-on S1 (Docs/SwitchOn_Plan.md 4.1), gameplay-coder: the asteroid field in real runs.
#   1. /Game/Cargo/DA_Mission_Cargo: a NEW UMissionTemplate (not a copy of DA_Mission_Passenger), RunType Cargo, an EMPTY
#      Phases list (the director then builds UMissionTemplate::MakeDefaultPhases(Cargo), so no phase numbers are copied
#      into the asset to go stale), every other property at its code default, AsteroidField.bEnabled on and FieldStartM 2800.
#   2. It goes in BP_FirstPersonGameMode's MissionTemplates (the rest kept; never twice).
#   3. AsteroidField.bEnabled on and FieldStartM 2800 in /Game/Passengers/DA_Mission_Passenger and DA_Mission_Mixed,
#      nothing else changed.
# Struct properties come back from get_editor_property as copies: change the copy, then set the whole struct back.
# Re-runnable: an existing DA_Mission_Cargo is kept (its flag is set again), the list is not duplicated.
# The editor must be CLOSED (headless) or this runs in it with py "<this file>":
#   "C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" ^
#     "C:/Users/Mulli/Projects/To_the_Moon/ToTheMoon.uproject" -run=pythonscript ^
#     -script="C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mission/s1_make_templates.py" -unattended -nop4 -nosplash
# Prints S1TEMPLATES lines (and writes them to Saved/S1Templates.txt).
import unreal

CARGO_DIR = '/Game/Cargo'
CARGO_NAME = 'DA_Mission_Cargo'
CARGO = CARGO_DIR + '/' + CARGO_NAME
FIELD_ON = ['/Game/Passengers/DA_Mission_Passenger', '/Game/Passengers/DA_Mission_Mixed']
GM = '/Game/FirstPerson/Blueprints/BP_FirstPersonGameMode'
eal = unreal.EditorAssetLibrary
log = []
# The field's start, metres into Cruise. The code default 1200 (10 s on AUTO) wakes the rocks 1000 m short of it, 1.7 s
# into Cruise, so Gibby's field call came at once. 2800 wakes them 15 s in (the plan's "about 10-30 s into it"), reaches
# them at 23 s and passes them about 46 s in, inside the cargo 90 s and passenger 120 s legs [Claude, 25 Dec 2026].
FIELD_START_M = 2800.0


def field_on(da):
    """Sets AsteroidField.bEnabled and FieldStartM on a template (the struct round trip). Returns (flag, start) read back."""
    spec = da.get_editor_property('AsteroidField')
    spec.set_editor_property('bEnabled', True)
    spec.set_editor_property('FieldStartM', FIELD_START_M)
    da.set_editor_property('AsteroidField', spec)
    back = da.get_editor_property('AsteroidField')
    return (back.get_editor_property('bEnabled'), back.get_editor_property('FieldStartM'))


# ---- 1. DA_Mission_Cargo
if eal.does_asset_exist(CARGO):
    cargo = unreal.load_asset(CARGO)
    log.append(f'{CARGO} exists: kept')
else:
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.MissionTemplate)
    cargo = unreal.AssetToolsHelpers.get_asset_tools().create_asset(CARGO_NAME, CARGO_DIR, unreal.MissionTemplate, factory)
    log.append(f'{CARGO} created')
if cargo is None:
    log.append(f'FAIL {CARGO}: not created')
else:
    cargo.set_editor_property('RunType', unreal.MissionRunType.CARGO)
    cargo.set_editor_property('Phases', [])
    on = field_on(cargo)
    ok = eal.save_loaded_asset(cargo, only_if_is_dirty=False)
    log.append(f'{CARGO}: RunType {cargo.get_editor_property("RunType")}, Phases {len(cargo.get_editor_property("Phases"))} '
               f'(empty: the director uses MakeDefaultPhases), ContractName "{cargo.get_editor_property("ContractName")}", '
               f'field {on}, saved {ok}')

# ---- 2. The game mode's list
bp = unreal.load_asset(GM)
if bp is None or cargo is None:
    log.append(f'FAIL {GM}: not loaded (or no cargo template)')
else:
    cdo = unreal.get_default_object(bp.generated_class())
    cur = list(cdo.get_editor_property('MissionTemplates'))
    if any(t and t.get_path_name() == cargo.get_path_name() for t in cur):
        log.append('DA_Mission_Cargo already in MissionTemplates')
    else:
        # one template per run type: a stray cargo template would be found first
        others = [t.get_path_name() for t in cur if t and t.get_editor_property('RunType') == unreal.MissionRunType.CARGO]
        if others:
            log.append(f'NOTE other cargo templates already listed: {others} (the first listed wins; check FindMissionTemplate)')
        cur.append(cargo)
        cdo.set_editor_property('MissionTemplates', cur)
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    ok = eal.save_asset(GM, only_if_is_dirty=False)
    cdo = unreal.get_default_object(unreal.load_asset(GM).generated_class())
    log.append(f'{GM} saved {ok}; MissionTemplates {[t.get_path_name() if t else None for t in cdo.get_editor_property("MissionTemplates")]}')

# ---- 3. The field on in the passenger and mixed templates
for path in FIELD_ON:
    da = unreal.load_asset(path) if eal.does_asset_exist(path) else None
    if da is None:
        log.append(f'FAIL {path}: missing')
        continue
    phases = len(da.get_editor_property('Phases'))
    on = field_on(da)
    ok = eal.save_loaded_asset(da, only_if_is_dirty=False)
    log.append(f'{path}: field {on} ({phases} phases kept), saved {ok}')

out = '\n'.join('S1TEMPLATES ' + line for line in log)
unreal.log_warning(out)
with open(unreal.Paths.project_saved_dir() + 'S1Templates.txt', 'w') as f:
    f.write(out + '\n')
