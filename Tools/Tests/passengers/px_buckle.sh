#!/bin/bash
# Buckle (or unbuckle) passenger $2's belt as player $1 with a real Use hold on the passenger (hold $3 s, default 1.3).
cd $(dirname $0); source px_lib.sh
WHO=$1; ID=$2; H=${3:-1.3}
py "px.face('$WHO','$ID',95)"; sleep 1.2
py "px.aim('$WHO','$ID',0)"; sleep 0.5
py "d.key('$WHO','E',$H)"; sleep $(python -c "print($H+0.8)")
