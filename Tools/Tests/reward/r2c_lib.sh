#!/bin/bash
# R2 recheck helpers. Source me: source /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/reward/r2c_lib.sh
# Shots go to Saved/Shots/RewardR2c (r2c <name>).
cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests/vitals && source v5_lib.sh >/dev/null 2>&1
R2C=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/RewardR2c; mkdir -p $R2C
r2c() { capl "$1" > /dev/null; sleep 0.3; cp /c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/ShipLayout/tests/$1_*.png $R2C/ 2>/dev/null; echo "SHOT $1"; }
# piew <clients+host> <width> <height>: PIE as listen server with that window size
piew() { ( cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests;
  python mcp_call.py tool ConfigSettingsToolset.ConfigSettingsToolset SetSectionProperties "{\"containerName\":\"Editor\",\"categoryName\":\"LevelEditor\",\"sectionName\":\"PlayIn\",\"propertiesJson\":\"{\\\"PlayNetMode\\\":\\\"PIE_ListenServer\\\",\\\"PlayNumberOfClients\\\":$1,\\\"NewWindowWidth\\\":$2,\\\"NewWindowHeight\\\":$3}\"}" > /dev/null;
  python mcp_call.py tool EditorToolset.EditorAppToolset StartPIE '{"options":{"bSimulate":false,"playMode":"PlayMode_InEditorFloating","warmupSeconds":3}}' > /dev/null ); sleep 16; echo "PIE $1 at $2x$3"; }
# lv <CargoRun|PassengerRun>: load a test level in the editor
lv() { $B "@py|import unreal; unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level('/Game/Maps/Test/Lvl_$1')"; sleep 4; }
# since <mark> <grep -E pattern>
since() { tail -n +$1 $LOG | grep -aE "$2" | grep -av "Bridge\]\|Cmd:" | cut -c1-260; }
