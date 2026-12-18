# usage: plate_in <who> <zone>: hand <who> a hull plate 2 m off <zone>'s job point, facing away (an outside RepairGive at
# the hull jams the plate backwards against it), turn round, then close in level so the plate lands square on the seat.
plate_in() {
  local W=$1 Z=$2
  py "f6b.stand('$W','$Z',200,25,0)"; sleep 0.8
  py "f6b.look('$W','$Z',400,25,0)"; sleep 0.5
  $B "$W|RepairGive HullPlate"; sleep 1.2
  py "f6b.look('$W','$Z',0,25,0)"; sleep 1.5
  py "f6b.stand('$W','$Z',170,25,0); f6b.look('$W','$Z',0,25,0)"; sleep 1.0
  py "f6b.stand('$W','$Z',${PIN:-140},25,0); f6b.look('$W','$Z',0,25,0)"; sleep 0.2
}
