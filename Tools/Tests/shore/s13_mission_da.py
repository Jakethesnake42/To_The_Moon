# Stage 13 (Docs/PassengerExtras_Plan.md section 3 "Code hooks"): DA_Mission_Passenger's Shore Leave phase becomes the
# real one: 300 s soft timer, late fee 200, no auto-advance (the "All aboard!" rule moves it on). Saves the asset.
#   Tools/Tests/bridge_runpy.sh C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/shore/s13_mission_da.py 60
import unreal
P = '/Game/Passengers/DA_Mission_Passenger'
da = unreal.load_asset(P)
phases = list(da.get_editor_property('phases'))
for e in phases:
    if str(e.get_editor_property('phase')).endswith('SHORE_LEAVE') or 'ShoreLeave' in str(e):
        e.set_editor_property('timer_seconds', 300.0)
        e.set_editor_property('late_fee', 200)
        e.set_editor_property('auto_advance_seconds', 0.0)
        out('ShoreLeave -> %s' % e)
da.set_editor_property('phases', phases)
ok = unreal.EditorAssetLibrary.save_asset(P, only_if_is_dirty=False)
out('saved %s: %s' % (P, ok))
for e in unreal.load_asset(P).get_editor_property('phases'):
    if 'ShoreLeave' in str(e):
        out('reloaded %s' % e)
