# Gotchas

Hard-won lessons for every agent. One short entry each: what happened, the rule that avoids it, and who found it.
Read this before starting work. Add to it when you hit a crash, trap or rule the next agent should know.

## Editor and MCP
- Only editor-operator touches the open editor (see CLAUDE.md).
- UE 5.8's Unreal MCP server does not start by default: turn on Auto Start Server in Editor Preferences → Model Context Protocol (saved in `Config/DefaultEditorPerProjectUserSettings.ini`). Level and actor tools come only from separate `*Toolset` plugins enabled in the .uproject (EditorToolset, PhysicsToolsets, ...); without them the server only offers skills and Fab. (main session)

- The unreal-mcp toolsets have no "run console command" tool. To drive PIE consoles per player, start the editor with `-ExecCmds="py C:/Users/Mulli/Projects/To_the_Moon/Tools/Tests/start_pie_bridge.py"` and write `server|Cmd` / `client|Cmd` lines to `Saved/TestBridge/inbox.txt` (see `Tools/Tests/pie_console_bridge.py`). Don't use `-ExecutePythonScript` for this: in the editor it runs the script and then quits. (editor-operator)
- Python (and so any Python-based tool) calls UFunctions under `FEditorScriptExecutionGuard`, which makes `GetFunctionCallspace` return Local: a Server RPC called from Python on a PIE client runs on the client, not the server. The bridge avoids this by handing the command to a Blueprint (`/Game/Tests/BP_TestConsoleRunner`, loaded per PIE world from `/Game/Tests/Lvl_TestConsoleRunner`) that runs it on its next Tick. (editor-operator)
- `PrintWindow` captures of PIE windows come out cropped unless the capturing process calls `SetProcessDPIAware` first; `Tools/Tests/capture_pie_windows.ps1` does. (editor-operator)

- `ClientMessage` text only goes to the player's console scrollback, which isn't in the log and isn't readable through MCP/Python (`UConsole::Scrollback` isn't a reflected property). To verify it without input, set `net.RPC.Debug 1`: the log then shows `Sent RPC: ...::ClientMessage`. To see the text, also log it on the client. (editor-operator)

## Builds
- Unity builds merge .cpp files: give file-local helpers and anonymous-namespace constants unique names.
- Header changes need a full Editor build with the editor closed; Live Coding only for .cpp function bodies.

## Code
- `UMETA(DisplayName=...)` is editor-only metadata: in game builds `UEnum::GetDisplayNameText*` falls back to the raw name. For player-facing enum text write a switch (see `UMissionDirectorComponent::GetPhaseDisplayName`). (gameplay-coder)
- Debug console commands: put `UFUNCTION(Exec)` on `AToTheMoonPlayerController` and forward to a Server RPC. Works for listen-server clients in PIE with no cheat setup (CheatManager exec functions need cheats enabled). (gameplay-coder)

## Physics and co-op
- (none yet)
