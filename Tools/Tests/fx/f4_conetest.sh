#!/bin/bash
# Editor-world NS_RockShatter cone check: spawn at identity (HitNormal default = +X), dump particles ~0.3 s later, parse.
# usage: f4_conetest.sh [ax ay az] [carry x y z]   (spawn script: Tools/Tests/fx/f4_conespawn.py; sys._rs_rv sets RockVelocity)
cd /c/Users/Mulli/Projects/To_the_Moon; L=Saved/Logs/ToTheMoon.log; n=$(wc -l < $L)
bash Tools/Tests/bridge_runpy.sh C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/fx/f4_conespawn.py 30 | grep spawned
sleep 0.2; bash Tools/Tests/bridge_send.sh "editor|fx.DumpParticleData 1"; sleep 0.1; bash Tools/Tests/bridge_send.sh "editor|fx.DumpParticleData 0"; sleep 1.5
python Tools/Tests/fx/f4_chunkdump.py $L $n "$@" | head -3
