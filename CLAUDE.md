# To the Moon

A co-op (2-4 players, listen server), physics-based Unreal Engine game about running a commercial
business that ships cargo and passengers to outer space. Players build, load and launch rockets,
take contracts, and grow the company. Chaos is part of the fun: cargo topples, rockets wobble,
and friends have to coordinate to get the job done.

- Project folder on Jake's PC: `C:\Users\Mulli\Projects\To_the_Moon`
- Engine: Unreal Engine 5.8 (`C:/Program Files/Epic Games/UE_5.8`). Confirm before the project is created.
- The Unreal project and C++ module don't exist yet. When they do, fill in the names below and in the agent files.
  - `.uproject`: `ToTheMoon.uproject` (planned)
  - C++ module: `Source/ToTheMoon` (planned)

## The agent swarm

The main session is the producer: it talks to Jake, splits work into tasks, and hands each task to the
agent that owns it. Subagents can't call each other, so every handoff goes back through the main
session. Pass each agent the task, the files and docs that matter, and what the previous agent reported.

| Agent | Owns | Never does |
| --- | --- | --- |
| `game-designer` | Game pillars, core loop, co-op roles, contracts and missions, progression, feature specs in `Docs/` | Code, assets, the editor |
| `economy-designer` | The business sim: money, prices, contracts, upgrades, costs, balance. Data tables in `Data/`, sim scripts in `Tools/EconomySim/`, `Docs/Economy.md` | Gameplay C++, the editor |
| `gameplay-coder` | Gameplay C++: player, interaction, tools, business systems, UI code, save/load, online sessions | Physics sim and physics replication (goes to `physics-netcode`), the open editor |
| `physics-netcode` | Chaos physics, rocket flight, cargo stacking and tethering, vehicles, replicated physics, network prediction, physics performance | General gameplay, the open editor |
| `pipeline-artist` | Models, materials, icons, VFX setup, procedural content, headless imports (Blender MCP, Python, commandlets) | The open editor |
| `editor-operator` | The ONLY agent that touches the running editor (unreal-mcp), Editor builds, packaging, PIE/Simulate and scripted tests, screenshots | Writing gameplay C++ or design docs |
| `reviewer-qa` | Reviews finished changes for real bugs, writes playtest checklists, keeps `Docs/Mechanics.md` current | Editing code or assets |

### Routing a task
1. New feature or idea: `game-designer` writes or updates the spec in `Docs/`. If it touches money,
   prices or progression, `economy-designer` adds the numbers and a balance check.
2. Build it: `gameplay-coder` and/or `physics-netcode` write the C++. `pipeline-artist` makes the content.
   They can run in parallel when they touch different files.
3. Wire it up and test it: `editor-operator` places actors, edits Blueprints, builds the Editor target and
   runs the test. Only one `editor-operator` at a time.
4. Check it: `reviewer-qa` reviews the change and updates `Docs/Mechanics.md`.
5. The main session reports to Jake with the evidence (screenshots, logs, numbers).

Small fixes can skip steps 1 and 4. Physics or replication bugs always go to `physics-netcode`.

## Rules for every agent
- **One editor.** Only `editor-operator` uses the unreal-mcp tools or opens, closes or builds with the editor.
- **Co-op first.** Game state changes on the server; clients see it through replication. Say which side each new piece runs on.
- **Physics is the game.** Keep physics deterministic enough to be fun in co-op: test with 2+ players, not just solo PIE.
- **The design docs are the source of truth.** Read the matching doc in `Docs/` before starting. If the code and the doc disagree, say so in the report.
- **Gotchas go in `Docs/Gotchas.md`.** When you hit a crash, trap or rule that the next agent should know, add one short entry.
- Touch only the files your task needs. Never revert or reformat changes you didn't make.
- Don't commit or push unless the request says to.

## Docs
- `Docs/Vision.md`: pillars and the one-page pitch (game-designer)
- `Docs/Mechanics.md`: living record of every built mechanic with status (reviewer-qa)
- `Docs/Economy.md`: the business model and balance (economy-designer)
- `Docs/Roadmap.md`: milestones and what's next (main session)
- `Docs/Gotchas.md`: hard-won lessons for all agents
- `Docs/<Feature>_Plan.md`: one plan per feature, with stages and status
