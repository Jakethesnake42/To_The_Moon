"""Imports the first-playable kit (Art/FirstPlayable) into the open Unreal editor.

Run inside the editor (Python), e.g. console:  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py"
Creates only new assets under /Game/Art/FirstPlayable/ (Textures, Materials, Meshes). Touches nothing else.
Safe to re-run: assets are replaced in place.

Import one set only (leaves every other mesh, the palette textures and M_Toon_Master as they are):
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set PassengerBoarding
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set PassengerMoods
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set FlightDeck
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set DamageZones
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set AsteroidField
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set InsideRepairs
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set EVA
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set EVAJobs
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set HullExterior   (also HazardsEVA)
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set ShipLayout
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set Pillbox
Headless (editor closed, or the assets not loaded in it):
  UnrealEditor-Cmd "<project>/ToTheMoon.uproject" -run=pythonscript -script="<this file> --set PassengerBoarding"
A full run and a PassengerBoarding run (re)build the passenger materials (M_Pax_Placeholder, MI_Pax_*) and
MI_Palette_Sign; other set runs only load them, so they touch nothing but their own new assets.
PassengerMoods also imports the mood / want icons (Textures/Icons/T_*.png) to /Game/Art/FirstPlayable/Textures/Icons.
FlightDeck (and a full run) also: re-imports the two palette textures (cell 22 Earth Sky was added; no other cell
changed), adds the ExposureCompensate static switch to M_Toon_Master without touching the rest of its graph (default
off, so every existing instance renders as before; skipped if already there), and (re)builds MI_Palette_Lamp and
M_Windshield_Glass.
DamageZones (and a full run) also turns on "Used with Niagara Mesh Particles" on M_Toon_Master (the FX shapes are
Niagara mesh particles in MI_Palette / MI_Palette_Lamp); skipped if already on. Run FlightDeck before it once
(MI_Palette_Lamp: the lenses, sparks and flames fall back to MI_Palette without it).
AsteroidField (and a full run) re-imports the palette textures (cells 24-26 added; no other cell changed), adds the
RimLight static switch to M_Toon_Master without touching the rest of its graph (default off; skipped if already
there), (re)builds MI_Palette_Rock (RimLight on: every SM_Asteroid_* slot 0), imports the five radar scope textures
(Textures/Radar/T_RadarScope_*.png, from build_radar_textures.py) to /Game/Art/FirstPlayable/Textures/Radar, and puts
M_RadarScope on the scope's slot 1 if editor-operator has built it (README "Asteroid field and radar": the material is
made in the editor). It also re-imports SM_FlightDeck_Console (new sockets ThreatBar, RadarKnob) and
SM_FlightDeck_ThrottleLever (shafts 24 -> 16 cm). Run FlightDeck before it once (ExposureCompensate, MI_Palette_Lamp).
InsideRepairs (F5) imports the repair tools, the locker, the brackets, the poster and the F5 FX shapes, re-imports the
eight F3 zone meshes the F5 rebuild changed (every wall panel gained a PatchSeat socket; _Patched lost its tape, _Taped
gained a Flap socket, _Riveted lost its pucks; the windshield _Shattered gained PatchSeat and _Patched was rebuilt),
imports T_UI_FoamSplat (Textures/Icons, from build_repair_textures.py), and turns on "Used with Niagara Mesh Particles"
on M_Toon_Master like DamageZones (skipped if already on). The Niagara systems are made in the editor (README "Inside
repairs"). Run FlightDeck and DamageZones before it once (MI_Palette_Lamp, the F3 meshes).
EVA (F6a, build_eva.py) imports the airlock room, door, hatch, panels, lenses, rack, hull plate, suit parts, locker,
reels, D-ring, tether, grab rails, the ship's exterior hull pieces, the outer zone plates, the crew bar and its lamps,
and SM_Hold_Segment_Airlock; re-imports SM_FlightDeck_Console (new CrewBar socket); imports T_UI_HelmetFrame
(Textures/Icons, from build_eva_textures.py). The helmet, the inner door leaf and the locker's suit get
M_Windshield_Glass on their glass slot (the slot whose material is named M_Windshield_Glass). Run FlightDeck before it
once (MI_Palette_Lamp, M_Windshield_Glass). README "EVA (F6a)".
HullExterior and HazardsEVA (section 12, master's PR 25 set, Docs/Art/HazardsEVA_Brief.md) import the outside hull damage states, the CREW
OUTSIDE lamp, grab rails, the airlock, the EVA suit kit and the outside tools. The lit lenses use MI_Palette_Lamp, the
helmet bubble M_Windshield_Glass (run FlightDeck before them once). HazardsEVA (and a full run) also makes MI_Crew_Suit
(child of M_Pax_Placeholder, SwatchUV = Shuttle Orange) for the suited crew, if a PassengerBoarding run built the parent.
The PR 25 builders of SM_Tool_Mallet, _PryBar, _Scraper, _RivetGun, _HullPlate, SM_Airlock_CyclePanel and
_PlateRack were cut in the merge: those names are the F6a / F6b meshes (sets EVA and EVAJobs). The ship layout cleanup
also cut master's duplicates and superseded meshes: the SM_EVA_* suit / tether / grab rail duplicates, the side airlock
set (SM_Airlock_HatchWheel, _OuterHatchFrame / _Leaf, _InnerDoorFrame / _Leaf, _Lamp_*, _TetherAnchor, _TetherReel*,
_SuitLocker), the wingtip pods (SM_HullExt_ThrusterPod_*) and the CREW OUTSIDE plate and lamps.
ShipLayout (build_ship.py, Docs/Art/ShipLayout_Brief.md) imports the new ship: the hold / cabin tube segments, the
bulkheads, the cockpit shell, the nose cone, the rear door ring, the pillbox cap and ceiling hatch, the reel wall mount,
the copilot seat, the cockpit door leaf and the DOORS & AIR panel, and re-imports every mesh it rebuilt in place under
the same name (console, glass, reticle, Hull Status Board, hull dial face, the windshield overlays and junk, the outside
hull, wings, pods, mast, the inner door frame, the flat outer zone plate). The portholes, the bulkhead A window and the
door leaf's porthole get M_Windshield_Glass on their glass slot. Run FlightDeck before it once. README "Ship layout".
"""
import csv
import os
import sys
import unreal

SRC = os.path.dirname(os.path.abspath(__file__)).replace('\\', '/')
ROOT = '/Game/Art/FirstPlayable'
TEX_DIR, MAT_DIR, MESH_DIR = ROOT + '/Textures', ROOT + '/Materials', ROOT + '/Meshes'

at = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
log = []

# Mesh sets that can be imported on their own (see README). None = every FBX in the folder.
SETS = {
    'PassengerBoarding': [
        'SM_Pax_Hat_Fedora', 'SM_Pax_Hat_Pillbox', 'SM_Pax_Hat_SunHat', 'SM_Pax_Hat_Bowler',
        'SM_Cabin_Seat', 'SM_Cabin_Seat_BeltOpen', 'SM_Cabin_Seat_BeltBuckled',
        'SM_Bag_CarryOn', 'SM_Bag_Suitcase', 'SM_Bag_Trunk',
        'SM_Gate_DepartureBoard', 'SM_Gate_BagDropMat', 'SM_Gate_Sign', 'SM_Gate_GibbyPoster',
        'SM_Cabin_LuggageRack_Floor', 'SM_Cabin_LuggageRack_Frame',
        'SM_Cabin_SeatBeltSign', 'SM_Cabin_SeatBeltSign_FaceOn', 'SM_Cabin_SeatBeltSign_FaceOff',
    ],
    'PassengerMoods': [
        'SM_Galley_FizzDispenser', 'SM_Galley_Cup', 'SM_Cabin_Seat_CallLampOff', 'SM_Cabin_Seat_CallLampOn',
        'SM_Ctrl_SeatBeltPlate', 'SM_Ctrl_IndicatorLens_Off', 'SM_Ctrl_IndicatorLens_On',
    ],
    'FlightDeck': [
        'SM_FlightDeck_PilotSeat', 'SM_FlightDeck_Console', 'SM_FlightDeck_YokeColumn', 'SM_FlightDeck_YokeWheel',
        'SM_FlightDeck_ThrottleQuadrant', 'SM_FlightDeck_ThrottleLever',
        'SM_FlightDeck_AutoBase', 'SM_FlightDeck_AutoCap_Off', 'SM_FlightDeck_AutoCap_On',
        'SM_FlightDeck_CourseBallHousing', 'SM_FlightDeck_CourseBall', 'SM_FlightDeck_CourseBallMarker',
        'SM_FlightDeck_OffCourseLamp_Off', 'SM_FlightDeck_OffCourseLamp_On',
        'SM_FlightDeck_DialFace_Speed', 'SM_FlightDeck_DialFace_Fuel', 'SM_FlightDeck_DialNeedle',
        'SM_FlightDeck_BlankPlate', 'SM_FlightDeck_NoseBulkhead', 'SM_FlightDeck_WindshieldGlass',
        'SM_FlightDeck_DockReticle',
    ],
    'DamageZones': [
        'SM_HullBoard', 'SM_HullBoard_Lens_Off', 'SM_HullBoard_Lens_Ok', 'SM_HullBoard_Lens_Dent',
        'SM_HullBoard_Lens_Patch', 'SM_HullBoard_Lens_Hole', 'SM_HullBoard_Lens_Fire', 'SM_FlightDeck_DialFace_Hull',
        'SM_Zone_WallPanel_Intact', 'SM_Zone_WallPanel_Dented', 'SM_Zone_WallPanel_Holed', 'SM_Zone_WallPanel_Patched',
        'SM_Zone_WallPanel_Riveted', 'SM_Zone_WallPanel_Taped', 'SM_Zone_DadoVent', 'SM_Zone_TieDown_Popped',
        'SM_Zone_EngineBayPanel', 'SM_Zone_JunctionBox_Body', 'SM_Zone_JunctionBox_Door', 'SM_Zone_JunctionBox_Fuse',
        'SM_Zone_Windshield_Cracked', 'SM_Zone_Windshield_Shattered', 'SM_Zone_Windshield_Patched',
        'SM_Zone_Junk_Tray', 'SM_Zone_Junk_Tape', 'SM_Zone_Junk_Foil',
        'SM_Decal_Scorch_Wall', 'SM_Decal_Scorch_Floor',
        'SM_FX_Spark', 'SM_FX_Spark_Orange', 'SM_FX_Flame_Red', 'SM_FX_Flame_Orange', 'SM_FX_Flame_Core',
        'SM_FX_Puff', 'SM_FX_Puff_Light', 'SM_FX_Streak', 'SM_FX_Streak_Ink', 'SM_FX_Shard',
    ],
    'AsteroidField': [
        'SM_Asteroid_Small_01', 'SM_Asteroid_Small_02', 'SM_Asteroid_Small_03',
        'SM_Asteroid_Medium_01', 'SM_Asteroid_Medium_02', 'SM_Asteroid_Medium_03',
        'SM_Asteroid_Large_01', 'SM_Asteroid_Large_02', 'SM_Asteroid_Large_03',
        'SM_FX_RockChunk', 'SM_FX_RockChunk_Dark',
        'SM_FlightDeck_RadarScope', 'SM_FlightDeck_ThreatBar',
        'SM_FlightDeck_RockLamp_Off', 'SM_FlightDeck_RockLamp_On',
        'SM_FlightDeck_CollisionLamp_Off', 'SM_FlightDeck_CollisionLamp_On',
        'SM_FlightDeck_ThreatArrow_Off', 'SM_FlightDeck_ThreatArrow_On',
        'SM_FlightDeck_RadarKnobPlate', 'SM_FlightDeck_RadarKnob', 'SM_FlightDeck_Klaxon',
        'SM_FlightDeck_Console', 'SM_FlightDeck_ThrottleLever',       # re-import: new sockets, shorter shafts
    ],
    'InsideRepairs': [
        'SM_Tool_PatchPlate', *[f'SM_Tool_PatchPlate_Bead_{k:02d}' for k in range(1, 13)],
        'SM_Tool_Welder', 'SM_Tool_Welder_Needle', 'SM_Tool_WelderCable',
        'SM_Tool_TapeRoll', 'SM_Tool_TapeRoll_Low', 'SM_Tool_TapeRoll_Empty', 'SM_Tool_Wrench',
        'SM_Tool_Extinguisher', 'SM_Tool_Extinguisher_Needle', 'SM_Tool_ExtinguisherBracket',
        'SM_RepairLocker', 'SM_RepairLocker_Reel', 'SM_Poster_PatchItUp',
        'SM_Zone_TapeFlap', 'SM_Zone_Windshield_Taped', 'SM_Zone_TieDown_Bolted', 'SM_HullBoard_Lens_HoleHeld',
        'SM_FX_TapeStrip', 'SM_FX_Puff_Foam', 'SM_FX_Puff_FoamBlue', 'SM_FX_Bolt', 'SM_Decal_FoamSplat_Floor',
        # re-import: the F5 rebuild of the F3 zone meshes (PatchSeat / Flap sockets, the new patch plate)
        'SM_Zone_WallPanel_Intact', 'SM_Zone_WallPanel_Dented', 'SM_Zone_WallPanel_Holed', 'SM_Zone_WallPanel_Patched',
        'SM_Zone_WallPanel_Riveted', 'SM_Zone_WallPanel_Taped', 'SM_Zone_Windshield_Shattered',
        'SM_Zone_Windshield_Patched',
    ],
    'EVA': [
        # the airlock (AF frame)
        'SM_Airlock_Room', 'SM_Airlock_InnerDoor_Frame', 'SM_Airlock_InnerDoor_Leaf', 'SM_Airlock_InnerDoor_Wheel',
        'SM_Airlock_Porthole_Frost_1', 'SM_Airlock_Porthole_Frost_2', 'SM_Airlock_Porthole_Frost_3',
        'SM_Airlock_OuterHatch_Frame', 'SM_Airlock_OuterHatch_Leaf', 'SM_Airlock_HomeLamp_Off', 'SM_Airlock_HomeLamp_On',
        'SM_Airlock_CyclePanel', 'SM_Airlock_CycleButton',
        'SM_Airlock_Lens_Green_Off', 'SM_Airlock_Lens_Green_On', 'SM_Airlock_Lens_Orange_Off', 'SM_Airlock_Lens_Orange_On',
        'SM_Airlock_Lens_Red_Off', 'SM_Airlock_Lens_Red_On', 'SM_Airlock_PlateRack', 'SM_Tool_HullPlate',
        'SM_Airlock_DRing', 'SM_Hold_Segment_Airlock',
        # the suit, the locker, the reels, the tether
        'SM_Suit_Helmet', 'SM_Suit_Backpack', 'SM_Suit_Beacon_Off', 'SM_Suit_Beacon_On', 'SM_Suit_ChestBox',
        'SM_Suit_ChestLamp_Off', 'SM_Suit_ChestLamp_On', 'SM_Suit_Belt', 'SM_Suit_Number_1', 'SM_Suit_Number_2',
        'SM_Suit_EarNumber_1', 'SM_Suit_EarNumber_2', 'SM_SuitLocker', 'SM_SuitLocker_Suit',
        'SM_TetherReel_Body', 'SM_TetherReel_Body_Aft', 'SM_TetherReel_Drum', 'SM_TetherReel_Crank',
        'SM_TetherReel_Lever', 'SM_TetherReel_Needle', 'SM_TetherReel_Number_1', 'SM_TetherReel_Number_2',
        'SM_Tether_Segment', 'SM_Tether_Hook',
        # grab rails
        'SM_GrabRail_Straight', 'SM_GrabRail_Tube', 'SM_GrabRail_Standoff', 'SM_GrabRail_Corner90',
        'SM_GrabRail_TJunction', 'SM_GrabRail_EndHoop',
        # the exterior (HF frame) and the outer zone plates
        'SM_ShipExt_Hull', 'SM_ShipExt_Nose', 'SM_ShipExt_AirlockBlister', 'SM_ShipExt_Wing', 'SM_ShipExt_Fin',
        'SM_ShipExt_Nozzle', 'SM_ShipExt_AntennaMast', 'SM_Antenna_Dish', 'SM_Antenna_CableSegment',
        'SM_ThrusterPod_Root', 'SM_ThrusterPod_Tip', 'SM_ThrusterPod_Letter_P', 'SM_ThrusterPod_Letter_S',
        'SM_ZoneOut_Plate_Intact', 'SM_ZoneOut_Plate_Intact_Flat',
        # the flight deck: the crew bar and its lamps; re-import the console (new CrewBar socket)
        'SM_FlightDeck_CrewBar', 'SM_FlightDeck_CrewLamp_Off', 'SM_FlightDeck_CrewLamp_On',
        'SM_FlightDeck_AdriftLamp_Off', 'SM_FlightDeck_AdriftLamp_On', 'SM_FlightDeck_Console',
    ],
    'EVAJobs': [
        # F6b: the outside tools and their board (stand-alone: not placed yet, the ship layout is being redesigned)
        'SM_Tool_Mallet', 'SM_Tool_RivetGun', 'SM_Tool_Scraper', 'SM_Tool_PryBar', 'SM_Tool_LanyardCoil',
        'SM_Airlock_ToolBoard',
        # the Fixed-zone decals and the rivet
        'SM_ZoneOut_Rivet', 'SM_ZoneOut_RivetedPlate', 'SM_ZoneOut_BangedOut', 'SM_ZoneOut_BangedOut_Flat',
        # effect shards (Niagara mesh particles)
        'SM_FX_Shard_Slate', 'SM_FX_Shard_Teal', 'SM_FX_Shard_Walnut', 'SM_FX_Shard_Regolith',
        # re-import the F3 nose junk (new PeelEdge and ScrapePoint sockets; mesh unchanged)
        'SM_Zone_Junk_Tray', 'SM_Zone_Junk_Tape', 'SM_Zone_Junk_Foil',
    ],
    # Section 12 (Docs/Art/HazardsEVA_Brief.md): the outside hull, the CREW OUTSIDE lamp, EVA suit, airlock, EVA tools
    'HullExterior': [
        'SM_HullExt_Panel_Intact', 'SM_HullExt_Panel_Dented', 'SM_HullExt_Panel_Holed', 'SM_HullExt_Panel_Patched',
        'SM_HullExt_Panel_Fixed', 'SM_HullExt_Decal_Scorch', 'SM_HullExt_Decal_Dent',
        'SM_HullExt_AntennaMast', 'SM_HullExt_AntennaMast_Torn',
        'SM_HullExt_AntennaDish', 'SM_HullExt_AntennaDish_Bent', 'SM_HullExt_EngineNozzle_Intact',
        'SM_HullExt_EngineNozzle_Scorched',
    ],
    'HazardsEVA': [          # master's 'EVA' set; the clashing names are left to the F6a / F6b sets
        # the ship layout cleanup kept only the 4-player helmet bands (on SM_Suit_Helmet's neck ring pivot)
        'SM_EVA_HelmetBand_1', 'SM_EVA_HelmetBand_2', 'SM_EVA_HelmetBand_3', 'SM_EVA_HelmetBand_4',
    ],
    # Docs/Art/ShipLayout_Brief.md (build_ship.py): new meshes, then the ones rebuilt in place under the same name
    'ShipLayout': [
        'SM_Ship_HoldSegment', 'SM_Ship_AftBulkhead', 'SM_Ship_BulkheadA', 'SM_Ship_CabinSegment',
        'SM_Ship_CabinSegment_Twin', 'SM_Ship_BulkheadB', 'SM_Ship_CockpitShell', 'SM_HullBoard_RoofMount',
        'SM_ShipExt_NoseCone', 'SM_ShipExt_RearDoorRing', 'SM_ShipExt_PillboxCap', 'SM_Cabin_CeilingHatch',
        'SM_TetherReel_WallMount', 'SM_FlightDeck_CopilotSeat', 'SM_CockpitDoor_Leaf', 'SM_FlightDeck_DoorAirPanel',
        # rebuilt in place
        'SM_FlightDeck_Console', 'SM_FlightDeck_WindshieldGlass', 'SM_FlightDeck_DockReticle', 'SM_HullBoard',
        'SM_FlightDeck_DialFace_Hull', 'SM_Zone_Windshield_Cracked', 'SM_Zone_Windshield_Shattered',
        'SM_Zone_Windshield_Patched', 'SM_Zone_Windshield_Taped', 'SM_Zone_Junk_Tray', 'SM_Zone_Junk_Tape',
        'SM_Zone_Junk_Foil', 'SM_Airlock_InnerDoor_Frame', 'SM_ShipExt_Hull', 'SM_ShipExt_Wing', 'SM_ThrusterPod_Root',
        'SM_ThrusterPod_Tip', 'SM_ShipExt_AntennaMast', 'SM_ZoneOut_Plate_Intact_Flat',
        # Review 1: the pilot seat (cushion colour on the back) and the CYCLE panel (Lamp_Loose)
        'SM_FlightDeck_PilotSeat', 'SM_Airlock_CyclePanel',
    ],
    # Docs/Art/Pillbox_Brief.md (build_pillbox.py): the roof Rock-Buster turret (milestone 5, P1-P2)
    'Pillbox': [
        'SM_Pillbox_Collar', 'SM_Pillbox_Bubble', 'SM_Pillbox_Barrel', 'SM_Pillbox_HeatNeedle',
        'SM_Pillbox_Lamp_Safe_Off', 'SM_Pillbox_Lamp_Safe_On', 'SM_Pillbox_Lamp_Hot_Off', 'SM_Pillbox_Lamp_Hot_On',
        'SM_Pillbox_RopeLadder_Rolled', 'SM_Pillbox_RopeLadder_Down', 'SM_Pillbox_Bolt',
    ],
}
# UI icon textures per set (PNG in Textures/Icons, from build_mood_icons.py). A full run imports every icon there.
SET_ICONS = {
    'PassengerMoods': ['T_Mood_Happy', 'T_Mood_Fine', 'T_Mood_Uneasy', 'T_Mood_Upset', 'T_Mood_Furious',
                       'T_Want_Drink', 'T_Want_Calm', 'T_Want_Stretch'],
    'InsideRepairs': ['T_UI_FoamSplat'],      # from build_repair_textures.py
    'EVA': ['T_UI_HelmetFrame'],              # from build_eva_textures.py
}
ONLY_SET = sys.argv[sys.argv.index('--set') + 1] if '--set' in sys.argv else None
ONLY = set(SETS[ONLY_SET]) if ONLY_SET else None
PAX_MATS = ONLY_SET in (None, 'PassengerBoarding')     # only these runs rebuild the stage 7 materials
# Meshes whose slot 0 gets MI_Palette_Sign (1.5x glow) instead of MI_Palette (6x): lit sign faces (6x washes thin Ink
# text out).
SIGN_FACES = {'SM_Cabin_SeatBeltSign_FaceOn'}
# Lamps whose hue carries meaning: slot 0 gets MI_Palette_Lamp (exposure-compensated emissive, ArtStyle "Emissive lamps
# keep their hue"). The lit call lens moved here from SIGN_FACES (its Signal Blue must stay blue, not clip to cyan).
# A --set PassengerMoods run only loads MI_Palette_Lamp (falls back to MI_Palette if a FlightDeck run never built it).
# Follow-up: add SM_Cabin_Seat_BeltBuckled, SM_Ctrl_IndicatorLens_On.
LAMPS = {'SM_FlightDeck_AutoCap_On', 'SM_FlightDeck_OffCourseLamp_On', 'SM_Cabin_Seat_CallLampOn',
         # F3 damage zones: the lit board lenses (their Ink marks sit on non-glow cells, so they stay dark) and the
         # glowing particle shapes. SM_HullBoard_Lens_Off, the puffs, the streaks and the shard stay on MI_Palette.
         'SM_HullBoard_Lens_Ok', 'SM_HullBoard_Lens_Dent', 'SM_HullBoard_Lens_Patch', 'SM_HullBoard_Lens_Hole',
         'SM_HullBoard_Lens_Fire', 'SM_FX_Spark', 'SM_FX_Spark_Orange', 'SM_FX_Flame_Red', 'SM_FX_Flame_Orange',
         'SM_FX_Flame_Core',
         # F3 round 3 fix R3-1: the green push-button cap (GoGreen_Lamp cell; launch-ready, preflight, arrival buttons)
         'SM_Ctrl_Button_Cap_Green',
         # F4 asteroid field: the lit threat-bar lenses (their legends sit on non-glow cells, so they stay dark)
         'SM_FlightDeck_RockLamp_On', 'SM_FlightDeck_CollisionLamp_On', 'SM_FlightDeck_ThreatArrow_On',
         # F5 inside repairs: the zap bolt (Starlight glow) and the amber HOLE-held board lens
         'SM_FX_Bolt', 'SM_HullBoard_Lens_HoleHeld',
         # F6a EVA: the lit lenses (their Ink marks sit on non-glow cells, so they stay dark)
         'SM_Airlock_Lens_Green_On', 'SM_Airlock_Lens_Orange_On', 'SM_Airlock_Lens_Red_On', 'SM_Airlock_HomeLamp_On',
         'SM_Suit_ChestLamp_On', 'SM_Suit_Beacon_On', 'SM_FlightDeck_CrewLamp_On', 'SM_FlightDeck_AdriftLamp_On',
         # Pillbox: the lit lamps and the zap-ring bolt
         'SM_Pillbox_Lamp_Safe_On', 'SM_Pillbox_Lamp_Hot_On', 'SM_Pillbox_Bolt',
         # (the PR 25 CREW OUTSIDE lens, airlock lamps and chest box were cut in the ship layout cleanup; the DOORS & AIR
         # panel uses the F6a airlock lenses above)
         }
# The one translucent mesh: slot 0 gets M_Windshield_Glass (opacity 0.0 body -> 0.30 by vertex alpha for the glints).
GLASS = {'SM_FlightDeck_WindshieldGlass'}
# F6a: two-slot meshes whose glass slot (the one imported from the Blender material M_Windshield_Glass) gets it; the
# other slot stays on MI_Palette. Matched by slot name, not index, so an importer's slot order can't swap them.
UCX_SHELL = {'SM_ShipExt_NoseCone'}   # in-level fix: a shell of skin slabs round the cockpit (not Complex-as-Simple)
GLASS_SLOTS = {'SM_Suit_Helmet', 'SM_Airlock_InnerDoor_Leaf', 'SM_SuitLocker_Suit',
               # ship layout: the porthole glass, bulkhead A's window, the cockpit door's porthole
               'SM_Ship_HoldSegment', 'SM_Ship_CabinSegment', 'SM_Ship_CabinSegment_Twin', 'SM_Ship_BulkheadA',
               'SM_CockpitDoor_Leaf',
               # Pillbox: the dome and the gunsight glass
               'SM_Pillbox_Bubble'}
RAIL_LOD1 = {'SM_GrabRail_Tube', 'SM_GrabRail_Straight'}      # EVA Review 1; _Standoff: no LOD, a 2,500 cm cull distance in AGrabRail
FD_MATS = ONLY_SET in (None, 'FlightDeck')      # only these runs touch the flight deck materials and M_Toon_Master's switch
# Passenger body tints: MI name -> Palette.csv swatch (the brief's allowed list; never orange, teal, skin or reserved).
PAX_TINTS = {'MI_Pax_Regolith': 'Regolith', 'MI_Pax_SunsetHaze': 'SunsetHaze', 'MI_Pax_PanelSlate': 'PanelSlate',
             'MI_Pax_WalnutVeneer': 'WalnutVeneer', 'MI_Pax_StationPanel': 'StationPanel'}


def task(filename, dest, options=None):
    t = unreal.AssetImportTask()
    t.set_editor_property('filename', filename)
    t.set_editor_property('destination_path', dest)
    t.set_editor_property('automated', True)
    t.set_editor_property('replace_existing', True)
    t.set_editor_property('save', False)
    if options is not None:
        t.set_editor_property('options', options)
    return t


def ucx_default_flag(sm):
    """Sets a UCX_SHELL mesh's collision complexity to Default (simple = its UCX hulls). Returns the old flag or None.
    The body setup only cooks its convex hulls when the flag is not Complex-as-Simple, and a reimport copies the
    old flag onto the new body setup (CopyBodySetupProperty), so this must run BEFORE the import: flipping it after
    leaves a body cooked without hulls (in-level retest: no simple collision until a second import)."""
    body = sm.get_editor_property('body_setup')
    if not body:
        return None
    old = body.get_editor_property('collision_trace_flag')
    if old != unreal.CollisionTraceFlag.CTF_USE_DEFAULT:
        sm.modify()
        body.set_editor_property('collision_trace_flag', unreal.CollisionTraceFlag.CTF_USE_DEFAULT)
    return old


def recook_collision(sm):
    """Forces the body setup to drop its cooked physics and cook again from the current flag and hulls.
    UStaticMesh::PostEditChangeProperty on bSupportPhysicalMaterialMasks runs BodySetup InvalidatePhysicsData +
    CreatePhysicsMeshes (then a silent Build); ALWAYS makes it fire although the value is unchanged."""
    sm.modify()
    sm.set_editor_property('support_physical_material_masks', sm.get_editor_property('support_physical_material_masks'),
                           unreal.PropertyAccessChangeNotifyMode.ALWAYS)


# ---------------------------------------------------------------- textures
# A set-only run keeps the existing palette textures and M_Toon_Master (they are shared by every kit mesh).
KIT_BASE = ONLY is None or not all(eal.does_asset_exist(p) for p in (
    TEX_DIR + '/T_Palette_BaseColor', TEX_DIR + '/T_Palette_RMA', MAT_DIR + '/M_Toon_Master', MAT_DIR + '/MI_Palette',
    MAT_DIR + '/MI_CRT_Screen'))
PALETTE = KIT_BASE or ONLY_SET in ('FlightDeck', 'AsteroidField')   # cell 22 (Earth Sky); cells 24-26 (F4 rocks, scope)
if PALETTE:
    at.import_asset_tasks([task(f'{SRC}/Textures/T_Palette_BaseColor.png', TEX_DIR),
                           task(f'{SRC}/Textures/T_Palette_RMA.png', TEX_DIR)])
tex_col = unreal.load_asset(TEX_DIR + '/T_Palette_BaseColor')
tex_rma = unreal.load_asset(TEX_DIR + '/T_Palette_RMA')
for tex, srgb in ((tex_col, True), (tex_rma, False)) if PALETTE else ():
    tex.set_editor_property('srgb', srgb)
    tex.set_editor_property('filter', unreal.TextureFilter.TF_NEAREST)
    tex.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    tex.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_PIXELS2D)
    tex.modify()
    log.append(f'{tex.get_name()}: {tex.blueprint_get_size_x()} x {tex.blueprint_get_size_y()}, sRGB {srgb}, nearest, no mips')


# ---------------------------------------------------------------- materials
def get_or_create(name, path, cls, factory):
    full = f'{path}/{name}'
    if eal.does_asset_exist(full):
        return unreal.load_asset(full)
    return at.create_asset(name, path, cls, factory)


def build_kit_materials():
    """M_Toon_Master, MI_Palette, M_CRT_Screen, MI_CRT_Screen (unchanged from the cargo-run import)."""
    master = get_or_create('M_Toon_Master', MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(master)
    s_col = mel.create_material_expression(master, unreal.MaterialExpressionTextureSampleParameter2D, -700, -100)
    s_col.set_editor_property('parameter_name', 'PaletteColor')
    s_col.set_editor_property('texture', tex_col)
    s_col.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    s_rma = mel.create_material_expression(master, unreal.MaterialExpressionTextureSampleParameter2D, -700, 250)
    s_rma.set_editor_property('parameter_name', 'PaletteRMA')
    s_rma.set_editor_property('texture', tex_rma)
    s_rma.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    glow = mel.create_material_expression(master, unreal.MaterialExpressionScalarParameter, -700, 550)
    glow.set_editor_property('parameter_name', 'EmissiveStrength')
    glow.set_editor_property('default_value', 6.0)
    m1 = mel.create_material_expression(master, unreal.MaterialExpressionMultiply, -350, 300)
    m2 = mel.create_material_expression(master, unreal.MaterialExpressionMultiply, -200, 400)
    mel.connect_material_property(s_col, 'RGB', unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(s_rma, 'R', unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(s_rma, 'G', unreal.MaterialProperty.MP_METALLIC)
    mel.connect_material_expressions(s_col, 'RGB', m1, 'A')
    mel.connect_material_expressions(s_rma, 'B', m1, 'B')
    mel.connect_material_expressions(m1, '', m2, 'A')
    mel.connect_material_expressions(glow, '', m2, 'B')
    mel.connect_material_property(m2, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(master)

    mi_pal = get_or_create('MI_Palette', MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi_pal, master)

    screen = get_or_create('M_CRT_Screen', MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(screen)
    c_base = mel.create_material_expression(screen, unreal.MaterialExpressionVectorParameter, -500, 0)
    c_base.set_editor_property('parameter_name', 'ScreenBase')
    c_base.set_editor_property('default_value', unreal.LinearColor(0.007, 0.008, 0.027, 1))   # Deep Space #14172E
    c_glow = mel.create_material_expression(screen, unreal.MaterialExpressionVectorParameter, -500, 250)
    c_glow.set_editor_property('parameter_name', 'ScreenGlow')
    c_glow.set_editor_property('default_value', unreal.LinearColor(0.027, 0.552, 0.479, 1))   # Go Green #2EC4B6
    c_str = mel.create_material_expression(screen, unreal.MaterialExpressionScalarParameter, -500, 450)
    c_str.set_editor_property('parameter_name', 'GlowStrength')
    c_str.set_editor_property('default_value', 0.6)
    c_mul = mel.create_material_expression(screen, unreal.MaterialExpressionMultiply, -250, 300)
    c_rough = mel.create_material_expression(screen, unreal.MaterialExpressionConstant, -250, 100)
    c_rough.set_editor_property('r', 0.2)
    mel.connect_material_property(c_base, '', unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(c_rough, '', unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_expressions(c_glow, '', c_mul, 'A')
    mel.connect_material_expressions(c_str, '', c_mul, 'B')
    mel.connect_material_property(c_mul, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(screen)
    mi_scr = get_or_create('MI_CRT_Screen', MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi_scr, screen)
    return master, mi_pal, mi_scr


if KIT_BASE:
    master, mi_pal, mi_scr = build_kit_materials()
else:
    master = unreal.load_asset(MAT_DIR + '/M_Toon_Master')
    mi_pal = unreal.load_asset(MAT_DIR + '/MI_Palette')
    mi_scr = unreal.load_asset(MAT_DIR + '/MI_CRT_Screen')


def build_pax_materials():
    """MI_Palette_Sign, M_Pax_Placeholder and the MI_Pax_* tints (stage 7)."""
    # lit sign faces: same master, softer glow so the Ink text survives bloom
    mi_sign = get_or_create('MI_Palette_Sign', MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi_sign, master)
    mel.set_material_instance_scalar_parameter_value(mi_sign, 'EmissiveStrength', 1.5)

    # ---------------------------------------------------------------- passenger placeholder tint (stage 7)
    # Samples the palette at a constant UV (SwatchUV), so the template mannequin's own UVs don't matter and the
    # palette-texture rule holds. UE's texture V runs top-down: SwatchUV = (U, 1 - V) from Palette.csv.
    pax = get_or_create('M_Pax_Placeholder', MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    pax.set_editor_property('used_with_skeletal_mesh', True)
    mel.delete_all_material_expressions(pax)
    p_uv = mel.create_material_expression(pax, unreal.MaterialExpressionVectorParameter, -1000, 100)
    p_uv.set_editor_property('parameter_name', 'SwatchUV')
    p_uv.set_editor_property('default_value', unreal.LinearColor(0.9375, 0.625, 0, 0))     # Regolith
    p_mask = mel.create_material_expression(pax, unreal.MaterialExpressionComponentMask, -800, 100)
    p_mask.set_editor_property('r', True)
    p_mask.set_editor_property('g', True)
    p_mask.set_editor_property('b', False)
    p_mask.set_editor_property('a', False)
    p_col = mel.create_material_expression(pax, unreal.MaterialExpressionTextureSampleParameter2D, -550, -100)
    p_col.set_editor_property('parameter_name', 'PaletteColor')
    p_col.set_editor_property('texture', tex_col)
    p_col.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    p_rma = mel.create_material_expression(pax, unreal.MaterialExpressionTextureSampleParameter2D, -550, 250)
    p_rma.set_editor_property('parameter_name', 'PaletteRMA')
    p_rma.set_editor_property('texture', tex_rma)
    p_rma.set_editor_property('sampler_type', unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    mel.connect_material_expressions(p_uv, '', p_mask, '')
    mel.connect_material_expressions(p_mask, '', p_col, 'UVs')
    mel.connect_material_expressions(p_mask, '', p_rma, 'UVs')
    mel.connect_material_property(p_col, 'RGB', unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(p_rma, 'R', unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(p_rma, 'G', unreal.MaterialProperty.MP_METALLIC)
    mel.recompile_material(pax)

    with open(f'{SRC}/Textures/Palette.csv', newline='') as f:
        SWATCH_UV = {r['Name']: (float(r['U']), float(r['V'])) for r in csv.DictReader(f)}
    for mi_name, sw in PAX_TINTS.items():
        mi = get_or_create(mi_name, MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(mi, pax)
        u, v = SWATCH_UV[sw]
        mel.set_material_instance_vector_parameter_value(mi, 'SwatchUV', unreal.LinearColor(u, 1.0 - v, 0, 0))
        log.append(f'{mi_name}: SwatchUV ({u:.4f}, {1.0 - v:.4f}) = {sw}')
    return mi_sign


if PAX_MATS:
    mi_sign = build_pax_materials()
else:
    mi_sign = unreal.load_asset(MAT_DIR + '/MI_Palette_Sign') if eal.does_asset_exist(MAT_DIR + '/MI_Palette_Sign') else mi_pal

def ensure_exposure_switch(mat):
    """Adds the static switch ExposureCompensate (default False) in front of M_Toon_Master's Emissive input: True
    multiplies the existing emissive term by EyeAdaptationInverse (as M_PaxIcon does), False passes it through
    unchanged. Leaves the rest of the graph alone; does nothing if the switch is already there."""
    emi = unreal.MaterialProperty.MP_EMISSIVE_COLOR
    cur = mel.get_material_property_input_node(mat, emi)
    if isinstance(cur, unreal.MaterialExpressionStaticSwitchParameter) and \
            str(cur.get_editor_property('parameter_name')) == 'ExposureCompensate':
        log.append('M_Toon_Master: ExposureCompensate switch already in place')
        return False
    if cur is None:
        log.append('M_Toon_Master: ERROR nothing is wired to Emissive, switch not added')
        return False
    try:
        out_name = mel.get_material_property_input_node_output_name(mat, emi)
    except AttributeError:
        out_name = ''
    eai = mel.create_material_expression(mat, unreal.MaterialExpressionEyeAdaptationInverse, -200, 650)
    mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -50, 520)
    sw = mel.create_material_expression(mat, unreal.MaterialExpressionStaticSwitchParameter, 100, 420)
    sw.set_editor_property('parameter_name', 'ExposureCompensate')
    sw.set_editor_property('default_value', False)
    ok = [mel.connect_material_expressions(cur, out_name, mul, 'A'),
          mel.connect_material_expressions(eai, '', mul, 'B'),
          mel.connect_material_expressions(mul, '', sw, 'True'),
          mel.connect_material_expressions(cur, out_name, sw, 'False'),
          mel.connect_material_property(sw, '', emi)]
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    log.append(f'M_Toon_Master: ExposureCompensate switch added (links ok: {ok})')
    return True


def build_flightdeck_materials():
    """ExposureCompensate on M_Toon_Master, MI_Palette_Lamp and M_Windshield_Glass (flight deck brief, F1)."""
    ensure_exposure_switch(master)
    lamp = get_or_create('MI_Palette_Lamp', MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(lamp, master)
    mel.set_material_instance_scalar_parameter_value(lamp, 'EmissiveStrength', 1.0)   # tune 0.6-2.0 in PIE, one value
    mel.set_material_instance_static_switch_parameter_value(lamp, 'ExposureCompensate', True)
    mel.update_material_instance(lamp)
    log.append(f'MI_Palette_Lamp: EmissiveStrength {mel.get_material_instance_scalar_parameter_value(lamp, "EmissiveStrength")}, '
               f'ExposureCompensate {mel.get_material_instance_static_switch_parameter_value(lamp, "ExposureCompensate")}')

    glass = get_or_create('M_Windshield_Glass', MAT_DIR, unreal.Material, unreal.MaterialFactoryNew())
    glass.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    glass.set_editor_property('translucency_lighting_mode', unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    glass.set_editor_property('two_sided', False)
    mel.delete_all_material_expressions(glass)
    g_col = mel.create_material_expression(glass, unreal.MaterialExpressionVectorParameter, -600, -100)
    g_col.set_editor_property('parameter_name', 'GlassColor')
    g_col.set_editor_property('default_value', unreal.LinearColor(1.0, 0.922, 0.686, 1))     # Starlight #FFF6D8, linear
    g_rgh = mel.create_material_expression(glass, unreal.MaterialExpressionConstant, -600, 100)
    g_rgh.set_editor_property('r', 0.2)
    g_spc = mel.create_material_expression(glass, unreal.MaterialExpressionConstant, -600, 200)
    g_spc.set_editor_property('r', 0.5)
    g_vc = mel.create_material_expression(glass, unreal.MaterialExpressionVertexColor, -800, 400)
    g_o0 = mel.create_material_expression(glass, unreal.MaterialExpressionScalarParameter, -800, 300)
    g_o0.set_editor_property('parameter_name', 'OpacityBase')
    g_o0.set_editor_property('default_value', 0.0)     # body: no veil (F4 Review 1; was 0.06, tinted space brown)
    g_o1 = mel.create_material_expression(glass, unreal.MaterialExpressionScalarParameter, -800, 350)
    g_o1.set_editor_property('parameter_name', 'OpacityGlint')
    g_o1.set_editor_property('default_value', 0.30)
    g_lp = mel.create_material_expression(glass, unreal.MaterialExpressionLinearInterpolate, -400, 350)
    mel.connect_material_expressions(g_o0, '', g_lp, 'A')
    mel.connect_material_expressions(g_o1, '', g_lp, 'B')
    mel.connect_material_expressions(g_vc, 'A', g_lp, 'Alpha')
    mel.connect_material_property(g_col, '', unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(g_rgh, '', unreal.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(g_spc, '', unreal.MaterialProperty.MP_SPECULAR)
    mel.connect_material_property(g_lp, '', unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(glass)
    log.append('M_Windshield_Glass: translucent, Surface ForwardShading, Starlight, opacity lerp(0.0, 0.30, vertex alpha), roughness 0.2, specular 0.5')
    return lamp, glass


if FD_MATS:
    mi_lamp, m_glass = build_flightdeck_materials()
else:
    mi_lamp = unreal.load_asset(MAT_DIR + '/MI_Palette_Lamp') if eal.does_asset_exist(MAT_DIR + '/MI_Palette_Lamp') else mi_pal
    m_glass = unreal.load_asset(MAT_DIR + '/M_Windshield_Glass') if eal.does_asset_exist(MAT_DIR + '/M_Windshield_Glass') else mi_pal
if not eal.does_asset_exist(MAT_DIR + '/MI_Palette_Lamp'):
    log.append('NOTE MI_Palette_Lamp missing: lamps use MI_Palette (run --set FlightDeck first)')

if ONLY_SET in (None, 'HazardsEVA'):
    # Section 12: the suited crew mannequin's tint (child of M_Pax_Placeholder, SwatchUV = Shuttle Orange)
    _pax = MAT_DIR + '/M_Pax_Placeholder'
    if eal.does_asset_exist(_pax):
        with open(f'{SRC}/Textures/Palette.csv', newline='') as f:
            _uv = {r['Name']: (float(r['U']), float(r['V'])) for r in csv.DictReader(f)}['ShuttleOrange']
        _mi = get_or_create('MI_Crew_Suit', MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(_mi, unreal.load_asset(_pax))
        mel.set_material_instance_vector_parameter_value(_mi, 'SwatchUV', unreal.LinearColor(_uv[0], 1.0 - _uv[1], 0, 0))
        eal.save_loaded_asset(_mi)
        log.append(f'MI_Crew_Suit: SwatchUV ({_uv[0]:.4f}, {1.0 - _uv[1]:.4f}) = ShuttleOrange')
    else:
        log.append('NOTE M_Pax_Placeholder missing: MI_Crew_Suit not made (run --set PassengerBoarding first)')

if ONLY_SET in (None, 'DamageZones', 'InsideRepairs', 'EVAJobs'):
    # F3 / F5: the particle shapes (SM_FX_*) are Niagara mesh particles. The usage flag must be saved on the parent material
    # or a cooked build draws them with the default material (the editor only sets it on the fly).
    _m = unreal.load_asset(MAT_DIR + '/M_Toon_Master')
    try:
        if _m.get_editor_property('used_with_niagara_mesh_particles'):
            log.append('M_Toon_Master: Used with Niagara Mesh Particles already on')
        else:
            _m.set_editor_property('used_with_niagara_mesh_particles', True)
            mel.recompile_material(_m)
            _m.modify()
            eal.save_loaded_asset(_m)
            log.append('M_Toon_Master: Used with Niagara Mesh Particles turned on')
    except Exception as e:  # property name differs in this engine build: editor-operator ticks it by hand
        log.append(f'M_Toon_Master: ERROR could not set Used with Niagara Mesh Particles ({e}); tick it by hand '
                   '(Details > Usage) and save')

AF_MATS = ONLY_SET in (None, 'AsteroidField')   # only these runs touch RimLight, MI_Palette_Rock and the radar textures
ROCKS_ = {n for n in SETS['AsteroidField'] if n.startswith('SM_Asteroid_')}


def ensure_rim_switch(mat):
    """Adds the static switch RimLight (default False) in front of M_Toon_Master's Emissive input: True adds
    RimColour x RimStrength x Fresnel(exponent 3, base reflect 0) x EyeAdaptationInverse to the existing emissive term
    (the rim holds at any exposure, like the lamps), False passes it through unchanged. Leaves the rest of the graph
    alone; does nothing if the switch is already there (F4 asteroid field brief, section 1)."""
    emi = unreal.MaterialProperty.MP_EMISSIVE_COLOR
    cur = mel.get_material_property_input_node(mat, emi)
    if isinstance(cur, unreal.MaterialExpressionStaticSwitchParameter) and \
            str(cur.get_editor_property('parameter_name')) == 'RimLight':
        log.append('M_Toon_Master: RimLight switch already in place')
        return False
    if cur is None:
        log.append('M_Toon_Master: ERROR nothing is wired to Emissive, RimLight not added')
        return False
    try:
        out_name = mel.get_material_property_input_node_output_name(mat, emi)
    except AttributeError:
        out_name = ''
    fr = mel.create_material_expression(mat, unreal.MaterialExpressionFresnel, -350, 820)
    fr.set_editor_property('exponent', 3.0)
    fr.set_editor_property('base_reflect_fraction', 0.0)
    rs = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -350, 950)
    rs.set_editor_property('parameter_name', 'RimStrength')
    rs.set_editor_property('default_value', 0.6)
    rc = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -350, 1050)
    rc.set_editor_property('parameter_name', 'RimColour')
    rc.set_editor_property('default_value', unreal.LinearColor(1.0, 0.922, 0.686, 1))     # Starlight #FFF6D8, linear
    eai = mel.create_material_expression(mat, unreal.MaterialExpressionEyeAdaptationInverse, -350, 1180)
    m1 = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -180, 880)
    m2 = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -60, 960)
    m3 = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, 60, 1040)
    add = mel.create_material_expression(mat, unreal.MaterialExpressionAdd, 200, 820)
    sw = mel.create_material_expression(mat, unreal.MaterialExpressionStaticSwitchParameter, 350, 720)
    sw.set_editor_property('parameter_name', 'RimLight')
    sw.set_editor_property('default_value', False)
    ok = [mel.connect_material_expressions(fr, '', m1, 'A'),
          mel.connect_material_expressions(rs, '', m1, 'B'),
          mel.connect_material_expressions(m1, '', m2, 'A'),
          mel.connect_material_expressions(rc, '', m2, 'B'),
          mel.connect_material_expressions(m2, '', m3, 'A'),
          mel.connect_material_expressions(eai, '', m3, 'B'),
          mel.connect_material_expressions(cur, out_name, add, 'A'),
          mel.connect_material_expressions(m3, '', add, 'B'),
          mel.connect_material_expressions(add, '', sw, 'True'),
          mel.connect_material_expressions(cur, out_name, sw, 'False'),
          mel.connect_material_property(sw, '', emi)]
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    log.append(f'M_Toon_Master: RimLight switch added (links ok: {ok})')
    return True


def build_asteroid_materials():
    """RimLight on M_Toon_Master and MI_Palette_Rock (F4 asteroid field brief, section 1)."""
    ensure_rim_switch(master)
    rock = get_or_create('MI_Palette_Rock', MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(rock, master)
    mel.set_material_instance_static_switch_parameter_value(rock, 'RimLight', True)
    mel.set_material_instance_scalar_parameter_value(rock, 'RimStrength', 0.6)          # tune once in PIE, one value
    mel.set_material_instance_vector_parameter_value(rock, 'RimColour', unreal.LinearColor(1.0, 0.922, 0.686, 1))
    mel.update_material_instance(rock)
    log.append(f'MI_Palette_Rock: RimLight {mel.get_material_instance_static_switch_parameter_value(rock, "RimLight")}, '
               f'RimStrength {mel.get_material_instance_scalar_parameter_value(rock, "RimStrength")}')
    return rock


if AF_MATS:
    mi_rock = build_asteroid_materials()
else:
    mi_rock = unreal.load_asset(MAT_DIR + '/MI_Palette_Rock') if eal.does_asset_exist(MAT_DIR + '/MI_Palette_Rock') else mi_pal
m_scope = unreal.load_asset(MAT_DIR + '/M_RadarScope') if eal.does_asset_exist(MAT_DIR + '/M_RadarScope') else None
if AF_MATS and m_scope is None:
    log.append('NOTE M_RadarScope missing: the scope screen keeps MI_Palette until editor-operator builds it (README), '
               'then re-run --set AsteroidField or set slot 1 by hand')

# ---------------------------------------------------------------- radar scope textures (F4)
# Linear (sRGB off), no mips, never streamed; UserInterface2D for the graticule and the marks, Masks for the noise,
# Nearest filter on the noise only (chunky snow).
RADAR_SRC, RADAR_DIR = f'{SRC}/Textures/Radar', TEX_DIR + '/Radar'
RADAR_TEX = ['T_RadarScope_Graticule', 'T_RadarScope_Noise', 'T_RadarScope_Blip', 'T_RadarScope_Ring', 'T_RadarScope_Bracket']
if AF_MATS:
    rt_tasks = []
    for n in RADAR_TEX:
        if os.path.isfile(f'{RADAR_SRC}/{n}.png'):
            rt_tasks.append(task(f'{RADAR_SRC}/{n}.png', RADAR_DIR))
        else:
            log.append(f'MISSING PNG {n}.png (run build_radar_textures.py first)')
    if rt_tasks:
        at.import_asset_tasks(rt_tasks)
    for n in RADAR_TEX:
        tex = unreal.load_asset(f'{RADAR_DIR}/{n}')
        if not isinstance(tex, unreal.Texture2D):
            log.append(f'MISSING texture {RADAR_DIR}/{n}')
            continue
        noise = n == 'T_RadarScope_Noise'
        tex.set_editor_property('srgb', False)
        tex.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_MASKS if noise
                                else unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        if noise:
            tex.set_editor_property('filter', unreal.TextureFilter.TF_NEAREST)
        tex.set_editor_property('never_stream', True)
        tex.modify()
        log.append(f'{n}: {tex.blueprint_get_size_x()} x {tex.blueprint_get_size_y()}, sRGB {tex.get_editor_property("srgb")}, '
                   f'{tex.get_editor_property("compression_settings")}, filter {tex.get_editor_property("filter")}, no mips')

# ---------------------------------------------------------------- UI icons (stage 12 mood faces and want bubbles)
# sRGB, UserInterface2D (RGBA), mips on (SimpleAverage) so an icon drawn in world space far away doesn't shimmer,
# never streamed, filter left at the default.
ICON_SRC, ICON_DIR = f'{SRC}/Textures/Icons', TEX_DIR + '/Icons'
if ONLY_SET:
    ICON_NAMES = SET_ICONS.get(ONLY_SET, [])
else:
    ICON_NAMES = sorted(fn[:-4] for fn in os.listdir(ICON_SRC) if fn.lower().endswith('.png')) if os.path.isdir(ICON_SRC) else []
icon_tasks = []
for n in ICON_NAMES:
    if os.path.isfile(f'{ICON_SRC}/{n}.png'):
        icon_tasks.append(task(f'{ICON_SRC}/{n}.png', ICON_DIR))
    else:
        log.append(f'MISSING PNG {n}.png (run build_mood_icons.py / build_repair_textures.py first)')
if icon_tasks:
    at.import_asset_tasks(icon_tasks)
for n in ICON_NAMES:
    tex = unreal.load_asset(f'{ICON_DIR}/{n}')
    if not isinstance(tex, unreal.Texture2D):
        log.append(f'MISSING texture {ICON_DIR}/{n}')
        continue
    tex.set_editor_property('srgb', True)
    tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_EDITOR_ICON)
    tex.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
    tex.set_editor_property('never_stream', True)
    tex.modify()
    log.append(f'{n}: {tex.blueprint_get_size_x()} x {tex.blueprint_get_size_y()}, sRGB {tex.get_editor_property("srgb")}, '
               f'{tex.get_editor_property("compression_settings")}, mips {tex.get_editor_property("mip_gen_settings")}, '
               f'never stream {tex.get_editor_property("never_stream")}')

# ---------------------------------------------------------------- meshes (legacy FBX path: honours UCX and our options)
unreal.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 0')
fbx_dir = f'{SRC}/FBX'
FBX_NAMES = [fn[:-4] for fn in sorted(os.listdir(fbx_dir))
             if fn.lower().endswith('.fbx') and (ONLY is None or fn[:-4] in ONLY)]
if ONLY:
    for n in sorted(ONLY - set(FBX_NAMES)):
        log.append(f'MISSING FBX {n}.fbx (run build_first_playable.py first)')
tasks = []
for fn in [n + '.fbx' for n in FBX_NAMES]:
    ui = unreal.FbxImportUI()
    ui.set_editor_property('import_mesh', True)
    ui.set_editor_property('import_as_skeletal', False)
    ui.set_editor_property('import_materials', False)
    ui.set_editor_property('import_textures', False)
    ui.set_editor_property('import_animations', False)
    ui.set_editor_property('mesh_type_to_import', unreal.FBXImportType.FBXIT_STATIC_MESH)
    sd = ui.static_mesh_import_data
    sd.set_editor_property('combine_meshes', True)
    sd.set_editor_property('auto_generate_collision', False)
    sd.set_editor_property('generate_lightmap_u_vs', True)
    sd.set_editor_property('one_convex_hull_per_ucx', True)
    # FBX is written in metres (UnitScaleFactor 100); without this the legacy importer reads 1 m as 1 cm.
    sd.set_editor_property('convert_scene_unit', True)
    tasks.append(task(f'{fbx_dir}/{fn}', MESH_DIR, ui))
    # Re-runs: the legacy factory reimports an existing mesh with the asset's stored import data, not `ui`.
    old = f'{MESH_DIR}/{fn[:-4]}'
    if eal.does_asset_exist(old):
        aid = unreal.load_asset(old).get_editor_property('asset_import_data')
        if isinstance(aid, unreal.FbxStaticMeshImportData):
            aid.set_editor_property('convert_scene_unit', True)
        if fn[:-4] in UCX_SHELL:       # before the import, so the import cooks the UCX shell (see ucx_default_flag)
            try:
                was = ucx_default_flag(unreal.load_asset(old))
                log.append(f'{fn[:-4]}: collision complexity before import {was} -> Default')
            except Exception as e_:
                log.append(f'{fn[:-4]}: could not set the collision complexity before import ({e_})')
at.import_asset_tasks(tasks)
unreal.SystemLibrary.execute_console_command(None, 'Interchange.FeatureFlags.Import.FBX 1')

def fix_sockets(sm):
    """Cleans up the sockets the FBX importer just made from SOCKET_<name> empties. Returns report strings.
    1. Blender makes object names unique, so a second SOCKET_Tag arrives as 'Tag.001': drop the suffix (replacing any
       older socket of that name, which a re-import leaves behind as a stale copy).
    2. Every empty arrives with an extra local roll of -90 (SitPoint, identity in Blender, came in as roll -90), so
       undo it: true = (roll +90 first, then the imported rotation). Runs after every import, which rewrites the
       socket transforms from the FBX, so it never applies twice. Socket +X out of the face, +Z up (README).
    3. Every empty arrives with relative scale 100: the FBX is in metres (UnitScaleFactor 100, every node scale 1),
       convert_scene_unit scales the mesh root x100 to reach cm and the socket keeps that inherited 100. Anything
       attached with KeepRelativeTransform would come out 100x too big (Gotchas), so reset it to 1."""
    import re
    res = []
    for sk in list(sm.get_sockets_by_tag('')):
        sname = str(sk.get_editor_property('socket_name'))
        m = re.match(r'^(.*)\.\d{3}$', sname)
        if m:
            base = m.group(1)
            old = sm.find_socket(base)
            if old is not None and old != sk:
                sm.remove_socket(old)
            sk.set_editor_property('socket_name', base)
            sname = base
        rot = unreal.MathLibrary.compose_rotators(unreal.Rotator(roll=90.0, pitch=0.0, yaw=0.0),
                                                  sk.get_editor_property('relative_rotation'))
        sk.set_editor_property('relative_rotation', rot)
        s = sk.get_editor_property('relative_scale')
        sk.set_editor_property('relative_scale', unreal.Vector(1.0, 1.0, 1.0))
        l = sk.get_editor_property('relative_location')
        res.append(f'{sname} @({l.x:.1f}, {l.y:.1f}, {l.z:.1f}) rot(P {rot.pitch:.0f}, Y {rot.yaw:.0f}, R {rot.roll:.0f})'
                   f' scale {s.x:g}->1')
    if res:
        sm.modify()
    return res


for name in FBX_NAMES:
    sm = unreal.load_asset(f'{MESH_DIR}/{name}')
    if not isinstance(sm, unreal.StaticMesh):
        log.append(f'MISSING {name}')
        continue
    n_slots = len(sm.static_materials)
    for i in range(max(1, n_slots)):
        if name in GLASS:
            m_ = m_glass
        elif name in GLASS_SLOTS and 'glass' in str(sm.static_materials[i].material_slot_name).lower():
            m_ = m_glass
        elif name == 'SM_Ctrl_CRT' and i == 1:
            m_ = mi_scr
        elif name == 'SM_FlightDeck_RadarScope' and i == 1:
            m_ = m_scope if m_scope is not None else mi_pal      # the screen: M_RadarScope once it exists
        elif name in ROCKS_:
            m_ = mi_rock
        elif name in SIGN_FACES:
            m_ = mi_sign
        elif name in LAMPS:
            m_ = mi_lamp
        else:
            m_ = mi_pal
        sm.set_material(i, m_)
    ext = sm.get_bounds().box_extent
    body = sm.get_editor_property('body_setup')
    n_col = 0
    if body:
        agg = body.get_editor_property('agg_geom')
        n_col = len(agg.get_editor_property('box_elems')) + len(agg.get_editor_property('convex_elems'))
    if body and name in UCX_SHELL:     # its UCX slab shell is the collision: undo a Complex-as-Simple stopgap
        try:                           # (set again in case the import changed it, then always recook the hulls)
            ucx_default_flag(sm)
            recook_collision(sm)
            body = sm.get_editor_property('body_setup')
            log.append(f'{name}: collision complexity {body.get_editor_property("collision_trace_flag")}, '
                       f'recooked ({n_col} UCX pieces)')
        except Exception as e_:
            log.append(f'{name}: could not set Default + recook the collision ({e_}); set Project Default by hand, '
                       f'then save, close and reopen the mesh')
    sockets = fix_sockets(sm)
    if name in RAIL_LOD1:              # EVA Review 1: auto LOD1 at 50 % on the rail tube, switching at screen size 0.03
        try:
            opts = unreal.EditorScriptingMeshReductionOptions()
            opts.set_editor_property('auto_compute_lod_screen_size', False)
            r0, r1 = unreal.EditorScriptingMeshReductionSettings(), unreal.EditorScriptingMeshReductionSettings()
            r0.set_editor_property('percent_triangles', 1.0); r0.set_editor_property('screen_size', 1.0)
            r1.set_editor_property('percent_triangles', 0.5); r1.set_editor_property('screen_size', 0.03)
            opts.set_editor_property('reduction_settings', [r0, r1])
            n_lods = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).set_lods(sm, opts)
            log.append(f'{name}: LODs {n_lods} (LOD1 50 % at screen size 0.03)')
        except Exception as e_:
            log.append(f'{name}: LOD1 NOT SET ({e_}): set it by hand (LOD1 50 %, screen size 0.03)')
    log.append(f'{name}: size {2*ext.x:.0f} x {2*ext.y:.0f} x {2*ext.z:.0f} cm, slots {n_slots} ({sm.get_material(0).get_name()}), collision prims {n_col}'
               + (f', sockets {sockets}' if sockets else ''))

# stray materials an importer may have created next to the meshes
for p in eal.list_assets(MESH_DIR, recursive=False):
    a = unreal.load_asset(p)
    if isinstance(a, (unreal.Material, unreal.MaterialInstance)):
        eal.delete_asset(p)
        log.append(f'deleted stray {p}')

eal.save_directory(ROOT, only_if_is_dirty=ONLY is not None, recursive=True)   # a set run saves only what it touched
out = '\n'.join(log)
unreal.log('FirstPlayable import:\n' + out)
with open(f'{SRC}/import_report{"_" + ONLY_SET if ONLY_SET else ""}.txt', 'w') as f:
    f.write(out + '\n')
