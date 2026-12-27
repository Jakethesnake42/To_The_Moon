# Switch-on S3 (Docs/SwitchOn_Plan.md 6.2 and 6.4), gameplay-coder: the Dispatch Console's card fields on the three
# mission templates. Sets, on each, ContractName, CrewAdvice, AboardText, BestCrewSize, UnlockRecordKey and UnlockCount;
# nothing else is touched. The code has the same text as run-type defaults (UMissionTemplate::GetCrewAdvice etc.), so the
# game is right before this runs; this makes the assets say it, so a designer can change it there.
#   /Game/Cargo/DA_Mission_Cargo            FREIGHT      "Gibby Freight 001"   open from the start
#   /Game/Passengers/DA_Mission_Passenger   PASSENGERS   "Depot Shuttle 001"   RunsCompleted 1
#   /Game/Passengers/DA_Mission_Mixed       COMBO        "Depot Combo 001"     PassengerRunsCompleted 1
# Re-runnable (it sets, never appends). The editor must be CLOSED (headless) or this runs in it with py "<this file>":
#   "C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" ^
#     "C:/Users/Mulli/Projects/To_the_Moon/ToTheMoon.uproject" -run=pythonscript ^
#     -script="C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/mission/s3_fill_templates.py" -unattended -nop4 -nosplash
# Prints S3TEMPLATES lines (and writes them to Saved/S3Templates.txt).
import unreal

eal = unreal.EditorAssetLibrary
log = []

# The card text rules (UMissionTemplate::CheckDispatchText): name 22 characters, aboard 30, advice 61 (two lines of 30).
TEMPLATES = [
    ('/Game/Cargo/DA_Mission_Cargo', unreal.MissionRunType.CARGO, 'Gibby Freight 001', 'Any crew. Easiest solo.',
     '4 crates: 1 fragile, 1 heavy', 1, 'None', 0),
    ('/Game/Passengers/DA_Mission_Passenger', unreal.MissionRunType.PASSENGER, 'Depot Shuttle 001',
     'Best with 2+: someone flies, someone serves.', '4 passengers and their bags', 2, 'RunsCompleted', 1),
    ('/Game/Passengers/DA_Mission_Mixed', unreal.MissionRunType.MIXED, 'Depot Combo 001',
     'Best with 3-4: the biggest job Gibby has.', '3 crates and 4 passengers', 3, 'PassengerRunsCompleted', 1),
]

for path, run_type, name, advice, aboard, heads, unlock_key, unlock_count in TEMPLATES:
    da = unreal.load_asset(path) if eal.does_asset_exist(path) else None
    if da is None:
        log.append(f'FAIL {path}: missing')
        continue
    if da.get_editor_property('RunType') != run_type:
        log.append(f'FAIL {path}: RunType {da.get_editor_property("RunType")}, want {run_type} (not changed)')
        continue
    for prop, value in (('ContractName', unreal.Text(name)), ('CrewAdvice', unreal.Text(advice)), ('AboardText', unreal.Text(aboard)),
                        ('BestCrewSize', heads), ('UnlockRecordKey', unlock_key), ('UnlockCount', unlock_count)):
        da.set_editor_property(prop, value)
    for text, limit, what in ((name, 22, 'name'), (aboard, 30, 'aboard'), (advice, 61, 'advice')):
        if len(text) > limit:
            log.append(f'NOTE {path}: the {what} is {len(text)} characters (card rule {limit})')
    ok = eal.save_loaded_asset(da, only_if_is_dirty=False)
    back = [str(da.get_editor_property(p)) for p in ('ContractName', 'CrewAdvice', 'AboardText', 'BestCrewSize', 'UnlockRecordKey', 'UnlockCount')]
    log.append(f'{path}: {" | ".join(back)}, phases {len(da.get_editor_property("Phases"))} kept, saved {ok}')

out = '\n'.join('S3TEMPLATES ' + line for line in log)
unreal.log_warning(out)
with open(unreal.Paths.project_saved_dir() + 'S3Templates.txt', 'w') as f:
    f.write(out + '\n')
