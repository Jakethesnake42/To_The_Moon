> **Superseded as the source (merge note, claude/f6-eva):** the current sources are `Docs/Art/EVA_Brief.md` and `Docs/ShipLayout_Plan.md`; this brief's set now builds and imports as `HullExterior` / `HazardsEVA` (see Art/FirstPlayable/README.md, "PR 25 set").

# Art brief: outside hull damage, EVA, airlock and outside repair tools (milestone 4F, stage F6)

**For:** pipeline-artist (built), editor-operator (import and placement), gameplay-coder / physics-netcode (sockets and
states). **From:** art-director, 17 Dec 2026. **Status:** built headless in Blender 5.2 and previewed; **not yet imported**
(the PC editor was busy with the F4 / F5 work). Import with `import_to_unreal.py --set HullExterior` and `--set EVA`.
The asteroids, radar scope and inside repair tools (wrench, welder, patch plate, extinguisher, tape, locker) come from
sections 10 and 11 (`Docs/Art/AsteroidField_Brief.md`, `Docs/Art/InsideRepairs_Brief.md`); this set reuses them and does
not remake them.
**Spec:** `Docs/ShipFlightDamage_Plan.md` sections 3-6 (visible damage, hazards, inside and outside repairs) and the EVA
spec from the design thread (`Docs/EVA_Plan.md`, F6).
**Style:** `Docs/ArtStyle.md` ("Damage and repair", "Shape language", "Material and shader rules", "Damage lamps").
**Kit conventions:** as `Docs/Art/DamageZones_Brief.md` (one slot `MI_Palette`, roughness from the swatch, Blender metres
+Z up, sibling meshes for states, `Asset.socket`, mesh decals 2 mm proud, damage geometry FLAT and spiky).
**Where:** section 12 of `Art/FirstPlayable/build_first_playable.py`, two export sections (`--only HullExterior`,
`--only EVA`). The full asset table, pivots and sockets are in `Art/FirstPlayable/README.md`.
**Previews:** `Art/FirstPlayable/Renders/16_HullExterior.png`, `17_EVA_Airlock_Tools.png`
(each with a `_Gray` copy for the value check).

## What was made

| Group | Assets | Notes |
| --- | --- | --- |
| Crew outside lamp (F6) | `SM_FlightDeck_CrewOutsidePlate`, `_CrewOutsideLamp_Off/_On` | Console `Spare_1` |
| Outer hull zones (F3/F6) | `SM_HullExt_Panel_Intact/_Dented/_Holed/_Patched/_Fixed` | Same pivot as the inside zone panels |
| Outside decals | `SM_HullExt_Decal_Scorch`, `SM_HullExt_Decal_Dent` | Anywhere on the hull (nose dings, hit marks) |
| Parts | `SM_HullExt_ThrusterPod_Intact/_Bent`, `SM_HullExt_AntennaMast` (+ `_Torn` overlay), `SM_HullExt_AntennaDish/_Bent`, `SM_HullExt_EngineNozzle_Intact/_Scorched` | The plan's outside-only damage |
| Grab rails | `SM_EVA_GrabRail_Straight/_Corner90/_Tee` | Snap sockets at every open end |
| Airlock | `SM_Airlock_OuterHatchFrame/_OuterHatchLeaf`, `_InnerDoorFrame/_InnerDoorLeaf`, `_HatchWheel`, `_CyclePanel` + `_Lamp_Sealed/_Cycling/_Open` (Off/On), `_TetherReel` + `_TetherReelDrum`, `_TetherAnchor`, `_PlateRack`, `_SuitLocker` | The EVA spec's airlock room set |
| Suit | `SM_EVA_Helmet`, `_HelmetBubble` (glass), `_HelmetBand_1..4`, `_Backpack`, `_ChestBox`, `_Belt`, `_ToolLanyard` | Hard parts on the mannequin; body = `MI_Crew_Suit` |
| Tether | `SM_EVA_TetherSegment`, `SM_EVA_TetherClip` | Segment for a cable / spline mesh |
| Outside tools | `SM_Tool_Mallet`, `_PryBar`, `_Scraper`, `_RivetGun`, `_Rivet`, `_HullPlate` | Pivot at the grip, +X to the working end; the wrench, welder, patch plate and extinguisher are section 11's |

## Design calls made here (17 Dec 2026, Jake away; change any of them)

1. **CREW OUTSIDE lamp is Signal Blue (information, diamond), steady**, with a spacewalker icon and FLY NICE. The EVA
   spec asked for amber; in our lamp language orange glow already means "damaged but holding" and Hi-Vis means "use
   this", so a status light is blue. Only red lamps blink.
2. **Grab rails are Hi-Vis with Cabin Teal bands** (the spec said orange and teal). Hi-Vis is the one colour that means
   "grab this" everywhere in the game (D-rings, handles); the teal bands keep the company look and the spec's stripes.
3. **Outer hull panels are flat bolt-on plates** on the plane touching the hull at the 15 deg facet line, with a slate
   skirt to the faceted hull. They share the inside panel's pivot, so one transform places both sides of a zone. The
   outside hole sits on the line through the inside one. A dent from outside is a bowl (it bulges into the cabin
   inside); petals bend in; the hole shows the dark cabin, or the back of the inside patch once Patched.
4. **Fixed = a slate replacement plate riveted over the old hole, interrupting the orange stripe** (repairs show their
   history), with the same plate as the carried `SM_Tool_HullPlate`. The rivet job shows one `SM_Tool_Rivet` per corner
   socket as it progresses.
5. **Player colours on the helmet band:** 1 Cabin Teal, 2 Sunset Haze, 3 Earth Sky, 4 Walnut Veneer, each with 1-4 Ink
   pips at the front so players stay distinct in grey and for colour-blind players. ~~The suit itself is one
   Shuttle Orange for everyone (`MI_Crew_Suit`).~~ **Superseded by Jake (17 Dec 2026, `Docs/EVA_Plan.md` "Suit
   colour"):** each player has their own suit colour from eight (red, yellow, green, blue, purple, white, black,
   orange), never shared in one crew; black gets a light trim. The bands and pips stay as the colour-blind marker.
   `MI_Crew_Suit` is now only the default; the per-player suit material and the hull camera monitor belong to
   `Docs/Art/EVA_Brief.md`.
6. **The helmet glass reuses `M_Windshield_Glass`** (translucent, glints by vertex alpha). No new material.
7. **Tool scale is about 1.3-1.5x real** (hands and tools are always on screen). Every outside tool has a chrome
   lanyard ring; the coiled teal `SM_EVA_ToolLanyard` hangs it from a belt clip.

Jokes in the art (the brand's voice): PLEASE DO NOT DENT on the hull panels, PRY HERE tags on the thruster pylons, HULL
PLATE / PROPERTY OF GOPHER SPACELINES / PLEASE RETURN, TAKE ONE. RETURN NONE. on the plate rack, ONE SIZE FITS MOST on
the suit locker, O2 (MOSTLY) on the pack, SCRAPE-O-MATIC, AIRLOCK / KNOCK FIRST, CHECK FOR CREW BEFORE CYCLING.

## Not in this set (later briefs)

- The **exterior hull model** of the whole shuttle (F6). The zone panels, pods, mast, nozzle, rails and hatch are
  built to sit on it; it should leave a 1.80 x 1.08 opening per zone panel or keep the hull skin under 5 cm behind it.
- Side gig and hotline props (wall phone, wrist card, gig slip, Trainee hat, squawking parcel).
- New Niagara systems: the outside sparks and scorch puffs reuse the F3 particle shapes and systems
  (`NS_Sparks`, `NS_SmokeWisp`, `NS_HitBurst`) until a hazards FX pass.
