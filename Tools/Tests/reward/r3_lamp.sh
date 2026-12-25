#!/bin/bash
# R3-M1 lamp sampling. Source after r2c_lib.sh. Needs both players at 1 m from the port in the i5 framing:
#   client (-195,-300) and server (-168,-302), both looking at (-184,-400,150), nozzle seated.
# samp <tag> <mode: green|red|max>: captures both windows to Saved/Shots/RewardR3/lamp_<tag>_*.png and samples the ring
# (client box: left of the ring, away from the nozzle; server box: top of the ring).
R3S=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/RewardR3
samp() { capl lamp_$1 >/dev/null; cp /c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/ShipLayout/tests/lamp_$1_*.png $R3S/
  ( cd $R3S; python ../../../Tools/Tests/reward/r3_sample.py lamp_$1_client1.png ${CBOX:-278 150 302 236} $2; python ../../../Tools/Tests/reward/r3_sample.py lamp_$1_server.png ${SBOX:-540 140 568 262} $2 ); }
