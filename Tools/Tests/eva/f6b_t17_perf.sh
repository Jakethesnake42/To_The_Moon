#!/bin/bash
# F6b round 4: frame time inside vs outside, with the EVA job timers (ttm.Eva.PerfLog 1, "[EVA] Perf" every 5 s) and
# an FPS chart per window (StartFPSChart/StopFPSChart: GameThread vs GPU; stat unit does not draw in the bridge's PIE
# windows). MANUAL at throttle 0 (lmanual); the ship still coasts in to Docking about 57 s after Cruise, so keep INSIDE
# plus the outside window under about 50 s. INSIDE=1 (default) measures inside first; VARIANT=base|ccd0|guard0 sets
# ttm.Eva.PlateCCD 0 / PlateHullGuard 0 for the outside window. SECS per window (default 20). Shots: f6b4_perf_inside,
# f6b4_perf_out_<variant>. The cvars go back to 1 at the end. Since round 4 the harness's own keep-aimed look no longer
# costs about 10 ms a frame (cargo_driver.pcs() caches the PIE controllers).
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
[ "${SKIPGO:-0}" = "1" ] || lmanual >/dev/null
loadf6b
SECS=${SECS:-20}; HALF=$((SECS / 2)); REST=$((SECS - HALF + 2))
M=$(mark); echo "MARK $M"
$B "server|ttm.Eva.PerfLog 1"; sleep 0.3
$B "server|StartFPSChart"; sleep 0.3
window() { echo "$1 $(mark)"; $B "server|StopFPSChart"; sleep 0.3; $B "server|StartFPSChart"; py "f6b.perf($SECS.0, '$1')"; sleep $HALF; capl $2; sleep $REST; }
[ "${INSIDE:-1}" = 1 ] && window P4_INSIDE f6b4_perf_inside
# VARIANT: base (default), ccd0 (ttm.Eva.PlateCCD 0) or guard0 (PlateCCD 0 and PlateHullGuard 0)
case "${VARIANT:-base}" in
  ccd0) $B "server|ttm.Eva.PlateCCD 0";;
  guard0) $B "server|ttm.Eva.PlateCCD 0" "server|ttm.Eva.PlateHullGuard 0";;
esac; sleep 0.3
$B "client|EvaSuit on" "server|EvaSuit on"; sleep 1.5; $B "client|EvaOut"; sleep 1.0; $B "server|EvaOut"; sleep 1.2
py "f6b.stand('client','CabinPort',95,0,0)"; sleep 0.5; py "f6b.look('client','CabinPort')"
py "f6b.stand('server','CabinPort',260,60,-120)"; sleep 0.5; py "f6b.look('server','CabinPort')"; sleep 1.5
window P4_OUT_${VARIANT:-base} f6b4_perf_out_${VARIANT:-base}
py "f6b.log('P4 where: server y %.0f, client y %.0f' % (d.server_pawn('server').get_actor_location().y, d.server_pawn('client').get_actor_location().y))"
$B "server|ttm.Eva.PlateCCD 1" "server|ttm.Eva.PlateHullGuard 1"; sleep 0.3
$B "server|ttm.Eva.PerfLog 0" "server|StopFPSChart"; sleep 1.5
# FPS chart per window (engine-wide: GameThread vs GPU), the frame dt summary, and the server world's EVA timer totals
tail -n +$M $LOG | grep -a "P4 where\|P4_.* frame dt\|FPS average\|Average GameThread\|Average GPU\|\[EVA\] Perf" | grep -v "belts 0.000" | sed 's/: belts.*all EVA job physics/: ... all EVA job physics/' | cut -c30-300
