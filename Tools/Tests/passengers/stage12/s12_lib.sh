#!/bin/bash
# Stage 12 test helpers (source me): px_lib.sh plus the s12 module.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/px_lib.sh
P="import cargo_driver as d, pf_driver as p, px, s12"
loads12() { loadpx; $B "@py|import sys; sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/passengers/stage12'); import importlib, s12; importlib.reload(s12)"; sleep 0.5; }
