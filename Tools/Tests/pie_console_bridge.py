"""PIE console bridge for editor-operator tests (no synthetic input needed).

Start the editor with (the launcher imports this module so its globals stay alive):
  UnrealEditor.exe ToTheMoon.uproject -ExecCmds="py C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/start_pie_bridge.py"
(Not -ExecutePythonScript: in the editor that runs the script and then quits.)

Then drop lines into Saved/TestBridge/inbox.txt (the file is consumed and deleted each poll):
  server|MissionStart Cargo     -> console command on the listen-server's local player controller (UEDPIE_0)
  client|MissionNext            -> on the first client's local player controller (UEDPIE_1)
  client2|...                   -> UEDPIE_2, etc.
  all|MissionStatus             -> every local PIE player controller
  editor|Net PktLag=0           -> console command in the EDITOR world, only when PIE is NOT running (refused during
                                   PIE: it asserts, editor crash 17 Dec 2026). Never pass None as the world
                                   to SystemLibrary.execute_console_command: "Net ..." then asserts (UnrealEngine.cpp,
                                   editor crash 16 Dec 2026). @py lines doing that are refused.
  @py|<python statement>        -> runs Python in the editor (for PIE settings etc.)
Commands are not run from Python directly: Python calls into UFunctions under FEditorScriptExecutionGuard
(GAllowActorScriptExecutionInEditor), which makes Server RPCs run locally on the client. Instead the bridge loads
/Game/Tests/Lvl_TestConsoleRunner (one BP_TestConsoleRunner, not replicated) as a level instance in the target
PIE world and sets the runner's PendingCommand; the
Blueprint's Tick runs ExecuteConsoleCommand for TargetPC on the next world tick, outside the Python guard.
Prefix the target with "direct:" (e.g. direct:client|MissionNext) to run it straight from Python instead.
Each executed line is echoed to the log as "LogPython: [Bridge] ..." and to Saved/TestBridge/outbox.txt.

PIE end: _local_pie_pcs() returns {} whenever PIE is not running, so every harness tick that looks players up through
it (cargo_driver.pc, pf_driver, px, f2, ...) finds nobody and stops touching dead worlds. When the bridge sees PIE end
it drops queued commands (they hold dead player controllers), unregisters the test drivers' known tick callbacks (each
driver re-registers on its next install/sample) and runs flight/f2_cleanticks.py.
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


def pie_running():
    try:
        return bool(unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor())
    except Exception:
        return False


def _local_pie_pcs():
    """Map 'server'/'client'/'client2'... to the local player controller of each PIE world ({} when PIE is not running)."""
    found = {}
    if not pie_running():
        return found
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


_CLEANTICKS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "flight", "f2_cleanticks.py").replace("\\", "/")
_was_pie = [False]


def _unreg(h):
    try:
        unreal.unregister_slate_post_tick_callback(h)
    except Exception:
        pass


def _on_pie_end():
    """Drop everything that holds PIE objects and stop the test drivers' per-frame callbacks."""
    import sys
    dropped = len(_pending)
    del _pending[:]
    stopped = []
    for mod, attr in (("cargo_driver", "_handle"), ("pf_driver", "_h"), ("px", "_h"), ("pf3", "_h")):
        m = sys.modules.get(mod)
        h = getattr(m, attr, None) if m else None
        if isinstance(h, list) and h and h[0] is not None:
            _unreg(h[0])
            h[0] = None
            stopped.append(mod)
    m = sys.modules.get("rp")
    if m is not None and getattr(m, "_handle", None) is not None:
        _unreg(m._handle)
        m._handle = None
        stopped.append("rp")
    for attr in ("_f2_handle", "_s12_jtick_handle", "_s12r_aw_handle", "_f3_handle"):
        if getattr(sys, attr, None) is not None:
            _unreg(getattr(sys, attr))
            setattr(sys, attr, None)
            stopped.append(attr)
    m = sys.modules.get("f2")
    for attr in ("S", "LOOK"):
        if m is not None and isinstance(getattr(m, attr, None), dict):
            getattr(m, attr).clear()
    _out("PIE ended: dropped %d queued command(s), stopped ticks %s" % (dropped, stopped))
    if os.path.exists(_CLEANTICKS):
        try:
            exec(compile(open(_CLEANTICKS).read(), _CLEANTICKS, "exec"), {"unreal": unreal, "out": _out})
        except Exception:
            _out("ERROR in f2_cleanticks on PIE end: " + traceback.format_exc())


def _tick(_dt):
    now = time.time()
    if now - _last[0] < 0.2:
        return
    _last[0] = now
    pie = pie_running()
    if _was_pie[0] and not pie:
        _on_pie_end()
    _was_pie[0] = pie
    if _pending and not pie:
        del _pending[:]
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
            if target == "editor":
                if pie_running():
                    # Editor crash 17 Dec 2026: "editor|Net PktLag=0" during PIE -> "The Editor is currently in a play
                    # mode", "WorldContext requested with invalid context object", Assertion failed (UnrealEngine.cpp).
                    # During PIE send Net commands to a PIE player instead: server|Net PktLag=0.
                    _out("REFUSED (editor| asserts while PIE runs; use server|<cmd>): " + cmd)
                    continue
                w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
                unreal.SystemLibrary.execute_console_command(w, cmd)
                _out("editor <- " + cmd)
                continue
            if target == "@py":
                if "execute_console_command(None" in cmd.replace(" ", ""):
                    _out("REFUSED (asserts outside PIE; use editor|<cmd>): " + cmd)
                    continue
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
