# Art brief: hazards, outside hull damage, EVA, airlock and repair tools (milestone 4F, stages F4-F6)

**For:** pipeline-artist (built), editor-operator (import and placement), gameplay-coder / physics-netcode (sockets and
states). **From:** art-director, 17 Dec 2026. **Status:** built headless in Blender 5.2 and previewed; **not yet imported**
(the PC editor was busy with the F4 asteroid-field work). Import with `import_to_unreal.py --set Asteroids`,
`--set HullExterior`, `--set EVA`.
**Spec:** `Docs/ShipFlightDamage_Plan.md` sections 3-6 (visible damage, hazards, inside and outside repairs) and the EVA
spec from the design thread (`Docs/EVA_Plan.md`, F6).
**Style:** `Docs/ArtStyle.md` ("Damage and repair", "Shape language", "Material and shader rules", "Damage lamps").
**Kit conventions:** as `Docs/Art/DamageZones_Brief.md` (one slot `MI_Palette`, roughness from the swatch, Blender metres
+Z up, sibling meshes for states, `Asset.socket`, mesh decals 2 mm proud, damage geometry FLAT and spiky).
**Where:** section 10 of `Art/FirstPlayable/build_first_playable.py`, three export sections (`--only Asteroids`,
`--only HullExterior`, `--only EVA`). The full asset table, pivots and sockets are in `Art/FirstPlayable/README.md`.
**Previews:** `Art/FirstPlayable/Renders/15_Asteroids_Radar.png`, `16_HullExterior.png`, `17_EVA_Airlock_Tools.png`
(each with a `_Gray` copy for the value check).

## What was made

| Group | Assets | Notes |
| --- | --- | --- |
| Asteroids (F4) | `SM_Asteroid_Large_A/_B` (6 m), `_Medium_A/_B` (2.5 m), `_Small_A/_B` (1 m), `_Pebble` (0.3 m), `SM_FX_RockChip` | Flat-faceted icosphere rocks with craters; 80-320 tris; convex UCX |
| Radar (F4) | `SM_FlightDeck_RadarScope`, `_RadarSweep`, `_RadarBlip`, `_RadarStatic` | Fills console `Slot_Radar` (replaces the blank plate) |
| Crew outside lamp (F6) | `SM_FlightDeck_CrewOutsidePlate`, `_CrewOutsideLamp_Off/_On` | Console `Spare_1` |
| Outer hull zones (F3/F6) | `SM_HullExt_Panel_Intact/_Dented/_Holed/_Patched/_Fixed` | Same pivot as the inside zone panels |
| Outside decals | `SM_HullExt_Decal_Scorch`, `SM_HullExt_Decal_Dent` | Anywhere on the hull (nose dings, hit marks) |
| Parts | `SM_HullExt_ThrusterPod_Intact/_Bent`, `SM_HullExt_AntennaMast` (+ `_Torn` overlay), `SM_HullExt_AntennaDish/_Bent`, `SM_HullExt_EngineNozzle_Intact/_Scorched` | The plan's outside-only damage |
| Grab rails | `SM_EVA_GrabRail_Straight/_Corner90/_Tee` | Snap sockets at every open end |
| Airlock | `SM_Airlock_OuterHatchFrame/_OuterHatchLeaf`, `_InnerDoorFrame/_InnerDoorLeaf`, `_HatchWheel`, `_CyclePanel` + `_Lamp_Sealed/_Cycling/_Open` (Off/On), `_TetherReel` + `_TetherReelDrum`, `_TetherAnchor`, `_PlateRack`, `_SuitLocker` | The EVA spec's airlock room set |
| Suit | `SM_EVA_Helmet`, `_HelmetBubble` (glass), `_HelmetBand_1..4`, `_Backpack`, `_ChestBox`, `_Belt`, `_ToolLanyard` | Hard parts on the mannequin; body = `MI_Crew_Suit` |
| Tether | `SM_EVA_TetherSegment`, `SM_EVA_TetherClip` | Segment for a cable / spline mesh |
| Tools | `SM_Tool_Wrench`, `_Mallet`, `_PryBar`, `_Scraper`, `_RivetGun`, `_Rivet`, `_HullPlate`, `_PatchPlate`, `_Welder`, `_WelderTank`, `_Extinguisher`, `_DuctTape`, `_RepairKitLocker` | Pivot at the grip, +X to the working end |

## Design calls made here (17 Dec 2026, Jake away; change any of them)

1. **Asteroids are light Regolith rocks on dark space**, a quarter of the facets Station Panel and the crater floors
   Panel Slate. Value before hue: the hazard must pop against Deep Space, so no dark or brown rocks. Destination-tinted
   rocks (Mars dust, Bramblewick moss) can be later variants with the same meshes and a swapped swatch.
2. **Radar is a dark round CRT with Regolith rings, a Starlight sweep and Hazard Red triangle blips** (danger = red
   triangle; no green phosphor, because Go Green means "safe"). A broken antenna shows static dashes and a taped
   NO SIGNAL / (TRY THE ANTENNA) card.
3. **CREW OUTSIDE lamp is Signal Blue (information, diamond), steady**, with a spacewalker icon and FLY NICE. The EVA
   spec asked for amber; in our lamp language orange glow already means "damaged but holding" and Hi-Vis means "use
   this", so a status light is blue. Only red lamps blink.
4. **Grab rails are Hi-Vis with Cabin Teal bands** (the spec said orange and teal). Hi-Vis is the one colour that means
   "grab this" everywhere in the game (D-rings, handles); the teal bands keep the company look and the spec's stripes.
5. **Outer hull panels are flat bolt-on plates** on the plane touching the hull at the 15 deg facet line, with a slate
   skirt to the faceted hull. They share the inside panel's pivot, so one transform places both sides of a zone. The
   outside hole sits on the line through the inside one. A dent from outside is a bowl (it bulges into the cabin
   inside); petals bend in; the hole shows the dark cabin, or the back of the inside patch once Patched.
6. **Fixed = a slate replacement plate riveted over the old hole, interrupting the orange stripe** (repairs show their
   history), with the same plate as the carried `SM_Tool_HullPlate`. The rivet job shows one `SM_Tool_Rivet` per corner
   socket as it progresses.
7. **The extinguisher is Shuttle Orange, not red.** Hazard Red only means danger; the red triangle and Ink flame on its
   label say what it is for.
8. **Player colours on the helmet band:** 1 Cabin Teal, 2 Sunset Haze, 3 Earth Sky, 4 Walnut Veneer, each with 1-4 Ink
   pips at the front so players stay distinct in grey and for colour-blind players. The suit itself is one
   Shuttle Orange for everyone (`MI_Crew_Suit`).
9. **The helmet glass reuses `M_Windshield_Glass`** (translucent, glints by vertex alpha). No new material.
10. **Tool scale is about 1.3-1.5x real** (hands and tools are always on screen). Every outside tool has a chrome
    lanyard ring; the coiled teal `SM_EVA_ToolLanyard` hangs it from a belt clip.
11. **Repair kit locker is a shadow board:** Ink outlines of each tool behind its hook, so a missing tool shows.

Jokes in the art (the brand's voice): PLEASE DO NOT DENT on the hull panels, PRY HERE tags on the thruster pylons, HULL
PLATE / PROPERTY OF GOPHER SPACELINES / PLEASE RETURN, TAKE ONE. RETURN NONE. on the plate rack, ONE SIZE FITS MOST on
the suit locker, O2 (MOSTLY) on the pack, SCRAPE-O-MATIC, SPARKY, AIRLOCK / KNOCK FIRST, CHECK FOR CREW BEFORE CYCLING.

## Not in this set (later briefs)

- The **exterior hull model** of the whole shuttle (F6). The zone panels, pods, mast, nozzle, rails and hatch are
  built to sit on it; it should leave a 1.80 x 1.08 opening per zone panel or keep the hull skin under 5 cm behind it.
- Side gig and hotline props (wall phone, wrist card, gig slip, Trainee hat, squawking parcel).
- The dorsal rock-blaster (Could).
- New Niagara systems: the rock chip, puff nozzles and welder tip reuse the F3 particle shapes and systems
  (`NS_Sparks`, `NS_SmokeWisp`, `NS_HitBurst`) until a hazards FX pass.
