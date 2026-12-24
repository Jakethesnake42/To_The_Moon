#!/bin/bash
# F6e: a fresh passenger run in a manual Cruise (about 6 min of Flight at 40 m/s), the client suited and outside, clipped.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6e_lib.sh
loadf6e
RUN=Passenger lmanual | tail -1
$B "client|EvaSuit on"; sleep 1.5; $B "client|EvaOut"; sleep 1.5
