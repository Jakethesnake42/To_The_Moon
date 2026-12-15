# Gotchas

Hard-won lessons for every agent. One short entry each: what happened, the rule that avoids it, and who found it.
Read this before starting work. Add to it when you hit a crash, trap or rule the next agent should know.

## Editor and MCP
- Only editor-operator touches the open editor (see CLAUDE.md).

## Builds
- Unity builds merge .cpp files: give file-local helpers and anonymous-namespace constants unique names.
- Header changes need a full Editor build with the editor closed; Live Coding only for .cpp function bodies.

## Physics and co-op
- (none yet)
