"""PIE console bridge for editor-operator tests (no synthetic input needed).

Start the editor with (the launcher imports this module so its globals stay alive):
  UnrealEditor.exe ToTheMoon.uproject -ExecCmds="py C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/start_pie_bridge.py"
(Not -ExecutePythonScript: in the editor that runs the script and then quits.)

Then drop lines into Saved/TestBridge/inbox.txt (the file is consumed and deleted each poll):
  server|MissionStart Cargo     -> console command on the listen-server's local player controller (UEDPIE_0)
  client|MissionNext            -> on the first client's local player controller (UEDPIE_1)
  client2|...                   -> UEDPIE_2, etc.
  all|MissionStatus             -> every local PIE player controller
  @py|<python statement>        -> runs Python in the editor (for PIE settings etc.)
Commands are not run from Python directly: Python calls into UFunctions under FEditorScriptExecutionGuard
(GAllowActorScriptExecutionInEditor), which makes Server RPCs run locally on the client. Instead the bridge loads
/Game/Tests/Lvl_TestConsoleRunner (one BP_TestConsoleRunner, not replicated) as a level instance in the target
PIE world and sets the runner's PendingCommand; the
Blueprint's Tick runs ExecuteConsoleCommand for TargetPC on the next world tick, outside the Python guard.
Prefix the target with "direct:" (e.g. direct:client|MissionNext) to run it straight from Python instead.
Each executed line is echoed to the log as "LogPython: [Bridge] ..." and to Saved/TestBridge/outbox.txt.
"""
import os
import time
import traceback

import unreal

_ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())
_DIR = os.path.join(_ROOT, "TestBridge")
_INBOX = os.path.join(_DIR, "inbox.txt")
_OUTBOX = os.path.join(_DIR, "outbox.txt")
os.makedirs(_DIR, exist_ok=True)
_last = [0.0]


def _out(msg):
    unreal.log("[Bridge] " + msg)
    with open(_OUTBOX, "a", encoding="utf-8") as f:
        f.write(time.strftime("%H:%M:%S ") + msg + "\n")


def _local_pie_pcs():
    """Map 'server'/'client'/'client2'... to the local player controller of each PIE world."""
    found = {}
    for pc in unreal.ObjectIterator(unreal.PlayerController):
        path = pc.get_path_name()
        if "UEDPIE_" not in path or not pc.is_local_player_controller():
            continue
        idx = int(path.split("UEDPIE_")[1].split("_")[0])
        key = "server" if idx == 0 else ("client" if idx == 1 else "client%d" % idx)
        found[key] = pc
    return found


_RUNNER_CLASS = None
_RUNNER_MAP = "/Game/Tests/Lvl_TestConsoleRunner"
_load_requested = {}  # world path -> time of the last load request
_pending = []  # (name, pc, cmd) waiting for the runner level to stream in


def _runner_for(pc):
    """Returns the runner in pc's world, or None after requesting its level instance (retry next poll)."""
    global _RUNNER_CLASS
    if _RUNNER_CLASS is None:
        _RUNNER_CLASS = unreal.load_class(None, "/Game/Tests/BP_TestConsoleRunner.BP_TestConsoleRunner_C")
    found = unreal.GameplayStatics.get_all_actors_of_class(pc, _RUNNER_CLASS)
    if found:
        r = found[0]
        r.set_editor_property("TargetPC", pc)
        return r
    world_key = pc.get_path_name().split(":")[0]
    if time.time() - _load_requested.get(world_key, 0.0) > 10.0:  # a new PIE session reuses world paths
        _load_requested[world_key] = time.time()
        unreal.LevelStreamingDynamic.load_level_instance(pc, _RUNNER_MAP, unreal.Vector(0, 0, -100000), unreal.Rotator(0, 0, 0))
        _out("loading runner level into " + world_key)
    return None


def _send(name, pc, cmd):
    r = _runner_for(pc)
    if r is None:
        _pending.append((name, pc, cmd))
        return
    if r.get_editor_property("PendingCommand"):
        _pending.append((name, pc, cmd))  # previous command not consumed yet; keep order
        return
    r.set_editor_property("PendingCommand", cmd)
    _out("%s <- %s" % (name, cmd))


def _flush_pending():
    global _pending
    todo, _pending = _pending, []
    blocked = set()
    for name, pc, cmd in todo:
        if name in blocked:
            _pending.append((name, pc, cmd))
            continue
        before = len(_pending)
        try:
            _send(name, pc, cmd)
        except Exception:
            _out("ERROR sending pending '%s': %s" % (cmd, traceback.format_exc()))
        if len(_pending) > before:
            blocked.add(name)


def _tick(_dt):
    now = time.time()
    if now - _last[0] < 0.2:
        return
    _last[0] = now
    if _pending:
        _flush_pending()
    if not os.path.exists(_INBOX):
        return
    try:
        with open(_INBOX, "r", encoding="utf-8") as f:
            lines = [l.strip() for l in f if l.strip()]
        os.remove(_INBOX)
    except Exception:
        return  # writer still busy; retry next poll
    for line in lines:
        try:
            target, cmd = line.split("|", 1)
            if target == "@py":
                exec(cmd, {"unreal": unreal, "out": _out})
                _out("py ok: " + cmd)
                continue
            direct = target.startswith("direct:")
            target = target.replace("direct:", "")
            pcs = _local_pie_pcs()
            targets = list(pcs.items()) if target == "all" else [(target, pcs.get(target))]
            for name, pc in targets:
                if pc is None:
                    _out("NO PC for %s (have %s): %s" % (name, sorted(pcs), cmd))
                    continue
                if direct:
                    unreal.SystemLibrary.execute_console_command(pc, cmd, pc)
                    _out("direct:%s <- %s" % (name, cmd))
                elif any(n == name for n, _, _ in _pending):
                    _pending.append((name, pc, cmd))
                else:
                    _send(name, pc, cmd)
        except Exception:
            _out("ERROR on '%s': %s" % (line, traceback.format_exc()))


_pie_bridge_handle = unreal.register_slate_post_tick_callback(_tick)
_out("bridge started, inbox " + _INBOX)
