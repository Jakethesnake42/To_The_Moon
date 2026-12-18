#!/bin/bash
# F6d test 2 (PIE 2P, Lvl_CargoRun): the suit colour board. The client steps up to EVA_SuitColourBoard (hold, port wall by
# bulkhead A), reads the prompt, presses E (real Use): its colour steps to the next free one and both machines' pawns
# change. Then the client takes Harvest Gold (EvaColour yellow) and the host uses the board from Shuttle Orange: it must
# skip Harvest Gold (the client's) and land on Moon White. Finally both go back (host orange, client cobalt).
# LOOK lines (f6d.looks) show the collar/cuff materials per pawn per machine. Shots f6d_board_*.
source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/eva/f6b_lib.sh
loadf6b; $B "@py|import importlib, f6d; importlib.reload(f6d)"; sleep 0.5
M=$(mark); echo "MARK $M"
py "d.teleport('server',-60,-1470,-120); d.teleport('client',-110,-1563,180)"; sleep 1.2
py "d.look_at('client',(-199,-1563,168)); d.look_at('server',(-199,-1563,168))"; sleep 1.0
capl f6d_board_before
py "import f6d; f6d.looks('BOARD0')"; sleep 0.3
py "p.use('client','EVA_SuitColourBoard')"; sleep 1.5
py "d.look_at('client',(-199,-1563,168))"; sleep 0.8
capl f6d_board_after_client
py "import f6d; f6d.looks('BOARD1')"; sleep 0.3
$B "client|EvaColour yellow"; sleep 1.0
py "d.teleport('server',-110,-1563,180); d.teleport('client',-60,-1470,-120)"; sleep 1.2
py "d.look_at('server',(-199,-1563,168)); d.look_at('client',(-199,-1563,168))"; sleep 0.8
capl f6d_board_host_prompt
py "p.use('server','EVA_SuitColourBoard')"; sleep 1.5
py "d.look_at('server',(-199,-1563,168))"; sleep 0.8
capl f6d_board_after_host
py "import f6d; f6d.looks('BOARD2')"; sleep 0.3
$B "server|EvaColour orange"; sleep 0.5; $B "client|EvaColour blue"; sleep 1.0
py "import f6d; f6d.looks('BOARD3')"; sleep 0.3
tail -n +$M $LOG | grep -a "LOOK\|Colour\|colour\|you wear\|taken\|Use begin\|Use complete" | grep -av "Bridge\]" | cut -c30-330
