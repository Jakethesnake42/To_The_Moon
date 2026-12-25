#!/bin/bash
# F6e-3 cues, both machines (client = spacewalker, clipped, floating; host in the doorway so its 3D one-shots are in
# range): Space hold on/off dings, EvaJets 20 low beep (~2 s), EvaJets 8 sputter (no loop), empty + W click (read from
# au.DumpActiveSounds: the active device is the CLIENT window's), unclip while live (cut-out sound + NS_GibbyJetCutOut
# at Down_L/R). Ends unclipped then re-clipped with EvaOut. TAG = lag level. Run after f6e_go.sh.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6e3_lib.sh
E=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva
loadf6e3; T=${TAG:-l0}
put() { $B "client|EvaHold off"; py "import usetrace as u; u.put_still('client', 0, -280, 200); d.set_view('client', 0, 90)"; sleep 0.6
        py "d.teleport('server',60,-470,90)"; sleep 0.5; py "c=d.server_pawn('client').get_actor_location(); d.look_at('server',(c.x,c.y,c.z))"; sleep 0.4; }
$B "client|EvaJets 100"; put; M=$(mark)
py "f6e3.watch('${T}hold', 700); d.key('client','SpaceBar',0.15)"; sleep 1.8; py "d.key('client','SpaceBar',0.15)"; sleep 3
python $E/f6e3_edges.py $LOG $M ${T}hold JetHoldOn; python $E/f6e3_edges.py $LOG $M ${T}hold JetHoldOff
$B "client|EvaJets 20"; put; M=$(mark); py "f6e3.watch('${T}low', 1400)"; sleep 8.5
python $E/f6e3_edges.py $LOG $M ${T}low JetLowBeep
$B "client|EvaJets 8"; put; M=$(mark); py "f6e3.watch('${T}sp', 500); d.key('client','W',2.5)"; sleep 4
python $E/f6e3_edges.py $LOG $M ${T}sp JetSputter; python $E/f6e3_edges.py $LOG $M ${T}sp JetFwipLoop
python $E/f6e3_sum.py $LOG $M ${T}sp | grep nozzles
$B "client|EvaJets 0"; put; M=$(mark); py "f6e3.dumpwatch('${T}empty', 80); d.key('client','W',0.3)"; sleep 2
echo "client device: $(python $E/f6e3_dumpedges.py $LOG $M SFX_JetEmptyClick)"
$B "client|EvaJets 100"; put; M=$(mark); py "f6e3.watch('${T}cut', 400)"; $B "client|EvaUnclip"; sleep 3
python $E/f6e3_sum.py $LOG $M ${T}cut; python $E/f6e3_edges.py $LOG $M ${T}cut JetCutOut
$B "client|EvaOut"; sleep 1.5
echo "DONE $(mark)"
