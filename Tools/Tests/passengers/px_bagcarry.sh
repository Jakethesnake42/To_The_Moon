#!/bin/bash
# Carry one bag (by id) from the BAG DROP mat to the LUGGAGE rack as player $1 (real grab, walk, drop). Usage: px_bagcarry.sh client L-01 [x_on_mat]
cd $(dirname $0); source px_lib.sh
WHO=$1; ID=$2; X=${3:-45}
py "d.teleport('$WHO',$X,300,-90)"; sleep 1.2
py "d.look_at('$WHO','$ID',keep=True)"; sleep 0.5
py "d.key('$WHO','LeftMouseButton')"; sleep 0.8
py "d._lookers.pop('$WHO',None); d.set_view('$WHO',-10,-90); d.walk('$WHO',-70,150,look='forward')"; sleep 3
py "d.walk('$WHO',-50,-250,look='forward')"; sleep 4
py "d.walk('$WHO',0,-470,look='forward')"; sleep 3
py "d.walk('$WHO',-10,-600,look='forward')"; sleep 2
py "d.turn('$WHO',0,0.5,-15)"; sleep 1.2
py "d.key('$WHO','LeftMouseButton')"; sleep 1.5
