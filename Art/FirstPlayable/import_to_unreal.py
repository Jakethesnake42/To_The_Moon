"""Imports the first-playable kit (Art/FirstPlayable) into the open Unreal editor.

Run inside the editor (Python), e.g. console:  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py"
Creates only new assets under /Game/Art/FirstPlayable/ (Textures, Materials, Meshes). Touches nothing else.
Safe to re-run: assets are replaced in place.

Import one set only (leaves every other mesh, the palette textures and M_Toon_Master as they are):
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set PassengerBoarding
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set GateSign   (Review 8: SM_Gate_Sign GATE 3 + starburst on MI_Palette_Sign, SM_Field_CanopyCan)
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set PassengerMoods
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set FlightDeck
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set DamageZones
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set AsteroidField
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set InsideRepairs
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set EVA
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set EVAJobs
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set HullExterior   (also HazardsEVA)
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set ShipLayout
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set F6d
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set Pillbox
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set Docking
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set F7a
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set F7aFix   (in the editor: loaded assets)
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set Lounge   (stage 13 shore leave, + T_Pax_Asleep_Zzz)
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set LoungeFix1   (review 1: board, window card, post)
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set Blowout   (passenger stage 11 and the Recovery Tug)
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set BlowoutFix1   (stage 11 review 1 fixes)
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set CabinRefitNew   (cabin refit C1: new meshes; headless is fine)
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set CabinRefit   (cabin refit C1: the hull and the repair board; in the editor: loaded assets)
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set CabinRefitFix   (cabin refit Review 1 fixes; in the editor: loaded assets)
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set ReelDial   (cabin refit Review 2: the reel dials; in the editor: loaded assets)
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set HelmetView   (helmet view v3: T_UI_HelmetFrame only; in the editor)
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set Stage8   (passenger stage 8: all new assets, MI_Pax_RockDust; headless is fine)
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set Stage8Coat   (stage 8 Review 1: the coat top, skirt, collar, snap-brim)
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set Stage8Board   (stage 8: the hook board's short bracket tabs; in the editor)
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set Stage9   (passenger stage 9: all new assets + T_Pax_Thinking_1..3; headless is fine)
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set Stage14d   (mixed runs 14d: the oversize items + tag + 3 dent sounds; all new)
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set Stage14c   (mixed runs 14c: the freight label + T_Want_CheckCrate; both new)
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set Stage9Board   (stage 9: Home_TicketBook = the book's pivot pose, + the stage 8 bracket tabs; in the editor)
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set DomeTerminal   (dome terminal T2: all new meshes; headless is fine)
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set F6e   (F6e-3 Gibby Jets: backpack + locker re-import, the valve new, 12 sounds; headless with the editor CLOSED)
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set Dispatch   (S3 Dispatch Console: all new; run it through Art/UI/Dispatch/import_dispatch.py)
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set Vitals   (stage 17 V5: 6 new meshes, 11 sounds, ATT_SFX_Heartbeat, SMX_Blackout; headless is fine)
  py "C:/Users/Mulli/Projects/To_the_Moon/Art/FirstPlayable/import_to_unreal.py" --set RewardR2   (reward loop R2: 16 new meshes, 8 sounds; headless is fine)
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
F6d (build_f6d.py, Docs/Art/EVA_Brief.md sections 22-23) imports the suit trim (gloves, boots, knee pad), the uniform
collar and cuff, the Hull-O-Vision monitor, its selector plate, the hull camera and its boom, and re-imports the meshes
it rebuilt in place (helmet, backpack, chest box, tether segment, console, fin, wing, and the 104 cm tool board). It imports T_Palette_Player /
_RMA (Textures, from build_first_playable.py) and T_UI_HullCamLabels (Textures/Icons, from build_f6d_textures.py:
nearest, no mips), (re)builds MI_Suit_<colour> x 8 (children of M_Pax_Placeholder on the player palette, SwatchUV from
Palette_Player.csv), MI_SuitTrim_Starlight / _Ink / _CabinTeal / _HullCream (the main palette), RT_HullCam (512 x 384)
and M_HullCamScreen. Slots are matched by name: PlayerColour gets MI_Suit_ShuttleOrange, PlayerTrim
MI_SuitTrim_CabinTeal, TetherPair MI_SuitTrim_HullCream, the uniform's UniformBand / UniformPiping
MI_SuitTrim_CabinTeal / MI_SuitTrim_Ink (the code swaps in each player's MIs from Palette_Player.csv),
M_HullCamScreen the screen material. Any later run loads them if they exist (else MI_Palette and a NOTE). Run
PassengerBoarding before it once (M_Pax_Placeholder). README "F6d".
Docking (build_docking.py, Docs/Art/Docking_Brief.md) imports the F7 docking station (panel, needle, stick, lever,
annunciator tiles, strike lamps), the cockpit DOCKING STN lamp, the DOCK camera pod, the depot's berth 3 (berth, lights,
latch, wave-off beacons), the station and the approach gate. Lit lamps get MI_Palette_Lamp; the panel's screen slot
(named M_HullCamScreen) gets the F6d screen material, so run F6d (and FlightDeck) before it once. README "Docking".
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
    # Docs/Art/EVA_Brief.md sections 22-23 (build_f6d.py): suit colours, the uniform trim, the hull camera
    'F6d': [
        'SM_Suit_Glove_L', 'SM_Suit_Glove_R', 'SM_Suit_Boot_L', 'SM_Suit_Boot_R', 'SM_Suit_KneePad',
        'SM_Uniform_Collar', 'SM_Uniform_Cuff', 'SM_FlightDeck_HullCamMonitor', 'SM_FlightDeck_HullCamPlate',
        'SM_ShipExt_HullCam', 'SM_ShipExt_HullCamBoom',
        # rebuilt in place (player-colour slots; the console's cheek block; the hull camera sockets)
        'SM_Suit_Helmet', 'SM_Suit_Backpack', 'SM_Suit_ChestBox', 'SM_Tether_Segment', 'SM_FlightDeck_Console',
        'SM_ShipExt_Fin', 'SM_ShipExt_Wing',
        # Review 1 (F6d): the tool board at 104 wide, its tools re-laid (same Home_* / LanyardPeg_* socket names)
        'SM_Airlock_ToolBoard',
    ],
    # Jake's dash gaps: the console's hood and glare shield (the exact boolean had dropped them), the shell's skin winding
    # under the windshield, its pane frame bands and floor cove. Same sockets and slots as before.
    'DashFix': ['SM_Ship_CockpitShell', 'SM_FlightDeck_Console'],
    # cockpit walls review 2: mirrored shell UCX within 2 cm of the walls; the selector pod on the cheek block; the
    # pointer knob redrawn (the radar RANGE knob and the HullCam selector share it)
    'WallsSel': ['SM_Ship_CockpitShell', 'SM_FlightDeck_Console', 'SM_FlightDeck_RadarKnob'],
    # Jake, 20 Dec 2026: the Hull-O-Vision set 1.25x on a lower, longer cheek block (the console's HullCamMonitor /
    # HullCamSelector sockets move) and the glare shield's ends trimmed flush with the dash. Same slots and socket names.
    'HullVision': ['SM_FlightDeck_Console', 'SM_FlightDeck_HullCamMonitor'],
    # the HullCam selector pod re-solved with the preflight controls' UseZones as blockers (the launch key's hid it)
    'SelectorAim': ['SM_FlightDeck_Console'],
    # Docs/Art/Pillbox_Brief.md (build_pillbox.py): the roof Rock-Buster turret (milestone 5, P1-P2)
    'Pillbox': [
        'SM_Pillbox_Collar', 'SM_Pillbox_Bubble', 'SM_Pillbox_Barrel', 'SM_Pillbox_HeatNeedle',
        'SM_Pillbox_Lamp_Safe_Off', 'SM_Pillbox_Lamp_Safe_On', 'SM_Pillbox_Lamp_Hot_Off', 'SM_Pillbox_Lamp_Hot_On',
        'SM_Pillbox_RopeLadder_Rolled', 'SM_Pillbox_RopeLadder_Down', 'SM_Pillbox_Bolt',
        'SM_Pillbox_BandRepeater', 'SM_Pillbox_RockLamp_Off', 'SM_Pillbox_RockLamp_On', 'SM_Pillbox_CollisionLamp_Off',
        'SM_Pillbox_CollisionLamp_On', 'SM_Pillbox_ThreatArrow_Off', 'SM_Pillbox_ThreatArrow_On',
        'SM_FX_Puff_Regolith', 'SM_FX_Shard_Chrome',
    ],
    # Pillbox Review 1 (in game): the thin gunsight with two struts (ThreatRepeater socket 4.7 cm to port) and the
    # hung placard beside the hatch. Same slots, sockets and hulls otherwise.
    'PillboxR1': ['SM_Pillbox_Bubble', 'SM_Pillbox_Collar'],
    # Pillbox Review 2: the band repeater (SM_Pillbox_BandRepeater on the Bubble's ThreatRepeater, which moved to its
    # face centre; the grip box lost the bar's bracket), its own lenses at cap 3.0 (Hazard Red lit), the third glint
    # strip on the dome, and the pillbox fit puff's particle meshes (Regolith dust, chrome chips)
    'PillboxR2': [
        'SM_Pillbox_Bubble', 'SM_Pillbox_BandRepeater', 'SM_Pillbox_RockLamp_Off', 'SM_Pillbox_RockLamp_On',
        'SM_Pillbox_CollisionLamp_Off', 'SM_Pillbox_CollisionLamp_On', 'SM_Pillbox_ThreatArrow_Off',
        'SM_Pillbox_ThreatArrow_On', 'SM_FX_Puff_Regolith', 'SM_FX_Shard_Chrome',
    ],
    # Docs/Art/Docking_Brief.md (build_docking.py): F7 docking station, DOCK camera, Gibby's Orbital Depot berth 3
    # and station, the approach gate. The panel's screen slot is named M_HullCamScreen (run F6d once before it).
    # F7 DOCK feed fix: the berth's lit target face (material slot 1 = MI_Palette_Lamp)
    'DockFeed': ['SM_Depot_Berth'],
    # F7a damage changes flying (build_f7a.py): the 5 NOSE camera pod, the throttle red line, the ENGINE LIMIT and
    # THRUSTER LEFT / RIGHT lamps, the soot puff for NS_EngineCough (all new assets: safe headless with the editor open)
    'F7a': [
        'SM_ShipExt_NoseCam', 'SM_FlightDeck_ThrottleRedLine', 'SM_FlightDeck_EngineLimitLamp_Off',
        'SM_FlightDeck_EngineLimitLamp_On', 'SM_FlightDeck_ThrusterLamp_L_Off', 'SM_FlightDeck_ThrusterLamp_L_Amber',
        'SM_FlightDeck_ThrusterLamp_L_Red', 'SM_FlightDeck_ThrusterLamp_R_Off', 'SM_FlightDeck_ThrusterLamp_R_Amber',
        'SM_FlightDeck_ThrusterLamp_R_Red', 'SM_FX_Puff_Ink', 'SM_FlightDeck_ThrottleRedLine_Off',
    ],
    # F7a: the nose cone with its new HullCam_Nose socket (geometry unchanged). In the editor only (it is loaded there);
    # Tools/Tests/eva/f7a_nose_socket.py adds just the socket in place instead.
    'F7aNose': ['SM_ShipExt_NoseCone'],
    # F7a art-director fixes: the lamps (1.5x, new legend colours), the red line bar and its _Off, the soot puff, the
    # NOSE pod (SMILE, no fin) and the selector plate's 5 NOSE legend; plus T_UI_HullCamLabels (8 rows) and
    # M_HullCamScreen rebuilt for it. These are loaded in the open editor: run this set IN the editor.
    'F7aFix': [
        'SM_ShipExt_NoseCam', 'SM_FlightDeck_ThrottleRedLine', 'SM_FlightDeck_ThrottleRedLine_Off',
        'SM_FlightDeck_EngineLimitLamp_Off', 'SM_FlightDeck_EngineLimitLamp_On', 'SM_FlightDeck_ThrusterLamp_L_Off',
        'SM_FlightDeck_ThrusterLamp_L_Amber', 'SM_FlightDeck_ThrusterLamp_L_Red', 'SM_FlightDeck_ThrusterLamp_R_Off',
        'SM_FlightDeck_ThrusterLamp_R_Amber', 'SM_FlightDeck_ThrusterLamp_R_Red', 'SM_FX_Puff_Ink',
        'SM_FlightDeck_HullCamPlate',
    ],
    'Docking': [
        'SM_DockStation_Panel', 'SM_DockStation_DialNeedle', 'SM_DockStation_Stick', 'SM_DockStation_Lever',
        'SM_DockStation_Tile_StandBy_Off', 'SM_DockStation_Tile_StandBy_On',
        'SM_DockStation_Tile_YouHaveControl_Off', 'SM_DockStation_Tile_YouHaveControl_On',
        'SM_DockStation_Tile_AutoHasControl_Off', 'SM_DockStation_Tile_AutoHasControl_On',
        'SM_DockStation_Tile_TugHasControl_Off', 'SM_DockStation_Tile_TugHasControl_On',
        'SM_DockStation_Tile_OnCentre_Off', 'SM_DockStation_Tile_OnCentre_On',
        'SM_DockStation_Tile_TooFast_Off', 'SM_DockStation_Tile_TooFast_On',
        'SM_DockStation_Tile_WaveOff_Off', 'SM_DockStation_Tile_WaveOff_On',
        'SM_DockStation_Tile_BerthClosed_Off', 'SM_DockStation_Tile_BerthClosed_On',
        'SM_DockStation_Strike_Off', 'SM_DockStation_Strike_On',
        'SM_FlightDeck_DockStnLamp_Off', 'SM_FlightDeck_DockStnLamp_On', 'SM_ShipExt_DockCam',
        'SM_Depot_Berth', 'SM_Depot_BerthLights_On', 'SM_Depot_BerthLights_Off', 'SM_Depot_Latch',
        'SM_Depot_WaveOffBeacon_On', 'SM_Depot_WaveOffBeacon_Off', 'SM_Depot_Station', 'SM_Depot_ApproachGate',
    ],
    # Stage 13 shore leave (Docs/Art/Brief_Stage13_Lounge.md, build_lounge.py): the lounge set, the STAFF ONLY corridor,
    # the shore leave post with its flip cards, the cabin's ABOARD repeater; plus the asleep sticker (SET_ICONS)
    'Lounge': [
        'SM_Lounge_Shell_Interior', 'SM_Lounge_Shell_Exterior', 'SM_Lounge_Archway', 'SM_Lounge_ArchShutter',
        'SM_Lounge_WindowCard', 'SM_Lounge_WindowGlass', 'SM_Lounge_Telescope',
        'SM_Lounge_Vending_Fizz', 'SM_Lounge_Vending_Snax', 'SM_Lounge_Vending_Sundae',
        'SM_Lounge_PhotoBooth', 'SM_Lounge_PhotoBooth_Flash_Off', 'SM_Lounge_PhotoBooth_Flash_On',
        'SM_Lounge_GibbyBoard', 'SM_Lounge_Bench', 'SM_Lounge_SputnikLamp', 'SM_Lounge_MoonRock',
        'SM_Lounge_Poster_ShoreLeave', 'SM_Lounge_HornSpeaker', 'SM_Lounge_StaffDoor', 'SM_Lounge_Corridor',
        'SM_Lounge_CorridorLamp_On', 'SM_Lounge_CorridorLamp_Off', 'SM_Lounge_SupplyCrate',
        'SM_Lounge_SupplyCrate_MoreNapkins', 'SM_Lounge_SupplyCrate_Spoons', 'SM_Lounge_MopBucket',
        'SM_ShoreLeavePost', 'SM_ShoreLeavePost_HornCap', 'SM_ShoreLeavePost_Lamp_Off', 'SM_ShoreLeavePost_Lamp_On',
        'SM_Flip_Card_0', 'SM_Flip_Card_1', 'SM_Flip_Card_2', 'SM_Flip_Card_3', 'SM_Flip_Card_4', 'SM_Flip_Card_5',
        'SM_Flip_Card_6', 'SM_Flip_Card_7', 'SM_Flip_Card_8', 'SM_Flip_Card_9', 'SM_Flip_Card_Blank',
        'SM_Flip_Card_Slash', 'SM_Flip_Word_Aboard', 'SM_Flip_Word_SoulsAboard', 'SM_Flip_Word_Recall',
        'SM_Flip_Word_Blank', 'SM_Flip_FlapTop', 'SM_Cabin_AboardRepeater',
    ],
    # Stage 13 art-director review 1: the BE GIBBY head (cap on top, small low ears), the window's tape seam, the post's
    # bigger bold labels (and its lamp moved to the clock row)
    'LoungeFix1': ['SM_Lounge_GibbyBoard', 'SM_Lounge_WindowCard', 'SM_ShoreLeavePost'],
    # Passenger stage 11 (Brief_Stage11_Blowout.md): SEAL WARNING lamps, grab handle, LIFE RING station, the bubble and
    # float ring stages; the Recovery Tug (EVA_Brief section 21)
    'Blowout': [
        'SM_SealWarn_DoorHousing', 'SM_SealWarn_DoorFace_Off', 'SM_SealWarn_DoorFace_On', 'SM_SealWarn_Tile_Off',
        'SM_SealWarn_Tile_On', 'SM_SealWarn_TileBracket', 'SM_Airlock_Lens_Red_OffInk', 'SM_GrabHandle',
        'SM_LifeRing_Board', 'SM_LifeRing', 'SM_LifeRing_RopeDrum', 'SM_LifeRing_ReelPlate', 'SM_LifeRing_RopeSegment',
        'SM_Float_Bubble', 'SM_FloatRing_Full', 'SM_FloatRing_Half', 'SM_FloatRing_Low', 'SM_FloatRing_Flat',
        'SM_FloatRing_Whip', 'SM_RecoveryTug',
    ],
    # Stage 11 art-director review 1: the Low and Flat float stages, the RING plate pictogram, the tile bracket's tabs,
    # the door card 48 x 14, the tug's net bag tapered
    'BlowoutFix1': ['SM_FloatRing_Low', 'SM_FloatRing_Flat', 'SM_LifeRing_ReelPlate', 'SM_SealWarn_TileBracket',
                    'SM_SealWarn_DoorHousing', 'SM_RecoveryTug'],
    # Cabin refit C1 (ShipLayout_Plan section 19, Brief_CabinRefit.md): the new meshes (nothing loads them yet: headless)
    'CabinRefitNew': [
        'SM_Ship_CabinSegment_Solid', 'SM_ShipExt_Roundel', 'SM_Cockpit_JumpSeat', 'SM_Cockpit_JumpSeat_Pan',
        'SM_Cockpit_JumpSeat_Lamp_Off', 'SM_Cockpit_JumpSeat_Lamp_On', 'SM_Cockpit_JumpSeat_Fasten_Off',
        'SM_Cockpit_JumpSeat_Fasten_On', 'SM_Cabin_GalleyFascia', 'SM_Cabin_WC_Shell', 'SM_Cabin_WC_DoorLeaf',
        'SM_Cabin_WC_DoorLeaf_Fore', 'SM_Cabin_WC_Slider_Vacant', 'SM_Cabin_WC_Slider_Occupied', 'SM_Cabin_WC_Loo',
    ],
    # Cabin refit C1, re-exports of assets the open editor has loaded (run in the editor, then save there): the hull to
    # X 2050 with the Roundel_Port / _Stbd sockets; the repair board with the cut-out filled and the SHIP MAP plate
    'CabinRefit': ['SM_ShipExt_Hull', 'SM_RepairLocker'],
    # Cabin refit Review 1 (art-director): the lit belt lamp on GoGreen_Lamp, the FASTEN legend at cap 2.0, the sliders'
    # slate bezels, the map plate's screws off the plate face. Loaded in the editor: run there, then save there
    'CabinRefitFix': ['SM_Cockpit_JumpSeat_Lamp_On', 'SM_Cockpit_JumpSeat_Fasten_On', 'SM_Cockpit_JumpSeat_Fasten_Off',
                      'SM_Cabin_WC_Slider_Vacant',
                      'SM_Cabin_WC_Slider_Occupied', 'SM_RepairLocker'],
    # Cabin refit Review 2: the reel dial plate turned toward the operator (+X, face 40 deg up), a bigger face (r 9) and
    # needle (7), the fairlead out past the plate. Both bodies (reel 1 = _Aft, reel 2 and the LIFE RING reel = Body)
    'ReelDial': ['SM_TetherReel_Body', 'SM_TetherReel_Body_Aft', 'SM_TetherReel_Needle'],
    # Helmet view v3 (EVA_Brief.md, last section): the helmet frame texture only, no meshes (see SET_ICONS)
    'HelmetView': [],
    # Passenger stage 8 (Brief_Stage8_Stowaway.md, build_stage8.py): the purser's hook board, the ticket punch (complete,
    # and body + lever), the pass prop, the stowaway's props, the suitcase with legs and the open case. All new assets
    'Stage8': ['SM_Cabin_PurserHooks', 'SM_Cabin_PurserHooks_OnOrder', 'SM_Tool_TicketPunch', 'SM_Tool_TicketPunch_Body',
               'SM_Tool_TicketPunch_Lever', 'SM_Pax_BoardingPass', 'SM_Pax_BoardingPass_Punched',
               'SM_Stowaway_CoatSkirt', 'SM_Stowaway_CoatTop', 'SM_Stowaway_Collar', 'SM_Pax_Hat_SnapBrim',
               'SM_Stowaway_Shades', 'SM_Stowaway_Newspaper', 'SM_Stowaway_Case', 'SM_Stowaway_Case_Open'],
    # Stage 8 Review 1 (art-director): the new coat top, the skirt 60 long with short vents, the flared 11 cm collar with
    # rounded edges; Review 2: the snap-brim's fedora crown (crease, pinch, 11.8 above the brim), the lapels' round points
    'Stage8Coat': ['SM_Stowaway_CoatSkirt', 'SM_Stowaway_CoatTop', 'SM_Stowaway_Collar', 'SM_Pax_Hat_SnapBrim'],
    # Stage 8: the hook board's L-bracket tabs stop 6.5 short of bulkhead B (the open door leaf parks there). Loaded in
    # the editor: run there, then save there
    'Stage8Board': ['SM_Cabin_PurserHooks'],
    # Passenger stage 9 (Brief_Stage9_Lever.md, build_stage9.py): the Express Disembarkation lever panel, guard, lever and
    # INTERLOCK tiles, the ticket book and its halo, the cash wad, T_Pax_Thinking_1..3 (SET_ICONS). All new assets
    'Stage9': ['SM_Cabin_ExpressPanel', 'SM_Cabin_ExpressGuard', 'SM_Cabin_ExpressLever', 'SM_Express_Interlock_Sealed',
               'SM_Express_Interlock_Open', 'SM_Express_Interlock_Off', 'SM_Tool_TicketBook', 'SM_Cabin_PurserHooks_BookHalo',
               'SM_Stowaway_CashWad'],
    # Stage 9: the hook board's Home_TicketBook = the book's pivot pose (4a); also carries Stage8Board's short bracket tabs.
    # Loaded in the editor: run there, then save there (supersedes Stage8Board)
    'Stage9Board': ['SM_Cabin_PurserHooks'],
    # Mixed runs 14c (Brief_Stage14c_Freight.md, build_stage14c.py): Mr. Vandersnoot's freight label for C-03, plus the
    # CheckCrate want bubble (SET_ICONS). Both new packages: safe headless or in the editor
    'Stage14c': ['SM_Decal_FreightLabel'],
    # Mixed runs 14d (Brief_Stage14d_Oversize.md, build_stage14d.py): the oversize items (+ _Damaged), the OVERSIZE tag,
    # and the three dent sounds (SET_SOUNDS, through Tools/Audio/import_sfx.py). All new packages
    'Stage14d': ['SM_Oversize_Tuba', 'SM_Oversize_Tuba_Damaged', 'SM_Oversize_Clock', 'SM_Oversize_Clock_Damaged',
                 'SM_Oversize_Canoe', 'SM_Oversize_Canoe_Damaged', 'SM_Decal_OversizeTag'],
    # Earth launch E2 (EarthLaunch_DomeTerminal_Brief Part A, build_earthfield.py): Gibby Field. New palette cells 27-30
    # (Tarmac, Fir, Canopy, 31 Grass), so this set re-imports the palette textures (PALETTE below). All new packages
    # Review 8 (EarthLaunch_DomeTerminal_Brief): the deck sign now reads GATE 3 and its starburst is slot 1 (M_SignFace ->
    # MI_Palette_Sign); the new canopy downlight can (slot 1 = its lens, MI_Palette_Sign). build: --only GateSign
    'GateSign': ['SM_Gate_Sign', 'SM_Field_CanopyCan'],
    'EarthField': ['SM_Field_GateDeck', 'SM_Field_Terminal', 'SM_Field_Pylon', 'SM_Field_Tower', 'SM_Field_FuelTruck',
                   'SM_Tree_Fir', 'SM_Tree_Lollipop', 'SM_Field_Hill_01', 'SM_Field_Hill_02', 'SM_Field_Hill_03',
                   'SM_Field_Hill_04', 'SM_Field_Runway', 'SM_Field_Taxiway', 'SM_Field_Taxiway_Corner', 'SM_Field_Apron',
                   'SM_Field_TaxiLine', 'SM_Field_StopBar', 'SM_Field_StopBar_Clear', 'SM_Field_StopBar_SignLamps',
                   'SM_Field_EdgePost', 'SM_Field_EdgePost_Down', 'SM_Field_CanopyCan',
                   # Review 1 M3: the landing gear (no collision; physics-netcode owns the wheels)
                   'SM_ShipExt_GearNose', 'SM_ShipExt_GearMain', 'SM_ShipExt_GearWheel', 'SM_ShipExt_GearWheel_Whitewall'],
    # Earth launch E5 (EarthLaunch_DomeTerminal_Brief, build_earthsky.py): the cloud puffs, the punch shell, the Origin
    # Earth and its cloud sea (M_Planet_Unlit MIs, below). Existing palette cells only. All new packages, no collision
    # Art Review 4 (20 Dec 2026): every mesh with an M_Windshield_Glass slot, re-imported with vertex colours (Replace)
    # and the glint mask in UV0 (build_first_playable.py glass_uv_mask). In the editor: fix_glass_glints.py
    'GlassVC': ['SM_FlightDeck_WindshieldGlass', 'SM_Airlock_InnerDoor_Leaf', 'SM_Suit_Helmet', 'SM_SuitLocker_Suit',
                'SM_Ship_HoldSegment', 'SM_Ship_BulkheadA', 'SM_Ship_CabinSegment', 'SM_Ship_CabinSegment_Twin',
                'SM_CockpitDoor_Leaf', 'SM_Pillbox_Bubble', 'SM_Lounge_WindowGlass', 'SM_Lounge_Vending_Fizz',
                'SM_Lounge_Vending_Snax', 'SM_Lounge_Vending_Sundae', 'SM_Lounge_MoonRock', 'SM_Float_Bubble',
                'SM_RecoveryTug'],
    'EarthSky': ['SM_CloudPuff_01', 'SM_CloudPuff_02', 'SM_CloudPuff_03', 'SM_CloudPuff_04', 'SM_Cloud_PunchShell',
                 'SM_Origin_Earth', 'SM_Origin_CloudSea'],
    # Dome terminal T2 (build_dome.py): the dome, its furniture and arch kit, the gangway, GATE 1, the DOCK camera's
    # backboard and the depot's new far model. All new meshes.
    'DomeTerminal': ['SM_Dome_Glass', 'SM_Dome_Ribs', 'SM_Dome_Cupola', 'SM_Dome_Floor', 'SM_Dome_Pane14',
                     'SM_Dome_InfoPylon', 'SM_Dome_EggChair_Orange', 'SM_Dome_EggChair_Teal', 'SM_Dome_SputnikLamp',
                     'SM_Dome_Arch', 'SM_Dome_ArchSign_Gate', 'SM_Dome_ArchSign_Lounge', 'SM_Dome_ArchSign_Concourse',
                     'SM_Dome_ArchSign_Cargo', 'SM_Dome_Shutter_OpeningSoon', 'SM_Dome_Shutter_Customs',
                     'SM_Dome_ArchBack_Lounge', 'SM_Gangway_Vault', 'SM_Gangway_Tube', 'SM_Gangway_Gate1',
                     'SM_Dock_Backboard', 'SM_Depot_FarModel'],
    # F6e-3 the Gibby Jets (build_eva.py build_backpack, build_f6e.py): the backpack re-made (same name, pivot and five
    # sockets, + 8 Jet_* nozzle sockets), the locker suit and locker (their pack and halos follow it; same sockets),
    # the JET TOP-UP valve base (socket Knob) and its knob. Re-import over the old three; the valve is new.
    'F6e': ['SM_Suit_Backpack', 'SM_SuitLocker_Suit', 'SM_SuitLocker', 'SM_JetValve_Base', 'SM_JetValve_Knob'],
    # F6e-3 art Review 1 (J4 Fwd nozzles re-aimed, J5 stencil and valve plaque): only the meshes that changed
    'F6eR1': ['SM_Suit_Backpack', 'SM_SuitLocker_Suit', 'SM_JetValve_Base'],
    # Stage 17 V5 vitals and death (build_vitals.py): the halo (MI_Palette_Sign), the dizzy star, the crew economy hood
    # (glass slot), the spare air canister and its EMPTY tag, the SPARE AIR rack. All new. Plus the 11 V5 sounds,
    # ATT_SFX_Heartbeat and SMX_Blackout (made by import_sfx.py). The HUD textures: Art/UI/HUD/import_vitals_hud.py.
    'Vitals': ['SM_Body_Halo', 'SM_FX_DizzyStar', 'SM_Float_Hood_Crew', 'SM_AirCanister', 'SM_AirCanister_EmptyTag',
               'SM_SpareAirRack'],
    # Reward loop R2, the Hangar and Wish Book (build_reward_r2.py): the lectern, book, tube (glass slot) and capsule; the
    # OPEN THE GATE post, handle and lit lamp (MI_Palette_Lamp); the GATE CLOSED shutter frame, slat, slate patch slat and
    # sign; the lava lamp and its blob (MI_Palette_Sign); the bobblehead body and head; the Fit-Out clipboard. All new.
    # Plus the 8 R2 sounds. The panel textures: Art/UI/WishBook/import_wishbook_ui.py; DT_Catalogue: Tools/Data.
    'RewardR2': ['SM_WishBook_Lectern', 'SM_WishBook_Book', 'SM_WishBook_Tube', 'SM_WishBook_Capsule',
                 'SM_GateLever_Post', 'SM_GateLever_Handle', 'SM_GateLever_Lamp_On', 'SM_GateShutter',
                 'SM_GateShutter_Slat', 'SM_GateShutter_SlatPatch', 'SM_GateShutter_Sign', 'SM_Decor_LavaLamp',
                 'SM_Decor_LavaBlob', 'SM_Decor_Bobblehead_Body', 'SM_Decor_Bobblehead_Head', 'SM_FitOut_Sign'],
    # Reward loop R3, the ship upgrades (build_reward_r3.py): the Quick-Ratchet head, the Long-Reach collar, the padded
    # and tufted seat overlays, the port's split-out ring lamp (MI_Palette_Lamp) and SM_Fuel_ShipPort re-imported with its
    # dark lens (replaces the existing asset: editor closed, then BP_FuelPort's RingLamp change, see the R3 report).
    # No collision. Plus the 4 R3 sounds. The ad textures: Art/UI/WishBook/import_wishbook_r3.py. The red surge
    # material: Art/FirstPlayable/make_refuel_lamp_red.py.
    'RewardR3': ['SM_TieDown_QuickRatchet', 'SM_Fuel_LongReachCollar', 'SM_Cabin_Seat_Padded', 'SM_Cabin_Seat_Tufted',
                 'SM_Fuel_ShipPort_RingLamp', 'SM_Fuel_ShipPort'],
    # Switch-on S3, the Gibby Dispatch Console (build_dispatch.py; Docs/Art/Brief_DispatchConsole.md): the cabinet (UCX),
    # the three keys and their labels, the card face (slot M_DispatchCard: Art/UI/Dispatch/make_dispatch_card_material.py)
    # and back, the diamond lamp off / on (MI_Palette_Lamp), the NOT YET! tape, the bell and its plunger. All new. Plus the
    # 3 sounds. Run the whole lot with Art/UI/Dispatch/import_dispatch.py (texture, material, then this set).
    'Dispatch': ['SM_Dispatch_Console', 'SM_Dispatch_Key_Freight', 'SM_Dispatch_Key_Passengers', 'SM_Dispatch_Key_Combo',
                 'SM_Dispatch_KeyLabel_Freight', 'SM_Dispatch_KeyLabel_Passengers', 'SM_Dispatch_KeyLabel_Combo',
                 'SM_Dispatch_CardFace', 'SM_Dispatch_CardBack', 'SM_Dispatch_Lamp_Off', 'SM_Dispatch_Lamp_On',
                 'SM_Dispatch_LockTape', 'SM_Dispatch_Bell', 'SM_Dispatch_BellPlunger'],
}
# Sound waves per set: Art/Audio/SFX/SFX_<name>.wav into /Game/Audio/SFX with the settings in Tools/Audio/import_sfx.py
SET_SOUNDS = {
    'Dispatch': ['DispatchKeyClunk', 'DispatchBell', 'DispatchBuzz'],
    'RewardR3': ['QuickRatchetStrap', 'QuickRatchetRelease', 'ClampHeld', 'CushionSit'],
    'RewardR2': ['TubeThunk', 'TillKaChing', 'RejectedHonk', 'FitOutClatter', 'GateLeverClunk', 'GateLeverRatchet',
                 'ShutterRattle', 'BookPageFlip'],
    'Vitals': ['BreathLoop', 'ColdChatter', 'HeartbeatLubDub', 'BlackoutDown', 'WakeUp', 'CanisterHissLoop', 'CanisterPop',
               'DeathSting', 'HaloChime', 'HeckleBoop', 'CrewLostSting'],
    'F6e': ['JetFwipLoop', 'JetFwipStart_01', 'JetFwipStart_02', 'JetFwipStart_03', 'JetSputter', 'JetCutOut',
            'JetEmptyClick', 'JetHoldOn', 'JetHoldOff', 'JetLowBeep', 'ValveHissLoop', 'ValveDialTick'],
    'Stage14d': ['OversizeTubaParp', 'OversizeClockBong', 'OversizeCanoeThunk'],
}
# UI icon textures per set (PNG in Textures/Icons, from build_mood_icons.py). A full run imports every icon there.
SET_ICONS = {
    'PassengerMoods': ['T_Mood_Happy', 'T_Mood_Fine', 'T_Mood_Uneasy', 'T_Mood_Upset', 'T_Mood_Furious',
                       'T_Want_Drink', 'T_Want_Calm', 'T_Want_Stretch', 'T_Want_CheckCrate'],
    'InsideRepairs': ['T_UI_FoamSplat'],      # from build_repair_textures.py
    'EVA': ['T_UI_HelmetFrame'],              # from build_eva_textures.py
    'F6d': ['T_UI_HullCamLabels'],            # from build_f6d_textures.py (pixel font: nearest, no mips, below)
    'F7aFix': ['T_UI_HullCamLabels'],         # F7a: 8 rows (5 NOSE, DOCK)
    'Lounge': ['T_Pax_Asleep_Zzz'],           # stage 13: the asleep sticker, from build_zzz_icon.py
    'HelmetView': ['T_UI_HelmetFrame'],       # helmet view v3, from build_eva_textures.py
    'Stage8': ['T_UI_BoardingPass', 'T_UI_BoardingPass_Punched', 'T_UI_PassChad', 'T_Pass_Doodle_Pillbox',
               'T_Pass_Doodle_Fedora', 'T_Pass_Doodle_SunHat', 'T_Pass_Doodle_Bowler',
               'T_Pax_Verified'],             # stage 8, from build_stage8_textures.py
    'Stage9': ['T_Pax_Thinking_1', 'T_Pax_Thinking_2', 'T_Pax_Thinking_3'],   # stage 9, from build_thinking_icons.py
    'Stage14c': ['T_Want_CheckCrate'],        # mixed runs 14c, from build_mood_icons.py
}
PIXEL_ICONS = {'T_UI_HullCamLabels'}          # sampled texel-exact by M_HullCamScreen: nearest filter, no mips
NOMIP_ICONS = {'T_UI_HelmetFrame',            # stage 8: the pass card, its chad and doodles are HUD art drawn at 1:1 (or 0.5x)
               'T_UI_BoardingPass', 'T_UI_BoardingPass_Punched', 'T_UI_PassChad', 'T_Pass_Doodle_Pillbox',
               'T_Pass_Doodle_Fedora', 'T_Pass_Doodle_SunHat', 'T_Pass_Doodle_Bowler'}            # drawn full screen at 1:1: no mips (EVA_Brief "Helmet view v3"), default filter
ONLY_SET = sys.argv[sys.argv.index('--set') + 1] if '--set' in sys.argv else None
ONLY = set(SETS[ONLY_SET]) if ONLY_SET else None
PAX_MATS = ONLY_SET in (None, 'PassengerBoarding')     # only these runs rebuild the stage 7 materials
# Meshes whose slot 0 gets MI_Palette_Sign (1.5x glow) instead of MI_Palette (6x): lit sign faces (6x washes thin Ink
# text out).
SIGN_FACES = {'SM_Cabin_SeatBeltSign_FaceOn', 'SM_Cockpit_JumpSeat_Fasten_On'}   # stage 11 SEAL WARNING door face moved to LAMPS (Review 3)
# Lamps whose hue carries meaning: slot 0 gets MI_Palette_Lamp (exposure-compensated emissive, ArtStyle "Emissive lamps
# keep their hue"). The lit call lens moved here from SIGN_FACES (its Signal Blue must stay blue, not clip to cyan).
# A --set PassengerMoods run only loads MI_Palette_Lamp (falls back to MI_Palette if a FlightDeck run never built it).
# Follow-up: add SM_Cabin_Seat_BeltBuckled, SM_Ctrl_IndicatorLens_On.
LAMPS = {'SM_FlightDeck_AutoCap_On', 'SM_FlightDeck_OffCourseLamp_On', 'SM_Cabin_Seat_CallLampOn',
         'SM_Fuel_ShipPort_RingLamp',                            # R3: the port's ring (code swaps in MI_RefuelLamp_*)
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
         'SM_SealWarn_Tile_On',                                  # stage 11: the lit SEAL WARNING tile
         'SM_SealWarn_DoorFace_On',                              # stage 11 Review 3: a reserved-colour lit face is a lamp
         'SM_Express_Interlock_Sealed', 'SM_Express_Interlock_Open',   # stage 9: the lit INTERLOCK tile (_Off stays MI_Palette)
         'SM_Suit_ChestLamp_On', 'SM_Suit_Beacon_On', 'SM_FlightDeck_CrewLamp_On', 'SM_FlightDeck_AdriftLamp_On',
         # Pillbox: the lit lamps and the zap-ring bolt
         'SM_Pillbox_Lamp_Safe_On', 'SM_Pillbox_Lamp_Hot_On', 'SM_Pillbox_Bolt',
         # Review 2: the band repeater's lit lenses (Hazard Red; their Ink legends sit on non-glow cells)
         'SM_Pillbox_RockLamp_On', 'SM_Pillbox_CollisionLamp_On', 'SM_Pillbox_ThreatArrow_On',
         # Docking (F7): the lit annunciator tiles, strike lamps, the cockpit repeater, the berth lights and beacons
         'SM_DockStation_Tile_StandBy_On', 'SM_DockStation_Tile_YouHaveControl_On', 'SM_DockStation_Tile_AutoHasControl_On',
         'SM_DockStation_Tile_TugHasControl_On', 'SM_DockStation_Tile_OnCentre_On', 'SM_DockStation_Tile_TooFast_On',
         'SM_DockStation_Tile_WaveOff_On', 'SM_DockStation_Tile_BerthClosed_On', 'SM_DockStation_Strike_On',
         'SM_FlightDeck_DockStnLamp_On', 'SM_Depot_BerthLights_On', 'SM_Depot_WaveOffBeacon_On',
         # F7a: the throttle red line and the lit cockpit lamps (their legends sit on non-glow cells, so they stay dark)
         'SM_FlightDeck_ThrottleRedLine', 'SM_FlightDeck_EngineLimitLamp_On', 'SM_FlightDeck_ThrusterLamp_L_Amber',
         'SM_FlightDeck_ThrusterLamp_L_Red', 'SM_FlightDeck_ThrusterLamp_R_Amber', 'SM_FlightDeck_ThrusterLamp_R_Red',
         # Stage 13 lounge: the lit archway rim and starburst, the sputnik bulbs, the corridor tube, the booth flash, the
         # post's ALL ABOARD lamp (their non-glow cells look as on MI_Palette)
         'SM_Lounge_Archway', 'SM_Lounge_SputnikLamp', 'SM_Lounge_CorridorLamp_On', 'SM_Lounge_PhotoBooth_Flash_On',
         'SM_ShoreLeavePost_Lamp_On',
         # cabin refit: the jump seat's lit belt lamp (belted = Go Green)
         'SM_Cockpit_JumpSeat_Lamp_On',
         # (the PR 25 CREW OUTSIDE lens, airlock lamps and chest box were cut in the ship layout cleanup; the DOORS & AIR
         # panel uses the F6a airlock lenses above)
         }
# The one translucent mesh: slot 0 gets M_Windshield_Glass (unlit; build_glass_material.py: a faint body, glints by vertex alpha).
GLASS = {'SM_FlightDeck_WindshieldGlass'}
# F6a: two-slot meshes whose glass slot (the one imported from the Blender material M_Windshield_Glass) gets it; the
# other slot stays on MI_Palette. Matched by slot name, not index, so an importer's slot order can't swap them.
UCX_SHELL = {'SM_ShipExt_NoseCone'}   # in-level fix: a shell of skin slabs round the cockpit (not Complex-as-Simple)
GLASS_SLOTS = {'SM_Suit_Helmet', 'SM_Airlock_InnerDoor_Leaf', 'SM_SuitLocker_Suit',
               # ship layout: the porthole glass, bulkhead A's window, the cockpit door's porthole
               'SM_Ship_HoldSegment', 'SM_Ship_CabinSegment', 'SM_Ship_CabinSegment_Twin', 'SM_Ship_BulkheadA',
               'SM_CockpitDoor_Leaf',
               # Pillbox: the dome and the gunsight glass
               'SM_Pillbox_Bubble',
               # Stage 13 lounge: the window glass (one slot), the vending bay windows and the moon rock's dome
               'SM_Lounge_WindowGlass', 'SM_Lounge_Vending_Fizz', 'SM_Lounge_Vending_Snax', 'SM_Lounge_Vending_Sundae',
               'SM_Lounge_MoonRock',
               # stage 11: the complimentary bubble; the Recovery Tug's cabin bubble
               'SM_Float_Bubble', 'SM_RecoveryTug'}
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

# Earth launch E2: the stop bar lamps (red / green) and the sign's blink lamps keep their hue; the pylon's starburst is
# a lit sign face (its Ink letters sit on non-glow cells).
LAMPS |= {'SM_Field_StopBar', 'SM_Field_StopBar_Clear', 'SM_Field_StopBar_SignLamps'}
SIGN_FACES |= {'SM_Field_Pylon'}

# Dome terminal T2: the dome glass is glass-only (one slot); the gangway's glass is its second slot (by name); the
# cupola's starburst, the sputnik globes and the far model's windows are glow cells on MI_Palette_Lamp.
GLASS |= {'SM_Dome_Glass'}
GLASS_SLOTS |= {'SM_Gangway_Vault', 'SM_Gangway_Tube'}
# Stage 17 V5: the crew economy hood's bag is its glass slot; the halo is a neutral lit face (Starlight_Glow, 1.5x)
GLASS_SLOTS |= {'SM_Float_Hood_Crew'}
SIGN_FACES |= {'SM_Body_Halo'}
# Reward loop R2: the tube's clear section is its glass slot; the lava blobs glow low (MI_Palette_Sign, never a warning);
# the lever's lit lamp is Go Green on MI_Palette_Lamp (the gate is open: done)
GLASS_SLOTS |= {'SM_WishBook_Tube'}
SIGN_FACES |= {'SM_Decor_LavaBlob'}
LAMPS |= {'SM_GateLever_Lamp_On'}
# Switch-on S3: the Dispatch Console's lit diamond (Signal Blue: the chosen run, the objective colour)
LAMPS |= {'SM_Dispatch_Lamp_On'}
LAMPS |= {'SM_Dome_Cupola', 'SM_Dome_SputnikLamp', 'SM_Depot_FarModel'}

# ---------------------------------------------------------------- textures
# A set-only run keeps the existing palette textures and M_Toon_Master (they are shared by every kit mesh).
KIT_BASE = ONLY is None or not all(eal.does_asset_exist(p) for p in (
    TEX_DIR + '/T_Palette_BaseColor', TEX_DIR + '/T_Palette_RMA', MAT_DIR + '/M_Toon_Master', MAT_DIR + '/MI_Palette',
    MAT_DIR + '/MI_CRT_Screen'))
PALETTE = KIT_BASE or ONLY_SET in ('FlightDeck', 'AsteroidField', 'EarthField')   # cell 22 (Earth Sky); cells 24-26 (F4 rocks, scope); 27-31 (E2)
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

    # M_Windshield_Glass is built by build_glass_material.py (unlit since art Review 4 M1: the lit glass veiled space tan)
    _gp = os.path.join(SRC, 'build_glass_material.py')
    _gg = {'__name__': 'glass_lib', '__file__': _gp}
    exec(compile(open(_gp, encoding='utf-8').read(), _gp, 'exec'), _gg)
    glass = _gg['build_windshield_glass'](log)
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

if ONLY_SET in (None, 'Stage8'):
    # Passenger stage 8: the stowaway's body tint (child of M_Pax_Placeholder, SwatchUV = RockDust; only the stowaway)
    _pax = MAT_DIR + '/M_Pax_Placeholder'
    if eal.does_asset_exist(_pax):
        with open(f'{SRC}/Textures/Palette.csv', newline='') as f:
            _uv = {r['Name']: (float(r['U']), float(r['V'])) for r in csv.DictReader(f)}['RockDust']
        _mi = get_or_create('MI_Pax_RockDust', MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(_mi, unreal.load_asset(_pax))
        mel.set_material_instance_vector_parameter_value(_mi, 'SwatchUV', unreal.LinearColor(_uv[0], 1.0 - _uv[1], 0, 0))
        eal.save_loaded_asset(_mi)
        log.append(f'MI_Pax_RockDust: SwatchUV ({_uv[0]:.4f}, {1.0 - _uv[1]:.4f}) = RockDust')
    else:
        log.append('NOTE M_Pax_Placeholder missing: MI_Pax_RockDust not made (run --set PassengerBoarding first)')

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
PLANETS_ = {'SM_Origin_Earth', 'SM_Origin_CloudSea'}   # E5: unlit planet MIs (art Review 4), from build_planet_material.py


def build_planet_material():
    """E5 / art Review 4: M_Planet_Unlit with MI_Planet_Earth and MI_Planet_Clouds (build_planet_material.py), so the
    Origin Earth holds its brief values at any sun and exposure. Returns {mesh name: MI}."""
    _pp = os.path.join(SRC, 'build_planet_material.py')
    _pg = {'__name__': 'planet_lib', '__file__': _pp}
    exec(compile(open(_pp, encoding='utf-8').read(), _pp, 'exec'), _pg)
    return _pg['build_planet_materials'](log)


if ONLY_SET in (None, 'EarthSky'):
    mi_planets = build_planet_material()
else:
    mi_planets = {n: unreal.load_asset(MAT_DIR + '/' + mi) for n, mi in (('SM_Origin_Earth', 'MI_Planet_Earth'),
                  ('SM_Origin_CloudSea', 'MI_Planet_Clouds')) if eal.does_asset_exist(MAT_DIR + '/' + mi)}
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
    if n in PIXEL_ICONS:
        tex.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        tex.set_editor_property('filter', unreal.TextureFilter.TF_NEAREST)
    elif n in NOMIP_ICONS:
        tex.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    else:
        tex.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
    tex.set_editor_property('never_stream', True)
    tex.modify()
    log.append(f'{n}: {tex.blueprint_get_size_x()} x {tex.blueprint_get_size_y()}, sRGB {tex.get_editor_property("srgb")}, '
               f'{tex.get_editor_property("compression_settings")}, mips {tex.get_editor_property("mip_gen_settings")}, '
               f'never stream {tex.get_editor_property("never_stream")}')

# ---------------------------------------------------------------- F6d: player colours and the hull camera screen
F6D_MATS = ONLY_SET in (None, 'F6d')     # only these runs (re)build the suit MIs, RT_HullCam and M_HullCamScreen
SUIT_DEFAULT = ('MI_Suit_ShuttleOrange', 'MI_SuitTrim_CabinTeal', 'MI_SuitTrim_HullCream')   # body, trim, tether pair
def _hullcam_lib():
    """build_hullcam_screen.py: M_HullCamScreen (clear since Jake's call, 20 Dec 2026) and RT_HullCam (512 x 384)."""
    _hp = os.path.join(SRC, 'build_hullcam_screen.py')
    _hg = {'__name__': 'hullcam_lib', '__file__': _hp}
    exec(compile(open(_hp, encoding='utf-8').read(), _hp, 'exec'), _hg)
    return _hg


def build_f6d_materials():
    """T_Palette_Player / _RMA, MI_Suit_* x 8, MI_SuitTrim_*, RT_HullCam and M_HullCamScreen (EVA_Brief 22-23)."""
    out = {}
    at.import_asset_tasks([task(f'{SRC}/Textures/T_Palette_Player.png', TEX_DIR),
                           task(f'{SRC}/Textures/T_Palette_Player_RMA.png', TEX_DIR)])
    pcol, prma = unreal.load_asset(TEX_DIR + '/T_Palette_Player'), unreal.load_asset(TEX_DIR + '/T_Palette_Player_RMA')
    for tex, srgb in ((pcol, True), (prma, False)):
        tex.set_editor_property('srgb', srgb)
        tex.set_editor_property('filter', unreal.TextureFilter.TF_NEAREST)
        tex.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        tex.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        tex.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_PIXELS2D)
        tex.modify()
        log.append(f'{tex.get_name()}: {tex.blueprint_get_size_x()} x {tex.blueprint_get_size_y()}, sRGB {srgb}, nearest, no mips')
    pax_path = MAT_DIR + '/M_Pax_Placeholder'
    if not eal.does_asset_exist(pax_path):
        log.append('NOTE M_Pax_Placeholder missing: MI_Suit_* / MI_SuitTrim_* not made (run --set PassengerBoarding first)')
    else:
        pax = unreal.load_asset(pax_path)
        with open(f'{SRC}/Textures/Palette_Player.csv', newline='') as f:
            rows = list(csv.DictReader(f))
        for r in rows:            # the player palette is one row of 8 cells: SwatchUV = (U, 1 - V) = (U, 0.5)
            mi = get_or_create(r['BodyMI'], MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
            mel.set_material_instance_parent(mi, pax)
            mel.set_material_instance_texture_parameter_value(mi, 'PaletteColor', pcol)
            mel.set_material_instance_texture_parameter_value(mi, 'PaletteRMA', prma)
            mel.set_material_instance_vector_parameter_value(mi, 'SwatchUV', unreal.LinearColor(float(r['U']), 1.0 - float(r['V']), 0, 0))
            log.append(f'{r["BodyMI"]}: T_Palette_Player SwatchUV ({float(r["U"]):.4f}, {1.0 - float(r["V"]):.4f}) = {r["Name"]} '
                       f'{r["Hex"]}; trim {r["TrimMI"]}, tether pair {r["PairMI"]}')
        with open(f'{SRC}/Textures/Palette.csv', newline='') as f:
            uv = {r['Name']: (float(r['U']), float(r['V'])) for r in csv.DictReader(f)}
        trims = {r['Trim'] for r in rows} | {r['TetherPair'] for r in rows}
        trims |= {r[c][len('MI_SuitTrim_'):] for r in rows for c in ('BandMI', 'PipingMI') if r[c].startswith('MI_SuitTrim_')}
        for sw in sorted(trims):
            mi = get_or_create(f'MI_SuitTrim_{sw}', MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
            mel.set_material_instance_parent(mi, pax)
            mel.set_material_instance_vector_parameter_value(mi, 'SwatchUV', unreal.LinearColor(uv[sw][0], 1.0 - uv[sw][1], 0, 0))
            log.append(f'MI_SuitTrim_{sw}: T_Palette_BaseColor SwatchUV ({uv[sw][0]:.4f}, {1.0 - uv[sw][1]:.4f})')
    # the feed and the screen: build_hullcam_screen.py (RT_HullCam 512 x 384; the clear screen material)
    _hc = _hullcam_lib()
    _hc['build_hullcam_screen_material'](log, _hc['build_feed_target'](log))


def build_hullcam_screen(rt=None):
    """M_HullCamScreen on its own (--set F7aFix): build_hullcam_screen.py."""
    _hullcam_lib()['build_hullcam_screen_material'](log, rt)


if F6D_MATS:
    build_f6d_materials()
elif ONLY_SET == 'F7aFix':
    build_hullcam_screen()


def _load_or(path, fallback, what):
    if eal.does_asset_exist(path):
        return unreal.load_asset(path)
    if ONLY is None or ONLY & set(SETS['F6d']):
        log.append(f'NOTE {path} missing: {what} slots use MI_Palette (run --set F6d)')
    return fallback


SLOT_MATS = {'PlayerColour': _load_or(f'{MAT_DIR}/{SUIT_DEFAULT[0]}', None, 'PlayerColour'),
             'PlayerTrim': _load_or(f'{MAT_DIR}/{SUIT_DEFAULT[1]}', None, 'PlayerTrim'),
             'TetherPair': _load_or(f'{MAT_DIR}/{SUIT_DEFAULT[2]}', None, 'TetherPair'),
             'M_HullCamScreen': _load_or(f'{MAT_DIR}/M_HullCamScreen', None, 'the hull camera screen'),
             # the uniform's collar and cuffs, default player (Shuttle Orange): Cabin Teal bands, Ink piping (Review 1)
             'UniformBand': _load_or(f'{MAT_DIR}/MI_SuitTrim_CabinTeal', None, 'UniformBand'),
             'UniformPiping': _load_or(f'{MAT_DIR}/MI_SuitTrim_Ink', None, 'UniformPiping'),
             # S3: the Dispatch card face (Art/UI/Dispatch/make_dispatch_card_material.py, run first by import_dispatch.py)
             'M_DispatchCard': _load_or(f'{MAT_DIR}/M_DispatchCard', None, 'the Dispatch card face'),
             # Review 8: a lit-face slot on a mesh that is otherwise palette (the gate sign's starburst, the canopy can lens)
             'M_SignFace': mi_sign}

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
    # Keep the FBX vertex colours (the glass glints live in vertex alpha). The engine default (BaseEditorPerProject
    # UserSettings.ini) is Ignore: no colour buffer, VertexColor reads white, every glass pane a glint (art Review 4).
    sd.set_editor_property('vertex_color_import_option', unreal.VertexColorImportOption.REPLACE)
    tasks.append(task(f'{fbx_dir}/{fn}', MESH_DIR, ui))
    # Re-runs: the legacy factory reimports an existing mesh with the asset's stored import data, not `ui`.
    old = f'{MESH_DIR}/{fn[:-4]}'
    if eal.does_asset_exist(old):
        aid = unreal.load_asset(old).get_editor_property('asset_import_data')
        if isinstance(aid, unreal.FbxStaticMeshImportData):
            aid.set_editor_property('convert_scene_unit', True)
            aid.set_editor_property('vertex_color_import_option', unreal.VertexColorImportOption.REPLACE)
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
        slot_ = str(sm.static_materials[i].material_slot_name) if i < n_slots else ''
        if slot_ in SLOT_MATS:             # F6d: matched by the slot's name (PlayerColour, PlayerTrim, TetherPair, the screen)
            m_ = SLOT_MATS[slot_] or mi_pal
        elif name in GLASS:
            m_ = m_glass
        elif name in GLASS_SLOTS and 'glass' in str(sm.static_materials[i].material_slot_name).lower():
            m_ = m_glass
        elif name == 'SM_Ctrl_CRT' and i == 1:
            m_ = mi_scr
        elif name == 'SM_Depot_Berth' and i == 1:
            m_ = mi_lamp                                         # F7: the lit target face (the DOCK camera feed)
        elif name == 'SM_FlightDeck_RadarScope' and i == 1:
            m_ = m_scope if m_scope is not None else mi_pal      # the screen: M_RadarScope once it exists
        elif name in ROCKS_:
            m_ = mi_rock
        elif name in PLANETS_:
            m_ = mi_planets.get(name, mi_pal)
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
if ONLY_SET in SET_SOUNDS:                      # the set's sounds: import_sfx.py imports, sets up and saves each wave
    _sfx_py = os.path.join(os.path.dirname(os.path.dirname(SRC)), 'Tools', 'Audio', 'import_sfx.py')
    _argv = sys.argv
    sys.argv = [_sfx_py] + SET_SOUNDS[ONLY_SET]
    try:
        exec(compile(open(_sfx_py, encoding='utf-8').read(), _sfx_py, 'exec'), {'__name__': '__main__'})
        log.append('sounds via import_sfx.py: ' + ', '.join('SFX_' + n for n in SET_SOUNDS[ONLY_SET]))
    finally:
        sys.argv = _argv
out = '\n'.join(log)
unreal.log('FirstPlayable import:\n' + out)
with open(f'{SRC}/import_report{"_" + ONLY_SET if ONLY_SET else ""}.txt', 'w') as f:
    f.write(out + '\n')
