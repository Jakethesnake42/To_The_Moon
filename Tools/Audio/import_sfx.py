# Import synthesized WAVs from Art/Audio/SFX to /Game/Audio/SFX as Sound Waves (re-imports in place if they exist).
# Sets Looping, the starting volume and the attenuation from Art/Audio/README.md "Setup suggestions", and copies the
# sound class of an existing wave (SFX_BoltClunk). Saves only the waves it imports.
#
# Headless (the open editor must not have these waves loaded; a brand-new wave is safe):
#   "C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" ^
#     "C:/Users/Mulli/Projects/To_the_Moon/ToTheMoon.uproject" -run=pythonscript ^
#     -script="C:/Users/Mulli/Projects/To_the_Moon/Tools/Audio/import_sfx.py TugHonk" -unattended -nop4 -nosplash
# In the editor's Python console:  py "C:/Users/Mulli/Projects/To_the_Moon/Tools/Audio/import_sfx.py" TugHonk
#
# Per-sound settings: add a row to SETTINGS (attenuation: 'S', 'M', 'L' or None = 2D; volume; looping).
import sys
import unreal

SRC = 'C:/Users/Mulli/Projects/To_the_Moon/Art/Audio/SFX/'
DST = '/Game/Audio/SFX'
SETTINGS = {
    'TugHonk': (None, 0.6, False),       # F6c: PlaySound2D on every client (OutsideStateComponent), no attenuation
    # F7 docking (DockingStation.cpp): the beeper, chime and wave-off play at the station; the bonk is 2D on every machine
    'DockBeep': ('M', 0.4, False),
    'DockChime': ('M', 1.0, False),
    'DockWaveOff': ('M', 0.6, False),
    'DockBonk': (None, 1.0, False),
    # F7a: the sputter's cough and catch are ship-wide (2D on every machine); the relight bangs at the mended pod
    'EngineCough': (None, 0.8, False),
    'EngineCatch': (None, 0.6, False),
    'ThrusterRelight': ('L', 0.9, False),
    # Stage 13 shore leave: the horn is big (three speakers at once); the muzak sits low in the mix (about -24 dB with
    # the attenuation); loops are flagged looping so an AmbientSound or a looped component plays them seamlessly
    'ShoreHorn': ('L', 1.0, False),
    'HornButton': ('S', 0.8, False),
    'FlipClack': ('S', 0.35, False),
    'PaxSnore': ('S', 0.5, True),
    'LoungeMuzak': ('L', 0.25, True),
    'VendingHum': ('S', 0.3, True),
    'VendingUse': ('S', 0.6, False),
    'TelescopeCoin': ('S', 0.6, False),
    'TelescopeTick': ('S', 0.3, True),
    'PhotoBooth': ('M', 0.7, False),
    'CorridorTube': ('S', 0.35, True),
    'CorridorCrackle': ('S', 0.6, False),
    # Stage 11 blowout and rescue (Docs/Art/Brief_Stage11_Blowout.md section 8): the rush is the ship-wide 2D bed
    'SealHiss': ('L', 0.7, False),
    'BlowoutPop': ('L', 1.0, False),
    'BlowoutRush': (None, 0.6, False),
    'RingCatch': ('M', 0.7, False),
    'FloatSqueal': ('M', 0.4, False),
    'BubblePop': ('M', 0.6, False),
    'TugScoop': ('L', 0.8, False),
    # Stage 8 ticket check and stowaway (Docs/Art/Brief_Stage8_Stowaway.md section 8)
    'TicketPunch': ('S', 0.6, False),
    'WCDoorRattle': ('M', 0.7, False),
    'WCDoorBurst': ('M', 0.8, False),
    'CaseStandUp': ('M', 0.7, False),
    'StowawayPant': ('S', 0.5, True),
    'StowawayScamper': ('M', 0.4, True),
    # Stage 9 ticket offer and Express Disembarkation (Docs/Art/Brief_Stage9_Lever.md section 7): the jingle is the PA (2D)
    'ExpressAlarm': ('M', 0.6, False),
    'InterlockAlarm': ('L', 0.8, False),
    'GuardFlip': ('S', 0.6, False),
    'ExpressFwoomp': ('L', 0.9, False),
    'ExpressJingle': (None, 0.7, False),
    'WalkUpFare': ('M', 0.7, False),
    'PocketPat': ('S', 0.4, False),
    # Mixed runs 14d oversize luggage dent sounds (Docs/Art/Brief_Stage14d_Oversize.md section 3)
    'OversizeTubaParp': ('M', 0.8, False),
    'OversizeClockBong': ('M', 0.8, False),
    'OversizeCanoeThunk': ('M', 0.8, False),
    # F6e-3 the Gibby Jets (Docs/Art/Brief_F6e_GibbyJets.md section 5). 3D Small for the other players; the wearer's
    # copy is PlaySound2D (attenuation ignored), -6 dB and low-passed in code. The empty click is owner-only (2D).
    'JetFwipLoop': ('S', 0.5, True),
    'JetFwipStart_01': ('S', 0.5, False),
    'JetFwipStart_02': ('S', 0.5, False),
    'JetFwipStart_03': ('S', 0.5, False),
    'JetSputter': ('S', 0.6, False),
    'JetCutOut': ('S', 0.7, False),
    'JetEmptyClick': (None, 0.5, False),
    'JetHoldOn': ('S', 0.5, False),
    'JetHoldOff': ('S', 0.5, False),
    'JetLowBeep': ('S', 0.4, False),
    'ValveHissLoop': ('S', 0.5, True),
    'ValveDialTick': ('S', 0.35, False),
    # Stage 17 V5 vitals (Docs/Art/Brief_Stage17V5_Vitals.md section 6). Owner-only sounds are 2D; the heartbeat carries
    # ATT_SFX_Heartbeat for the others (PlaySound2D for the owner ignores it). 'H' is made below if it is missing.
    'BreathLoop': (None, 0.5, True),
    'ColdChatter': (None, 0.45, True),
    'HeartbeatLubDub': ('H', 0.7, False),
    'BlackoutDown': (None, 0.7, False),
    'WakeUp': ('S', 0.7, False),
    'CanisterHissLoop': ('S', 0.5, True),
    'CanisterPop': ('S', 0.7, False),
    'DeathSting': ('M', 0.8, False),
    'HaloChime': ('S', 0.5, False),
    'HeckleBoop': ('S', 0.6, False),
    'CrewLostSting': (None, 0.7, False),
    # Reward loop R2, the Hangar and Wish Book (Docs/Art/RewardLoop_Brief.md section 6). The till and the honk are UI
    # sounds, 2D at -3 dB (0.7); nothing in the Hangar is louder than the PA. A lapsed order plays the honk at 0.35.
    'TubeThunk': ('S', 0.7, False),
    'TillKaChing': (None, 0.7, False),
    'RejectedHonk': (None, 0.7, False),
    'FitOutClatter': ('S', 0.7, False),
    'GateLeverClunk': ('M', 0.8, False),
    'GateLeverRatchet': ('S', 0.5, True),
    'ShutterRattle': ('M', 0.7, False),
    'BookPageFlip': (None, 0.5, False),
    # Reward loop R3, the ship upgrades (Docs/Art/RewardLoop_Brief.md R3.6): all 3D Small at the part.
    'QuickRatchetStrap': ('S', 0.6, False),
    'QuickRatchetRelease': ('S', 0.5, False),
    'ClampHeld': ('S', 0.7, False),
    'CushionSit': ('S', 0.5, False),
    # S3, the Gibby Dispatch Console (Docs/Art/Brief_DispatchConsole.md section 5): Hangar-quiet; the bell is the loudest
    # of the three and still under the PA
    'DispatchKeyClunk': ('S', 0.8, False),
    'DispatchBell': ('M', 0.6, False),
    'DispatchBuzz': ('S', 0.5, False),
    # Pillbox P2, the Rock-Buster gun (Docs/Art/Pillbox_Brief.md "Effects and sounds"): 5 zaps a second, so the zaps sit
    # low; the bust over the chip; the SAVE sting is the loudest, 2D on every machine under the cockpit bark
    'PillboxZap_L': ('M', 0.45, False),
    'PillboxZap_R': ('M', 0.45, False),
    'PillboxDryClick': ('S', 0.7, False),
    'PillboxDing': ('S', 0.6, False),
    'PillboxHiss': ('M', 0.6, False),
    'PillboxChip': (None, 0.35, False),
    'PillboxBust': (None, 0.6, False),
    'PillboxSave': (None, 0.8, False),
}
ATT = {'S': '/Game/Audio/ATT_SFX_Small', 'M': '/Game/Audio/ATT_SFX_Medium', 'L': '/Game/Audio/ATT_SFX_Large',
       'H': '/Game/Audio/ATT_SFX_Heartbeat'}


def log(msg):
    unreal.log_warning('[import_sfx] ' + msg)       # Warning: Display-level logs are filtered in a commandlet
    print('[import_sfx] ' + msg)


names = [a for a in sys.argv[1:] if not a.startswith('-')] or list(SETTINGS)
unknown = [n for n in names if n not in SETTINGS]
if unknown:
    log('ERROR no SETTINGS row for: ' + ', '.join(unknown))
    names = [n for n in names if n in SETTINGS]


def ensure_vitals_audio_assets():
    """V5: ATT_SFX_Heartbeat (a copy of ATT_SFX_Small: full at 0, silent at 300 cm, so only someone close hears a
    crewmate's heart) and SMX_Blackout (the owner's muffle while blacked out: every sound of the SFX sound class
    low-passed to 800 Hz at -8 dB; the code pushes it on BlackoutBegin and pops it on waking or death)."""
    eal = unreal.EditorAssetLibrary
    hb = ATT['H']
    if not eal.does_asset_exist(hb):
        eal.duplicate_asset(ATT['S'], hb)
    att = unreal.load_asset(hb)
    if att:
        st = att.get_editor_property('attenuation')
        st.set_editor_property('attenuation_shape', unreal.AttenuationShape.SPHERE)
        st.set_editor_property('attenuation_shape_extents', unreal.Vector(0.0, 0.0, 0.0))
        st.set_editor_property('falloff_distance', 300.0)
        att.set_editor_property('attenuation', st)
        log('ATT_SFX_Heartbeat: inner radius %.0f, falloff %.0f cm, saved %s' % (
            st.get_editor_property('attenuation_shape_extents').x, st.get_editor_property('falloff_distance'),
            eal.save_loaded_asset(att, only_if_is_dirty=False)))
    mix_path = '/Game/Audio/SMX_Blackout'
    mix = unreal.load_asset(mix_path) if eal.does_asset_exist(mix_path) else None
    if mix is None:
        mix = unreal.AssetToolsHelpers.get_asset_tools().create_asset('SMX_Blackout', '/Game/Audio', unreal.SoundMix,
                                                                     unreal.SoundMixFactory())
    ref_w = unreal.load_asset(DST + '/SFX_BoltClunk')
    sc = ref_w.get_editor_property('sound_class_object') if ref_w else None
    if sc is None:
        # The project waves carry no class, so they play through the engine default class (Master): muffle that.
        sc = unreal.load_asset('/Engine/EngineSounds/Master')
    if mix and sc:
        adj = unreal.SoundClassAdjuster()
        adj.set_editor_property('sound_class_object', sc)
        adj.set_editor_property('volume_adjuster', 0.4)          # -8 dB
        adj.set_editor_property('pitch_adjuster', 1.0)
        adj.set_editor_property('low_pass_filter_frequency', 800.0)
        adj.set_editor_property('apply_to_children', True)
        mix.set_editor_property('sound_class_effects', [adj])
        for prop, val in (('fade_in_time', 0.3), ('fade_out_time', 0.4)):
            try:
                mix.set_editor_property(prop, val)
            except Exception as e:      # not exposed to Python in every engine version
                log('WARN SMX_Blackout: %s not set (%s)' % (prop, e))
        log('SMX_Blackout: class %s, volume 0.40, low-pass 800 Hz, saved %s' % (
            sc.get_name(), eal.save_loaded_asset(mix, only_if_is_dirty=False)))
    elif not sc:
        log('ERROR SMX_Blackout: no sound class on SFX_BoltClunk and no /Engine/EngineSounds/Master')


if any(SETTINGS[n][0] == 'H' for n in names):
    ensure_vitals_audio_assets()
tasks = []
for n in names:
    t = unreal.AssetImportTask()
    t.filename = SRC + 'SFX_%s.wav' % n
    t.destination_path = DST
    t.destination_name = 'SFX_' + n
    t.replace_existing = True
    t.automated = True
    t.save = False
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
ref = unreal.load_asset(DST + '/SFX_BoltClunk')
cls = ref.get_editor_property('sound_class_object') if ref else None
for n in names:
    w = unreal.load_asset('%s/SFX_%s' % (DST, n))
    if w is None:
        log('ERROR SFX_%s not imported' % n)
        continue
    att_key, vol, loop = SETTINGS[n]
    w.set_editor_property('looping', loop)
    w.set_editor_property('volume', vol)
    w.set_editor_property('attenuation_settings', unreal.load_asset(ATT[att_key]) if att_key else None)
    if cls:
        w.set_editor_property('sound_class_object', cls)
    ok = unreal.EditorAssetLibrary.save_loaded_asset(w, only_if_is_dirty=False)
    a = w.get_editor_property('attenuation_settings')
    log('SFX_%-12s %.2f s loop %s vol %.2f att %s class %s saved %s' % (
        n, w.get_editor_property('duration'), w.get_editor_property('looping'), w.get_editor_property('volume'),
        a.get_name() if a else 'none (2D)', cls.get_name() if cls else None, ok))
