# R2 round copy of vitals/r5_lib.sh with the client body name in SB (after a reconnect it is not _C_1)
# V5 recheck helpers (source after v5_lib.sh and names.sh)
SP=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals/settle_peaks.py
DATA=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/Vitals5/data
rest() { local M=$(mark); v5py "m=v5.body('server','${SB:-BP_FirstPersonCharacter_C_1}').get_editor_property('mesh'); p=m.get_socket_location('pelvis'); h=m.get_socket_location('head'); v5.log('REST $1 pelvis (%.0f,%.0f,%.0f) head (%.0f,%.0f,%.0f)' % (p.x,p.y,p.z,h.x,h.y,h.z))"; sleep 0.6; tail -n +$M $LOG | grep -a "\[V5\] REST" | cut -c40-200; }
# standkill <tag>: client stands at (30,-700), host watches, Kill, settle CSV, shots
standkill() {
  $B "server|Revive $C"; sleep 3
  py "d.teleport('client',30,-700,90); d.teleport('server',160,-520,0)"; sleep 2.5; py "d._lookers.clear(); d.look_at('server',(30,-700,60))"; sleep 0.5
  local M=$(mark); v5py "v5.settle('$1','${SB:-BP_FirstPersonCharacter_C_1}',4.5)"; $B "server|Kill $C"; sleep 2.0; rend Server; rend "Client 1"; cap5 $1_rest; sleep 3
  tail -n +$M $LOG | grep -a "SETTLE" | cut -c40-250; python $SP $DATA/$1_server.csv $DATA/$1_client.csv; rest $1
}
# runblack <tag>: vented hold, client sprints +y from (0,-1400), Blackout mid-run, settle CSV, shots, revive
runblack() {
  $B "server|Revive $C"; sleep 3; $B "server|EvaCycle open force"; sleep 3
  for n in $H $C; do $B "server|VitalsSet Air 100 $n"; done; $B "server|SuitAir 0 $C"
  py "d.teleport('client',0,-1450,90); d.teleport('server',-150,-760,180)"; sleep 2; py "d.set_view('client',0,90); d._lookers.clear(); d.look_at('server',(0,-930,50))"; sleep 0.5
  $B "server|VitalsGod off"; sleep 1
  py "d.key('client','LeftShift',2.0); d.key('client','W',2.0)"; sleep ${RUNT:-0.9}
  local M=$(mark); v5py "v5.settle('$1','${SB:-BP_FirstPersonCharacter_C_1}',4.5)"; $B "server|Blackout $C"; sleep 2.0; rend Server; rend "Client 1"; cap5 $1_rest; sleep 3; rest $1
  $B "server|VitalsGod on"; sleep 0.3
  tail -n +$M $LOG | grep -a "SETTLE\|BLACKED\|woke" | grep -av "Bridge\|Cmd:" | cut -c40-250; python $SP $DATA/$1_server.csv $DATA/$1_client.csv
  $B "server|Revive $C"
}
# runkill <tag>: client sprints +y from (0,-1450) in the hold, Kill mid-run (at Earth a Blackout wakes at once: air is
# back), settle CSV, shots, revive
runkill() {
  $B "server|Revive $C"; sleep 3
  py "d.teleport('client',0,-1450,90); d.teleport('server',-150,-760,180)"; sleep 2; py "d.set_view('client',0,90); d._lookers.clear(); d.look_at('server',(0,-930,50))"; sleep 0.5
  py "d.key('client','LeftShift',2.0); d.key('client','W',2.0)"; sleep ${RUNT:-0.9}
  local M=$(mark); v5py "v5.settle('$1','${SB:-BP_FirstPersonCharacter_C_1}',4.5)"; $B "server|Kill $C"; sleep 2.0
  v5py "m=v5.body('server','${SB:-BP_FirstPersonCharacter_C_1}').get_editor_property('mesh'); q=m.get_socket_location('pelvis'); d.teleport('server',q.x+170,q.y+120); d.look_at('server',(q.x,q.y,q.z-10))"; sleep 1.0; rend Server; rend "Client 1"; cap5 $1_rest; sleep 3; rest $1
  tail -n +$M $LOG | grep -a "SETTLE" | grep -av "Bridge\|Cmd:" | cut -c40-250; python $SP $DATA/$1_server.csv $DATA/$1_client.csv
  $B "server|Revive $C"
}
# fallburst <tag> stand|run: like standkill/runkill with a 12-frame burst (200 ms) of the host's view from the Kill on,
# into Saved/Shots/RewardR2/falls/<tag>_NN.png
fallburst() {
  local FD=C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/RewardR2/falls
  $B "server|Revive $C"; sleep 3
  if [ "$2" = run ]; then
    py "d.teleport('client',0,-1450,90); d.teleport('server',170,-760,180)"; sleep 2; py "d.set_view('client',0,90); d._lookers.clear(); d.look_at('server',(0,-1000,60),keep=True)"; sleep 0.5
    py "d.key('client','LeftShift',2.0); d.key('client','W',2.0)"; sleep ${RUNT:-0.9}
  else
    py "d.teleport('client',30,-700,90); d.teleport('server',190,-520,0)"; sleep 2.5; py "d._lookers.clear(); d.look_at('server',(30,-700,60),keep=True)"; sleep 0.5
  fi
  local M=$(mark); v5py "v5.settle('$1','${SB:-BP_FirstPersonCharacter_C_1}',4.5)"
  (powershell -NoProfile -ExecutionPolicy Bypass -File "C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals/burst_capture.ps1" -OutDir "$FD" -Prefix "$1" -Match Server -Count 12 -IntervalMs 200 > /dev/null &)
  $B "server|Kill $C"; sleep 4.0; rest $1
  tail -n +$M $LOG | grep -a "SETTLE" | grep -av "Bridge\|Cmd:" | cut -c40-250; python $SP $DATA/$1_server.csv $DATA/$1_client.csv
  py "d._lookers.clear()"; $B "server|Revive $C"
}
