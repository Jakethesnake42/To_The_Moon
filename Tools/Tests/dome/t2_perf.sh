#!/bin/bash
# Dome terminal T2 performance A/B (2P PIE at the depot, lag set): both crew in the dome looking at the pylon; frame
# times and stat gpu with the dome kit shown, then hidden by component visibility (t2.dtvis), then shown again.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/dome/t2_lib.sh
loadt2
M=$(mark)
t "d._lookers.clear(); d.teleport('server', 0, 1900, 90); d.teleport('client', 0, 1800, 90)" 0.8
t "d.teleport('server', 0, 2300, 90); d.look_at('server', (0, 3200, 400), keep=True)" 0.8
t "d.teleport('client', 600, 2500, 135); d.look_at('client', (0, 3200, 400), keep=True)" 1.5
for pass in shown hidden shown2; do
  [ "$pass" = "hidden" ] && t "t2.dtvis(False, 'B')" 1
  [ "$pass" = "shown2" ] && t "t2.dtvis(True, 'A2')" 1
  sleep 2; t "t.frames(6, 'dome $pass')" 7
  $B "server|stat gpu"; sleep 5; capt t2_ab_statgpu_$pass; $B "server|stat none"; sleep 1
done
echo "== log"; ttlog $M | head -20
echo "DONE $(mark)"
