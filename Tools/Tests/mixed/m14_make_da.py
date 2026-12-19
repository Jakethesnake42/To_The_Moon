# Mixed runs 14a: make /Game/Passengers/DA_Mission_Mixed by duplicating DA_Mission_Passenger (Docs/MixedRuns_Plan.md,
# "14a code, as built" field table). Does NOT add it to the game mode (test 1 runs on code defaults first).
import unreal

SRC = '/Game/Passengers/DA_Mission_Passenger'
DST = '/Game/Passengers/DA_Mission_Mixed'
P = unreal.MissionPhase
PHASES = [(P.BOARDING, 220, 250, 0), (P.PREFLIGHT_CHECKS, 90, 150, 0), (P.LAUNCH, 0, 0, 0), (P.TICKET_CHECK, 0, 0, 60),
          (P.CRUISE, 0, 0, 120), (P.IN_FLIGHT_EVENTS, 0, 0, 30), (P.ARRIVAL, 0, 0, 0), (P.CARGO_UNLOAD, 240, 250, 0),
          (P.SHORE_LEAVE, 300, 200, 0), (P.REFUEL, 120, 100, 0), (P.PAYOUT, 0, 0, 0)]

eal = unreal.EditorAssetLibrary
if eal.does_asset_exist(DST):
    out('REFUSE: %s exists' % DST)
else:
    da = eal.duplicate_asset(SRC, DST)
    da.set_editor_property('RunType', unreal.MissionRunType.MIXED)
    da.set_editor_property('ContractName', 'Depot Combo 001')
    da.set_editor_property('ContractPayMultiplier', 0.85)
    da.set_editor_property('StowawayCount', 0)
    da.set_editor_property('BlowoutChance', 0.5)
    rows = []
    for ph, t, lf, au in PHASES:
        e = unreal.MissionPhaseEntry()
        e.set_editor_property('Phase', ph)
        e.set_editor_property('TimerSeconds', float(t))
        e.set_editor_property('LateFee', lf)
        e.set_editor_property('AutoAdvanceSeconds', float(au))
        rows.append(e)
    da.set_editor_property('Phases', rows)
    out('saved %s: %s' % (DST, eal.save_asset(DST, only_if_is_dirty=False)))
