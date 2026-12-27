# Pillbox P1 placement (Docs/RewardLoop_Plan.md section 12 "Pillbox build spec", Docs/Pillbox_Plan.md), gameplay-coder.
# Run in the editor on each ship level that has the pillbox cap (Lvl_CargoRun, Lvl_PassengerRun, any level built by
# Tools/Tests/eva/layout_place.py):
#   Tools/Tests/bridge_runpy.sh Tools/Tests/flight/place_pillbox.py 120
# Finds the cap (a StaticMeshActor with SM_ShipExt_PillboxCap, normally EVA_ShipExt_PillboxCap at HF (1500, 0, 370) =
# world (0, -1900, 405), yaw -90) and puts one APillboxTurret labelled PB_PillboxTurret on the cap's transform (folder
# Ship/Pillbox). Idempotent: an existing PB_PillboxTurret is moved, extra turrets are deleted. The cap and the cabin's
# ceiling hatch stay in the level: the turret hides them itself while UPG_Pillbox is fitted. Does not save (save the level
# after checking the log).
import unreal

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
LABEL = 'PB_PillboxTurret'
CAP_MESH = 'SM_ShipExt_PillboxCap'
# Fallback when a level has no cap: the layout's HF (1500, 0, 370) -> world (HF Y, -400 - HF X, HF Z + 35), yaw -90
FALLBACK_LOC = unreal.Vector(0.0, -1900.0, 405.0)
FALLBACK_ROT = unreal.Rotator(roll=0.0, pitch=0.0, yaw=-90.0)


def out(s):
    unreal.log('[place_pillbox] ' + s)


cap = None
turrets = []
for a in eas.get_all_level_actors():
    if isinstance(a, unreal.PillboxTurret):
        turrets.append(a)
    elif isinstance(a, unreal.StaticMeshActor):
        sm = a.static_mesh_component.static_mesh
        if sm is not None and sm.get_name() == CAP_MESH:
            cap = a

if cap is not None:
    loc, rot = cap.get_actor_location(), cap.get_actor_rotation()
    out('cap %s at %s yaw %.1f' % (cap.get_actor_label(), loc, rot.yaw))
else:
    loc, rot = FALLBACK_LOC, FALLBACK_ROT
    out('no %s in this level: using the layout spot %s yaw -90' % (CAP_MESH, loc))

keep = None
for t in turrets:
    if keep is None and t.get_actor_label() == LABEL:
        keep = t
for t in turrets:
    if keep is None:
        keep = t
    elif t != keep:
        out('deleted extra turret %s' % t.get_actor_label())
        eas.destroy_actor(t)

if keep is None:
    keep = eas.spawn_actor_from_class(unreal.PillboxTurret, loc, rot)
    out('spawned %s' % LABEL)
keep.set_actor_label(LABEL)
keep.set_folder_path('Ship/Pillbox')
keep.set_actor_location_and_rotation(loc, rot, False, False)
out('%s at %s yaw %.1f (level not saved)' % (LABEL, keep.get_actor_location(), keep.get_actor_rotation().yaw))
