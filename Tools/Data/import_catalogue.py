# Import Data/Catalogue.csv as the DataTable /Game/Data/DT_Catalogue (reward loop R2, Docs/RewardLoop_Plan.md "R2 build
# spec", Must 3). economy-designer owns the CSV; this only copies it in. Re-run after every CSV change.
# Headless (editor closed):
#   "C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" ^
#     "C:/Users/Mulli/Projects/To_the_Moon/ToTheMoon.uproject" -run=pythonscript ^
#     -script="C:/Users/Mulli/Projects/To_the_Moon/Tools/Data/import_catalogue.py" -unattended -nop4 -nosplash
# In the editor:  py "C:/Users/Mulli/Projects/To_the_Moon/Tools/Data/import_catalogue.py"
#
# The row struct is C++ (gameplay-coder): ROW_STRUCT below, an FTableRowBase whose members match the CSV header after
# the first column (Id is the row name): Name, Kind, Currency, Price, UnlockType, UnlockCount, Requires, Removes,
# Status, InShop, the Wish Book page copy Pitch, WhatItDoes, FinePrint and (Pillbox P3) UnlockNote, Gibby's aside after the
# ledger's NEW IN THE CATALOGUE line (FString; blank = the code's stand-in or none; quote a
# cell that holds a comma). Enum members must use the CSV's spellings as their UENUM names. Without the struct the script writes
# an ERROR to the report and changes nothing. If the struct of an existing DT_Catalogue differs, the table is rebuilt.
# Writes Tools/Data/import_report_Catalogue.txt (row count, the InShop rows, how many rows fill each copy column, any
# CSV problems UE reports).
import csv
import os
import unreal

PROJECT = 'C:/Users/Mulli/Projects/To_the_Moon'
CSV = PROJECT + '/Data/Catalogue.csv'
DST_DIR, DST_NAME = '/Game/Data', 'DT_Catalogue'
ROW_STRUCT = '/Script/ToTheMoon.CatalogueRow'            # FCatalogueRow, Source/ToTheMoon/Company/Catalogue.h
REPORT = PROJECT + '/Tools/Data/import_report_Catalogue.txt'
EXPECTED = ['Id', 'Name', 'Kind', 'Currency', 'Price', 'UnlockType', 'UnlockCount', 'Requires', 'Removes', 'Status',
            'InShop', 'Pitch', 'WhatItDoes', 'FinePrint', 'UnlockNote']
COPY = ['Pitch', 'WhatItDoes', 'FinePrint', 'UnlockNote']  # the page copy and the ledger's unlock aside: FString, blank allowed

log = []
eal = unreal.EditorAssetLibrary
struct = unreal.load_object(None, ROW_STRUCT)
if struct is None:
    log.append(f'ERROR row struct {ROW_STRUCT} not found: gameplay-coder adds FCatalogueRow (an FTableRowBase matching '
               f'the CSV header) and builds the Editor target, then re-run. Nothing changed.')
else:
    with open(CSV, newline='', encoding='utf-8') as f:
        rows = list(csv.DictReader(f))
    header = list(rows[0].keys()) if rows else []
    log.append(f'CSV {CSV}: {len(rows)} rows, columns {header}')
    lack = [c for c in EXPECTED if c not in header]
    extra = [c for c in header if c not in EXPECTED]
    if lack:
        log.append(f'WARNING CSV lacks columns {lack}: their struct members stay at their defaults')
    if extra:
        log.append(f'WARNING CSV columns not in this script\'s list {extra}: UE ignores any the struct does not have')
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
    ok = unreal.DataTableFunctionLibrary.fill_data_table_from_csv_file(dt, CSV)
    names = [str(n) for n in unreal.DataTableFunctionLibrary.get_data_table_row_names(dt)]
    log.append(f'{path}: fill from CSV {ok}, {len(names)} rows (CSV {len(rows)}){"" if len(names) == len(rows) else "  MISMATCH"}')
    missing = [r['Id'] for r in rows if r['Id'] not in names]
    if missing:
        log.append(f'ERROR rows missing after the fill: {missing}')
    for c in COPY:                                       # did the copy reach the table (not only the CSV)?
        if c not in header:
            continue
        try:
            vals = [str(v) for v in unreal.DataTableFunctionLibrary.get_data_table_column_as_string(dt, c)]
            if len(vals) == len(names) + 1:              # UE puts the column title first
                vals = vals[1:]
        except Exception as e:                           # the struct lacks the member, or an older UE API
            log.append(f'WARNING column {c}: could not read it back from the table ({e})')
            continue
        n_csv = sum(1 for r in rows if (r.get(c) or '').strip())
        n_dt = sum(1 for v in vals if v.strip())
        log.append(f'column {c}: {n_dt} rows filled in the table, {n_csv} in the CSV'
                   f'{"" if n_dt == n_csv else "  MISMATCH (is the member in FCatalogueRow and the Editor built?)"}')
    shop = [r['Id'] + ' (' + r['Price'] + ')' for r in rows if r.get('InShop', '0').strip() == '1']
    log.append(f'InShop = 1: {shop}')
    log.append(f'saved {eal.save_loaded_asset(dt, only_if_is_dirty=False)}')
out = '\n'.join(log)
unreal.log_warning('Catalogue import:\n' + out)
os.makedirs(os.path.dirname(REPORT), exist_ok=True)
with open(REPORT, 'w') as f:
    f.write(out + '\n')
