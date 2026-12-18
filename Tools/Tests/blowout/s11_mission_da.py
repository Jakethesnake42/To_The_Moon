# Stage 11 (Docs/PassengerExtras_Plan.md section 4): DA_Mission_Passenger's In-flight Events phase lasts 30 s (the
# blowout's window; the asset still carried the old 1 s blip, which overrides the C++ default). BlowoutChance stays 0.5.
#   Tools/Tests/bridge_runpy.sh C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/blowout/s11_mission_da.py 60
import unreal
P = '/Game/Passengers/DA_Mission_Passenger'
da = unreal.load_asset(P)
phases = list(da.get_editor_property('phases'))
for e in phases:
    if 'InFlightEvents' in str(e):
        e.set_editor_property('auto_advance_seconds', 30.0)
        out('InFlightEvents -> %s' % e)
da.set_editor_property('phases', phases)
out('blowout_chance %s' % da.get_editor_property('blowout_chance'))
ok = unreal.EditorAssetLibrary.save_asset(P, only_if_is_dirty=False)
out('saved %s: %s' % (P, ok))
for e in unreal.load_asset(P).get_editor_property('phases'):
    if 'InFlightEvents' in str(e) or 'ShoreLeave' in str(e):
        out('reloaded %s' % e)
