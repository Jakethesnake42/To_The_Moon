# Gotchas

Hard-won lessons for every agent. One short entry each: what happened, the rule that avoids it, and who found it.
Read this before starting work. Add to it when you hit a crash, trap or rule the next agent should know.

## Editor and MCP
- Only editor-operator touches the open editor (see CLAUDE.md).
- UE 5.8's Unreal MCP server does not start by default: turn on Auto Start Server in Editor Preferences → Model Context Protocol (saved in `Config/DefaultEditorPerProjectUserSettings.ini`). Level and actor tools come only from separate `*Toolset` plugins enabled in the .uproject (EditorToolset, PhysicsToolsets, ...); without them the server only offers skills and Fab. (main session)

## Builds
- Unity builds merge .cpp files: give file-local helpers and anonymous-namespace constants unique names.
- Header changes need a full Editor build with the editor closed; Live Coding only for .cpp function bodies.

## Physics and co-op
- (none yet)
