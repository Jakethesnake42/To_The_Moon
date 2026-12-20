#!/bin/bash
# Earth launch E6 helpers (source me after shore/s13_lib.sh): cap4 <name> shoots every PIE window (server, client1..3)
# to Saved/Shots/EarthE6/<name>_<machine>.png plus a 2x2 grid <name>_grid.png; q <py> runs Python with the test modules.
E6S=/c/Users/Mulli/Projects/To_the_Moon/Saved/Shots/EarthE6; mkdir -p $E6S
cap4() {
  ( cd /c/Users/Mulli/Projects/To_the_Moon && powershell -NoProfile -ExecutionPolicy Bypass -File Tools/Tests/capture_pie_windows.ps1 -OutDir Saved/Shots/EarthE6 -Prefix "$1" >/dev/null )
  python - "$1" <<'PY'
import sys, os
from PIL import Image
d = 'C:/Users/Mulli/Projects/To_the_Moon/Saved/Shots/EarthE6/'
ims = [Image.open(d + sys.argv[1] + '_%s.png' % t) for t in ('server', 'client1', 'client2', 'client3') if os.path.exists(d + sys.argv[1] + '_%s.png' % t)]
w = max(i.width for i in ims); h = max(i.height for i in ims)
cols = 2 if len(ims) > 1 else 1; rows = (len(ims) + 1) // 2
g = Image.new('RGB', (w * cols, h * rows))
for n, i in enumerate(ims):
    g.paste(i, ((n % 2) * w, (n // 2) * h))
g.save(d + sys.argv[1] + '_grid.png')
PY
  echo "SHOT $1"
}
E6Q="import importlib, e4look, e4t, e5look, e6t, f6d, pf_driver as p, cargo_driver as d, unreal"
q() { $B "@py|$E6Q; $1" >/dev/null; sleep ${2:-0.6}; }
e6pre() {
  $B "@py|import sys; [sys.path.insert(0,'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x) for x in ('earth','preflight','mixed','shore','passengers','eva') if 'C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/'+x not in sys.path]" >/dev/null
  $B "@py|import cargo_driver as d; [unreal.SystemLibrary.execute_console_command(d.pc(n),'Input.-key %s' % k,d.pc(n)) for (_,n,k) in list(d._keys)]; d._keys.clear(); h=d._handle[0]; (unreal.unregister_slate_post_tick_callback(h) if h is not None else None); d._handle[0]=None; d.install()" >/dev/null; sleep 0.5
  $B "@py|import importlib, e6t; importlib.reload(e6t)" >/dev/null; sleep 0.3
}
# pie <clients>: listen server with N players total (1 = host only), 960x540 windows, no CPU throttle, then start PIE
pie() {
  ( cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests
  python mcp_call.py tool ConfigSettingsToolset.ConfigSettingsToolset SetSectionProperties "{\"containerName\":\"Editor\",\"categoryName\":\"LevelEditor\",\"sectionName\":\"PlayIn\",\"propertiesJson\":\"{\\\"PlayNetMode\\\":\\\"PIE_ListenServer\\\",\\\"PlayNumberOfClients\\\":$1,\\\"NewWindowWidth\\\":960,\\\"NewWindowHeight\\\":540}\"}" >/dev/null
  python mcp_call.py tool ConfigSettingsToolset.ConfigSettingsToolset SetSectionProperties '{"containerName":"Editor","categoryName":"General","sectionName":"EditorPerformanceSettings","propertiesJson":"{\"bThrottleCPUWhenNotForeground\":false}"}' >/dev/null
  python mcp_call.py tool EditorToolset.EditorAppToolset StartPIE '{"options":{"bSimulate":false,"playMode":"PlayMode_InEditorFloating","warmupSeconds":3}}' >/dev/null )
  sleep 16; echo "PIE $1 started"
}
stoppie() { ( cd /c/Users/Mulli/Projects/To_the_Moon/Tools/Tests; python mcp_call.py tool EditorToolset.EditorAppToolset StopPIE '{}' >/dev/null ); sleep 5; }
