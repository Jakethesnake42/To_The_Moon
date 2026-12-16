#!/bin/bash
# Set Net PktLag/PktLoss on server and client: net_lag.sh <lag_ms> <loss_pct>.
S=/c/Users/Mulli/Projects/To_the_Moon/Tools/Tests
for w in server client; do $S/bridge_send.sh "$w|Net PktLag=$1"; $S/bridge_send.sh "$w|Net PktLoss=$2"; done; sleep 0.5
