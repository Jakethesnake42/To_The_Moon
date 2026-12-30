# Import Data/Milestone5_Rewards.csv as the DataTable /Game/Data/DT_Milestone5_Rewards (Pillbox P2, gameplay-coder;
# Company/RewardsTuning.h). economy-designer owns the CSV; this only copies it in. Re-run after every CSV change.
# Headless (editor closed):
#   "C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" ^
#     "C:/Users/Mulli/Projects/To_the_Moon/ToTheMoon.uproject" -run=pythonscript ^
#     -script="C:/Users/Mulli/Projects/To_the_Moon/Tools/Data/import_rewards.py" -unattended -nop4 -nosplash
# In the editor:  py "C:/Users/Mulli/Projects/To_the_Moon/Tools/Data/import_rewards.py"
#
# The CSV's first column is "system" (repeated), so UE can't use it as the row name: this writes a copy in
# Saved/ with the columns Name,System,Value,Unit (the row name is the CSV's "name", e.g. Pillbox.BoltsPerSecond) and fills
# the table from that. Row struct: FRewardsTuningRow (System, Value float, Unit). Rows whose value is not a number are
# left out and listed. Without the struct (Editor not built) the script writes an ERROR and changes nothing.
# Writes Tools/Data/import_report_Rewards.txt (row count, the Pillbox rows and values, problems).
import csv
import os
import unreal

PROJECT = 'C:/Users/Mulli/Projects/To_the_Moon'
CSV = PROJECT + '/Data/Milestone5_Rewards.csv'
TMP = PROJECT + '/Saved/Data/Milestone5_Rewards_rows.csv'
DST_DIR, DST_NAME = '/Game/Data', 'DT_Milestone5_Rewards'
ROW_STRUCT = '/Script/ToTheMoon.RewardsTuningRow'       # FRewardsTuningRow, Source/ToTheMoon/Company/RewardsTuning.h
REPORT = PROJECT + '/Tools/Data/import_report_Rewards.txt'

log = []
eal = unreal.EditorAssetLibrary
struct = unreal.load_object(None, ROW_STRUCT)
if struct is None:
    log.append(f'ERROR row struct {ROW_STRUCT} not found: build the Editor target (FRewardsTuningRow), then re-run. '
               f'Nothing changed.')
else:
    with open(CSV, newline='', encoding='utf-8') as f:
        rows = list(csv.DictReader(f))
    log.append(f'CSV {CSV}: {len(rows)} rows')
    kept, skipped, seen = [], [], set()
    for r in rows:
        name = (r.get('name') or '').strip()
        value = (r.get('value') or '').strip()
        try:
            v = float(value)
        except ValueError:
            skipped.append(f'{name}={value!r}')
            continue
        if not name or name in seen:
            skipped.append(f'{name or "(no name)"} (duplicate or blank)')
            continue
        seen.add(name)
        kept.append({'Name': name, 'System': (r.get('system') or '').strip(), 'Value': repr(v), 'Unit': (r.get('unit') or '').strip()})
    if skipped:
        log.append(f'WARNING left out (not a number, blank or a duplicate): {skipped}')
    os.makedirs(os.path.dirname(TMP), exist_ok=True)
    with open(TMP, 'w', newline='', encoding='utf-8') as f:
        w = csv.DictWriter(f, fieldnames=['Name', 'System', 'Value', 'Unit'])
        w.writeheader()
        w.writerows(kept)
    path = f'{DST_DIR}/{DST_NAME}'
    dt = unreal.load_asset(path) if eal.does_asset_exist(path) else None
    if dt is not None and dt.get_editor_property('row_struct') != struct:
        log.append(f'{path} had row struct {dt.get_editor_property("row_struct")}: rebuilt with {ROW_STRUCT}')
        eal.delete_asset(path)
        dt = None
    if dt is None:
        fac = unreal.DataTableFactory()
        fac.set_editor_property('struct', struct)
        dt = unreal.AssetToolsHelpers.get_asset_tools().create_asset(DST_NAME, DST_DIR, unreal.DataTable, fac)
    ok = unreal.DataTableFunctionLibrary.fill_data_table_from_csv_file(dt, TMP)
    names = [str(n) for n in unreal.DataTableFunctionLibrary.get_data_table_row_names(dt)]
    log.append(f'{path}: fill from CSV {ok}, {len(names)} rows (kept {len(kept)}){"" if len(names) == len(kept) else "  MISMATCH"}')
    missing = [k['Name'] for k in kept if k['Name'] not in names]
    if missing:
        log.append(f'ERROR rows missing after the fill: {missing}')
    try:
        vals = [str(v) for v in unreal.DataTableFunctionLibrary.get_data_table_column_as_string(dt, 'Value')]
        if len(vals) == len(names) + 1:                  # UE puts the column title first
            vals = vals[1:]
        pill = [f'{n}={v}' for n, v in zip(names, vals) if n.startswith('Pillbox.')]
        log.append(f'Pillbox rows in the table: {pill}')
    except Exception as e:
        log.append(f'WARNING could not read the Value column back ({e})')
    log.append(f'saved {eal.save_loaded_asset(dt, only_if_is_dirty=False)}')
out = '\n'.join(log)
unreal.log_warning('Rewards import:\n' + out)
os.makedirs(os.path.dirname(REPORT), exist_ok=True)
with open(REPORT, 'w') as f:
    f.write(out + '\n')
