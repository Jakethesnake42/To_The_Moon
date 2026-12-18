# Audio

Placeholder sound effects, synthesized by `Tools/Audio/synth_sfx.py` (no samples, no downloads; deterministic).
Re-run: `python Tools/Audio/synth_sfx.py` (rewrites every WAV and this file). 48 kHz, 16-bit, mono, peaks at -3 dBFS.

Import each WAV as `/Game/Audio/SFX/SFX_<Name>` (USoundWave). Waves marked **loop** must have **Looping** ticked
on the imported Sound Wave: the code plays them with `UAudioComponent::Play()` and stops them with `Stop()`.

| File | What it is | Goes in | Loop / one-shot | Unreal asset |
| --- | --- | --- | --- | --- |
| `SFX/SFX_CrateDent.wav` | Sheet-metal crate dent: thud, cartoony bonk, crumple crunch | `UCargoCrateType::DamageSound` (Cargo/CargoCrateType.h) on every non-fragile crate type data asset; plays via PlaySoundAtLocation | one-shot (0.5 s) | `/Game/Audio/SFX/SFX_CrateDent` |
| `SFX/SFX_CrateDentFragile.wav` | Crate dent plus glass crack and tinkle (the header asks for 'crunch and glass tinkle' on Fragile) | `UCargoCrateType::DamageSound` on the Fragile crate type data asset | one-shot (1 s) | `/Game/Audio/SFX/SFX_CrateDentFragile` |
| `SFX/SFX_DeliveryBuzzer.wav` | Game-show 'nope' buzzer, two detuned saws | `ADeliverySignButton::BuzzerSound` (Arrival/DeliverySignButton.h); played by its BuzzerAudio component while held: set the wave to Looping | **loop** (0.5 s) | `/Game/Audio/SFX/SFX_DeliveryBuzzer` |
| `SFX/SFX_LaunchKeyBuzzer.wav` | Higher pulsed 'ehh-ehh' reject buzzer (2 pulses per loop) | `ALaunchKey::BuzzerSound` (Preflight/LaunchKey.h); played by its BuzzerAudio component while held: set the wave to Looping | **loop** (0.5 s) | `/Game/Audio/SFX/SFX_LaunchKeyBuzzer` |
| `SFX/SFX_StampSlam.wav` | Rubber stamp slammed on a desk: slap, thud, pens hopping | `URunResultsWidget::StampSound` (Payout/RunResultsWidget.h, EditDefaultsOnly: set on the results widget class/Blueprint); PlaySound2D, no attenuation | one-shot (0.6 s) | `/Game/Audio/SFX/SFX_StampSlam` |
| `SFX/SFX_PreflightSign.wav` | Chunky button clunk plus a cheery two-note 'bip-bip' as the lamp lights | `APreflightCheckButton::SignSound` (Preflight/PreflightCheckButton.h) on each check button | one-shot (0.45 s) | `/Game/Audio/SFX/SFX_PreflightSign` |
| `SFX/SFX_PumpHandleClank.wav` | Ratchet clicks then a heavy metal lever clank | `AFuelPumpHandle::ClankSound` (Refuel/FuelPumpControls.h, pump handle) | one-shot (0.7 s) | `/Game/Audio/SFX/SFX_PumpHandleClank` |
| `SFX/SFX_PumpClipClick.wav` | Snappy double click of a spring clip | `AFuelPumpClip::ClickSound` (Refuel/FuelPumpControls.h) | one-shot (0.2 s) | `/Game/Audio/SFX/SFX_PumpClipClick` |
| `SFX/SFX_PumpThrum.wav` | Fuel pump running: 50 Hz motor hum, 4 piston chugs per second, gurgle and bubbles | `AFuelPumpStation::PumpThrumSound` (Refuel/FuelPumpStation.h); PumpAudio plays it while fuel flows and Stop()s it: set the wave to Looping | **loop** (2 s) | `/Game/Audio/SFX/SFX_PumpThrum` |
| `SFX/SFX_SurgeWarning.wav` | Amber 'boop-beep', pressure groan, three coughs and a rattle | `AFuelPumpStation::SurgeWarningSound` | one-shot (1.3 s) | `/Game/Audio/SFX/SFX_SurgeWarning` |
| `SFX/SFX_BraceThunk.wav` | Heavy dull thunk with a short held-back hiss (braced surge) | `AFuelPumpStation::BraceThunkSound` | one-shot (0.6 s) | `/Game/Audio/SFX/SFX_BraceThunk` |
| `SFX/SFX_PopSpray.wav` | Cork-style pop then a fluttering fuel spray and splats (unbraced surge) | `AFuelPumpStation::PopSpraySound` | one-shot (1.4 s) | `/Game/Audio/SFX/SFX_PopSpray` |
| `SFX/SFX_SeatClunk.wav` | Nozzle seats in the port: 'chk' then a metal clunk | `AFuelPumpStation::SeatClunkSound` | one-shot (0.5 s) | `/Game/Audio/SFX/SFX_SeatClunk` |
| `SFX/SFX_FullDing.wav` | Auto shut-off clack then a gas-station bell ding (E6) | `AFuelPumpStation::FullDingSound` | one-shot (1.8 s) | `/Game/Audio/SFX/SFX_FullDing` |
| `SFX/SFX_HoseRip.wav` | Rubber creak, snap, cartoony 'sproing' and flying bits | `AFuelPumpStation::HoseRipSound` | one-shot (1.1 s) | `/Game/Audio/SFX/SFX_HoseRip` |
| `SFX/SFX_ClampClunk.wav` | Docking clamps close: hydraulic 'tsk', 'ka-CHUNK', ringing hull, hiss | NO SLOT: the clamp clunk is `UArrivalSequenceComponent::DoClunk` (Arrival/ArrivalSequenceComponent.cpp, server) / `AShipInteriorVolume::KickAllLoose`; needs a multicast or replicated cue to play on every machine | one-shot (1.6 s) | `/Game/Audio/SFX/SFX_ClampClunk` |
| `SFX/SFX_LaunchRumble.wav` | Rocket launch rumble: brown-noise roar, 41 Hz engine tone, crackle | NO SLOT: the launch shake (`ULaunchSequenceComponent` / `AShipInteriorVolume` launch motion, camera shake `UShipRumbleCameraShake`); loop it while the shake runs, volume from the shake strength | **loop** (3 s) | `/Game/Audio/SFX/SFX_LaunchRumble` |
| `SFX/SFX_PAChime.wav` | Airline PA 'ding-dong' (E5, C5) on a vibraphone | NO SLOT: nothing plays announcements yet (Docs/Vision.md wants chirpy announcements); for phase changes / mission director messages | one-shot (2.4 s) | `/Game/Audio/SFX/SFX_PAChime` |
| `SFX/SFX_HoldDoorSlide.wav` | Cargo door motor whine and roller rumble over 1.5 s, thunk at the stop | NO SLOT: `AHoldDoor` (Preflight/HoldDoor.h) door button open/shut (CloseSeconds 1.5 s) | one-shot (1.8 s) | `/Game/Audio/SFX/SFX_HoldDoorSlide` |
| `SFX/SFX_HoldDoorBang.wav` | Latch gives, door whooshes open and bangs, leaf rattles | NO SLOT: `AHoldDoor` pop open (the unlatched door pops in Cruise, LaunchSequenceComponent) | one-shot (1.2 s) | `/Game/Audio/SFX/SFX_HoldDoorBang` |
| `SFX/SFX_HoldDoorLatch.wav` | Latch lever thrown: detent scrape and clack | NO SLOT: the latch lever, `AHoldDoorControl` (Preflight/HoldDoorControl.h) / `AHoldDoor` latch | one-shot (0.35 s) | `/Game/Audio/SFX/SFX_HoldDoorLatch` |
| `SFX/SFX_DraftWind.wav` | Gusting wind through the open hold door | NO SLOT: the draft in flight (LaunchSequenceComponent bDraftOn / AShipInteriorVolume door draft); loop while the draft is on | **loop** (3 s) | `/Game/Audio/SFX/SFX_DraftWind` |
| `SFX/SFX_CrateBump.wav` | Light crate knock for ordinary (non-denting) collisions | NO SLOT: `ACargoCrate` keeps hit events on 'for sounds' (Physics/CargoCrate.cpp); a Blueprint OnComponentHit could play it scaled by impact speed | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_CrateBump` |
| `SFX/SFX_ButtonPress.wav` | Generic chunky cockpit push-button click-thunk | NO SLOT: spare for cockpit buttons/toggles (Docs/ArtStyle.md: pair every control with a click), e.g. `ALaunchReadyButton`, hold door button | one-shot (0.25 s) | `/Game/Audio/SFX/SFX_ButtonPress` |
| `SFX/SFX_KeyTurn.wav` | Launch key turned: two ratchet clicks and a detent clack | NO SLOT: `ALaunchKey` press/turn (only BuzzerSound exists) | one-shot (0.35 s) | `/Game/Audio/SFX/SFX_KeyTurn` |
| `SFX/SFX_FizzPour.wav` | Gibby Fizz pour: lever clack, rising soda stream with glugs, tap clack, fizz sparkle | `AGibbyFizzDispenser::PourSound` (Passengers/GibbyFizzDispenser.h); default path is `FizzPourSoundPath` in GibbyFizzDispenser.cpp (now SFX_PumpClipClick): repoint it or set it on the placed dispenser | one-shot (0.8 s) | `/Game/Audio/SFX/SFX_FizzPour` |
| `SFX/SFX_FizzServe.wav` | Passenger sips: short gurgly slurp, then a warm gliding 'ahh' tone and bubbles (no voice) | `APassengerCharacter::ServeSound` (Passengers/PassengerCharacter.h, set on BP_PassengerCharacter); plays when a cup is served | one-shot (0.4 s) | `/Game/Audio/SFX/SFX_FizzServe` |
| `SFX/SFX_RockKlaxon.wav` | Cheery two-tone car-horn 'ah-OOO-gah' (detuned saws, 600 Hz reed band-pass), 1 s cycle with a 0.15 s gap | `URadarScopeComponent::KlaxonSound` (Flight/RadarScopeComponent.h); loops while COLLISION is on, from the klaxon horn (or the ThreatBar socket): set the wave to Looping. ATT_SFX_Large | **loop** (1 s) | `/Game/Audio/SFX/SFX_RockKlaxon` |
| `SFX/SFX_RockHitLight.wav` | 'CLANG': a hull plate struck from outside, struck-metal modes, then small rattles | `UAsteroidFieldComponent::HitLightSound` (Hazards/AsteroidFieldComponent.h), at the zone's hole point. ATT_SFX_Large | one-shot (0.9 s) | `/Game/Audio/SFX/SFX_RockHitLight` |
| `SFX/SFX_RockHitHeavy.wav` | 'KA-RUNCH': boom and three crumples, then a cheery ship's-bell ding (E6) and a debris rattle | `UAsteroidFieldComponent::HitHeavySound`, at the hole point. ATT_SFX_Large | one-shot (2 s) | `/Game/Audio/SFX/SFX_RockHitHeavy` |
| `SFX/SFX_RockGlance.wav` | Glancing blow: a grinding scrape sliding down (1,800 to 700 Hz) and gravel ticks, no boom | `UAsteroidFieldComponent::GlancingSound`, at the hole point. ATT_SFX_Large | one-shot (0.7 s) | `/Game/Audio/SFX/SFX_RockGlance` |
| `SFX/SFX_RockShatter.wav` | A stony crack and a gravel burst (layered on RockHitLight when a small rock breaks) | `UAsteroidFieldComponent::ShatterSound`, at the hole point. ATT_SFX_Large | one-shot (0.6 s) | `/Game/Audio/SFX/SFX_RockShatter` |
| `SFX/SFX_RockWhoosh.wav` | Near miss: noise swelling 300 to 1,500 Hz with a doppler dip to 400 Hz, a 40 Hz rumble under it | `UAsteroidFieldComponent::NearMissSound`, 6 m outside the hull on the rock's side (gain by size: 0.6 / 0.8 / 1.0). ATT_SFX_Large | one-shot (0.9 s) | `/Game/Audio/SFX/SFX_RockWhoosh` |
| `SFX/SFX_JunkSplat.wav` | A soft wet splat (noise slap, 150 Hz thump) and two hollow plastic tray clicks | `UAsteroidFieldComponent::JunkSplatSound`, at the windshield centre. ATT_SFX_Medium | one-shot (0.5 s) | `/Game/Audio/SFX/SFX_JunkSplat` |
| `SFX/SFX_ScopePing.wav` | Soft sonar pip: 1,100 Hz sine, 2 ms attack, 0.3 s decay | `URadarScopeComponent::PingSound`, once a turn as the sweep passes ahead, at the scope. ATT_SFX_Small | one-shot (0.35 s) | `/Game/Audio/SFX/SFX_ScopePing` |
| `SFX/SFX_ScopeStatic.wav` | Crackling static: noise band-passed 1-5 kHz with about 15 random pops a second | `URadarScopeComponent::StaticSound`, at the scope, volume = Static (0.25 dented, 1.0 broken): set the wave to Looping. ATT_SFX_Small | **loop** (2 s) | `/Game/Audio/SFX/SFX_ScopeStatic` |
| `SFX/SFX_RockCaution.wav` | Soft two-note 'bing-bong' a fourth apart (A5, E5) on the vibraphone, quieter than PAChime | `URadarScopeComponent::CautionSound`, when ROCK first lights (not again within 4 s), at the ThreatBar. ATT_SFX_Medium | one-shot (0.6 s) | `/Game/Audio/SFX/SFX_RockCaution` |
| `SFX/SFX_LeakHiss.wav` | Air rushing out: noise band-passed 2-6 kHz with a slow 0.5 Hz swell and a low rumble (F3 debt) | Slot to add (gameplay-coder): a looping audio component at the zone's `Hole` while it leaks; set the wave to Looping. ATT_SFX_Medium | **loop** (2 s) | `/Game/Audio/SFX/SFX_LeakHiss` |
| `SFX/SFX_FireCrackle.wav` | Campfire crackle with soft 'fwoo' gusts (F3 debt) | Slot to add: looping at the zone's `Fire` socket while burning, volume with the fire's `User.Size` (0.6 / 0.8 / 1.0); set Looping. ATT_SFX_Medium | **loop** (2 s) | `/Game/Audio/SFX/SFX_FireCrackle` |
| `SFX/SFX_BoxSparks.wav` | Electric crackle and spits: gated bursts of a 120 Hz buzz with bright ticks (F3 debt) | Slot to add: looping at the junction box's `Sparks` socket while it sparks; set Looping. ATT_SFX_Small | **loop** (1.5 s) | `/Game/Audio/SFX/SFX_BoxSparks` |
| `SFX/SFX_LeakBurst.wav` | The first second of a hole: a thump and a big 'FWOOOSH' falling in pitch into the hiss (Should) | Slot to add: once at the zone's `Hole` when it breaks, then LeakHiss. ATT_SFX_Large | one-shot (1 s) | `/Game/Audio/SFX/SFX_LeakBurst` |
| `SFX/SFX_PlugWhistle.wav` | A thin, slightly wavering 2.2 kHz whistle, a kettle almost boiling | Slot to add: looping at the `Hole` while plugged, a plate is seated, or the tape is older than 50 s; set Looping. ATT_SFX_Small | **loop** (1.5 s) | `/Game/Audio/SFX/SFX_PlugWhistle` |
| `SFX/SFX_CorkWhistle.wav` | A squeaky, rubbery whistle with a comic 3 Hz wobble (Should) | Slot to add: looping at the `Hole` while a crew member corks it; set Looping. ATT_SFX_Small | **loop** (1 s) | `/Game/Audio/SFX/SFX_CorkWhistle` |
| `SFX/SFX_CorkThwump.wav` | A suction-cup 'thwump' (Should) | Slot to add: on the corked player when the hole grabs them. ATT_SFX_Medium | one-shot (0.4 s) | `/Game/Audio/SFX/SFX_CorkThwump` |
| `SFX/SFX_CorkPop.wav` | A champagne-cork 'pop' (Should) | Slot to add: on the corked player when they come free. ATT_SFX_Medium | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_CorkPop` |
| `SFX/SFX_PlateClunk.wav` | A metal plate slapped flat on a wall: thunk and a short ring | Slot to add: at the plate when it seats on `PatchSeat`. ATT_SFX_Medium | one-shot (0.5 s) | `/Game/Audio/SFX/SFX_PlateClunk` |
| `SFX/SFX_MagnetClack.wav` | Two fast clacks, the magnet pucks grabbing | Slot to add: at the plate when it is let go and stays stuck. ATT_SFX_Small | one-shot (0.25 s) | `/Game/Audio/SFX/SFX_MagnetClack` |
| `SFX/SFX_PlatePopClang.wav` | The plate pops off: a rising 'ploink', then two clanging bounces on the floor | Slot to add (gameplay-coder / physics-netcode): at the plate when an unwelded plate pops. ATT_SFX_Medium | one-shot (1 s) | `/Game/Audio/SFX/SFX_PlatePopClang` |
| `SFX/SFX_WeldBuzz.wav` | Arc hum: a 120 Hz buzzy square under flickering fizz, steady | Slot to add: looping at the welder's `Tip` while welding; set Looping. ATT_SFX_Medium | **loop** (1 s) | `/Game/Audio/SFX/SFX_WeldBuzz` |
| `SFX/SFX_WeldCrackle_01.wav` | Arc crackle pops, variant 1 of 4 | Slot to add: at the welder's `Tip`, a random variant every 0.3-0.8 s over WeldBuzz; alone for the spark shower. ATT_SFX_Small | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_WeldCrackle_01` |
| `SFX/SFX_WeldCrackle_02.wav` | Arc crackle pops, variant 2 of 4 | Slot to add: at the welder's `Tip`, a random variant every 0.3-0.8 s over WeldBuzz; alone for the spark shower. ATT_SFX_Small | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_WeldCrackle_02` |
| `SFX/SFX_WeldCrackle_03.wav` | Arc crackle pops, variant 3 of 4 | Slot to add: at the welder's `Tip`, a random variant every 0.3-0.8 s over WeldBuzz; alone for the spark shower. ATT_SFX_Small | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_WeldCrackle_03` |
| `SFX/SFX_WeldCrackle_04.wav` | Arc crackle pops, variant 4 of 4 | Slot to add: at the welder's `Tip`, a random variant every 0.3-0.8 s over WeldBuzz; alone for the spark shower. ATT_SFX_Small | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_WeldCrackle_04` |
| `SFX/SFX_WeldDone.wav` | The big 'KA-CLANK' and a short cooling tick-tick-tick | Slot to add: at the plate when the bead reaches 100 %. ATT_SFX_Large | one-shot (1.2 s) | `/Game/Audio/SFX/SFX_WeldDone` |
| `SFX/SFX_CableYank.wav` | A cable twanging taut, a whip, then a distant clonk | Slot to add: at the welder when the 9 m cable yanks it out of the hand. ATT_SFX_Medium | one-shot (0.8 s) | `/Game/Audio/SFX/SFX_CableYank` |
| `SFX/SFX_TapeRip_01.wav` | Duct tape pulled off the roll, 'zzzrip', variant 1 of 3 | Slot to add: at the hole, a variant every 0.6 s while taping. ATT_SFX_Small | one-shot (0.5 s) | `/Game/Audio/SFX/SFX_TapeRip_01` |
| `SFX/SFX_TapeRip_02.wav` | Duct tape pulled off the roll, 'zzzrip', variant 2 of 3 | Slot to add: at the hole, a variant every 0.6 s while taping. ATT_SFX_Small | one-shot (0.5 s) | `/Game/Audio/SFX/SFX_TapeRip_02` |
| `SFX/SFX_TapeRip_03.wav` | Duct tape pulled off the roll, 'zzzrip', variant 3 of 3 | Slot to add: at the hole, a variant every 0.6 s while taping. ATT_SFX_Small | one-shot (0.5 s) | `/Game/Audio/SFX/SFX_TapeRip_03` |
| `SFX/SFX_TapeFlutter.wav` | A loose flap fluttering 'brrrt' in the draft (Should) | Slot to add: looping at the `_Taped` panel's `Flap` socket from 50 to 60 s; set Looping. ATT_SFX_Small | **loop** (1 s) | `/Game/Audio/SFX/SFX_TapeFlutter` |
| `SFX/SFX_TapePeel.wav` | A rude raspberry 'pbbbt' and a rip, then a little 'fwip' as the strips go out | `PlayKitSound("TapePeel")` (Damage/ShipDamageZoneActor.cpp), at the hole when the tape fails. ATT_SFX_Medium | one-shot (1 s) | `/Game/Audio/SFX/SFX_TapePeel` |
| `SFX/SFX_WrenchRatchet.wav` | Ratchet clicks, 8 a second | Slot to add: looping at the target while a fuse or rail job is wrenched; set Looping. ATT_SFX_Small | **loop** (0.5 s) | `/Game/Audio/SFX/SFX_WrenchRatchet` |
| `SFX/SFX_FuseClick.wav` | A fuse snapping home: click-thunk and the hum starting | `PlayKitSound("FuseClick")` (Damage/ShipZoneActors.cpp), at the junction box. ATT_SFX_Small | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_FuseClick` |
| `SFX/SFX_BoxDoorSlam.wav` | A small steel door slammed, a rattle | `PlayKitSound("BoxDoorSlam")` (Damage/ShipZoneActors.cpp), at the junction box. ATT_SFX_Medium | one-shot (0.4 s) | `/Game/Audio/SFX/SFX_BoxDoorSlam` |
| `SFX/SFX_SmackThud.wav` | A palm on a metal box: hollow 'BONK' | `PlayKitSound("SmackThud")` (Damage/ShipZoneActors.cpp), at the box's sparks point, every smack. ATT_SFX_Medium | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_SmackThud` |
| `SFX/SFX_Zap.wav` | 'BZZT-POW' and a cartoon spring 'boing' as you fly back | `PlayKitSound("Zap")` (Damage/ShipZoneActors.cpp), at the box's sparks point. ATT_SFX_Large | one-shot (0.9 s) | `/Game/Audio/SFX/SFX_Zap` |
| `SFX/SFX_BoltClunk.wav` | A bolt run home, one heavy clunk | `PlayKitSound("BoltClunk")` (Damage/ShipZoneActors.cpp), at the rail, three in 3 s. ATT_SFX_Small | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_BoltClunk` |
| `SFX/SFX_StrapTwang.wav` | A strap snapping loose with a twang and a crate hop thump | `PlayKitSound("StrapTwang")` (Damage/ShipZoneActors.cpp), at the tie-down when a rail pops. ATT_SFX_Medium | one-shot (0.6 s) | `/Game/Audio/SFX/SFX_StrapTwang` |
| `SFX/SFX_ExtinguisherSpray.wav` | Pressurised foam 'FSSHHH' with a wet sputter | Slot to add: looping at the extinguisher's `Nozzle` while spraying; set Looping. ATT_SFX_Medium | **loop** (1 s) | `/Game/Audio/SFX/SFX_ExtinguisherSpray` |
| `SFX/SFX_ExtinguisherEmpty.wav` | A weak 'pfft' and a sad wheeze | Slot to add: at the `Nozzle` when an empty extinguisher is triggered. ATT_SFX_Small | one-shot (0.6 s) | `/Game/Audio/SFX/SFX_ExtinguisherEmpty` |
| `SFX/SFX_FireWhoomph.wav` | A fire growing a size: a soft 'WHOOMPH' | Slot to add: at the zone's `Fire` socket at each size step. ATT_SFX_Medium | one-shot (0.8 s) | `/Game/Audio/SFX/SFX_FireWhoomph` |
| `SFX/SFX_SteamHiss.wav` | A fire going out: a sizzle into a long 'tssss' | Slot to add: at the zone's `Fire` socket when it is put out. ATT_SFX_Medium | one-shot (1.2 s) | `/Game/Audio/SFX/SFX_SteamHiss` |
| `SFX/SFX_FoamSplat.wav` | Foam hitting someone: a wet 'splut' and bubble blips (Should) | Slot to add: on the person hit (with T_UI_FoamSplat on their screen). ATT_SFX_Small | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_FoamSplat` |
| `SFX/SFX_LostOverboard.wav` | A rising slide-whistle 'fwooop' and a tiny distant 'plink' (Should) | Slot to add: at the hole when a body or prop goes out. ATT_SFX_Medium | one-shot (0.8 s) | `/Game/Audio/SFX/SFX_LostOverboard` |
| `SFX/SFX_DoorWheel.wav` | The inner door's wheel: three ratchety turns, a squeal, a clack at the end | Slot to add: at the door's `Wheel_Hold` / `Wheel_Room` during the 2 s seal or unseal. ATT_SFX_Medium | one-shot (2 s) | `/Game/Audio/SFX/SFX_DoorWheel` |
| `SFX/SFX_DoorSeal.wav` | The door sealing: a heavy clunk and a rubber 'squeak-thup' | Slot to add: at the door when sealed. ATT_SFX_Medium | one-shot (0.5 s) | `/Game/Audio/SFX/SFX_DoorSeal` |
| `SFX/SFX_DoorSwing.wav` | A heavy door swinging on its hinges: a low creak and a soft stop | Slot to add: at the door's `Hinge` when the leaf opens or shuts. ATT_SFX_Medium | one-shot (0.8 s) | `/Game/Audio/SFX/SFX_DoorSwing` |
| `SFX/SFX_AirlockBuzz.wav` | A refused CYCLE: a low two-pulse 'bzz-bzz', grumpier than the launch key | Slot to add: at the pressed CYCLE panel on every refusal. ATT_SFX_Small | one-shot (0.6 s) | `/Game/Audio/SFX/SFX_AirlockBuzz` |
| `SFX/SFX_CycleOut.wav` | Depressurising: pump chugs under a hiss that rises then thins to silence, a last frost 'tink' | Slot to add: at the room's `Interior` socket for the 5 s cycle out. ATT_SFX_Large (the hold hears it) | one-shot (5 s) | `/Game/Audio/SFX/SFX_CycleOut` |
| `SFX/SFX_CycleIn.wav` | Repressurising: air rushing in, rising in pitch, a cheery 'ding' (E6) | Slot to add: at `Interior` for the 5 s cycle in. ATT_SFX_Large | one-shot (5 s) | `/Game/Audio/SFX/SFX_CycleIn` |
| `SFX/SFX_HatchOpen.wav` | Eight locking dogs clacking in a row, a seal 'thwuck', a long hinge groan | Slot to add: at the hatch frame's `Hinge` when it opens. ATT_SFX_Large | one-shot (1.5 s) | `/Game/Audio/SFX/SFX_HatchOpen` |
| `SFX/SFX_HatchClose.wav` | The hatch swinging shut: a groan, a deep BOOM, the dogs clacking home | Slot to add: at `Hinge` when it shuts. ATT_SFX_Large | one-shot (1.5 s) | `/Game/Audio/SFX/SFX_HatchClose` |
| `SFX/SFX_SuitUp.wav` | A 5 s wiggle into the suit: rustles, a zip, two buckle clicks, the helmet clunk, a seal 'pssht' at 4.6 s | Slot to add: at the locker while suiting up. ATT_SFX_Medium | one-shot (5 s) | `/Game/Audio/SFX/SFX_SuitUp` |
| `SFX/SFX_SuitOff.wav` | The reverse in 3 s: a seal pop, the helmet lifting, a zip, rustles | Slot to add: at the locker while taking the suit off. ATT_SFX_Medium | one-shot (3 s) | `/Game/Audio/SFX/SFX_SuitOff` |
| `SFX/SFX_ClipOn.wav` | A carabiner 'click-clack' and a little spring ring | Slot to add: at the D-ring's `Ring` socket when someone clips on. ATT_SFX_Small | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_ClipOn` |
| `SFX/SFX_ReelRatchet.wav` | The reel cranked: chunky ratchet clicks, 6 a second, lower than the wrench | Slot to add: looping at the reel's `Crank` while cranked and during the auto reel-in; set Looping. ATT_SFX_Small | **loop** (0.5 s) | `/Game/Audio/SFX/SFX_ReelRatchet` |
| `SFX/SFX_ReelPayout.wav` | A free-spooling reel: fast light ticking (Should) | Slot to add: looping at the reel while line pays out, volume with speed; set Looping. ATT_SFX_Small | **loop** (0.5 s) | `/Game/Audio/SFX/SFX_ReelPayout` |
| `SFX/SFX_ReelLever.wav` | The LOCK lever thrown: a detent scrape and a heavy clack | Slot to add: at the reel's `Lever` socket. ATT_SFX_Small | one-shot (0.35 s) | `/Game/Audio/SFX/SFX_ReelLever` |
| `SFX/SFX_SelfReel.wav` | A small winch motor whirring inside the backpack | Slot to add: looping at the backpack while the wearer self-reels; set Looping. ATT_SFX_Small (contact) | **loop** (1 s) | `/Game/Audio/SFX/SFX_SelfReel` |
| `SFX/SFX_RailGrab.wav` | A glove landing on a rail: a padded 'thunk' with a faint ring | Slot to add: on the grabbing character when they catch a rail. ATT_SFX_Small (contact) | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_RailGrab` |
| `SFX/SFX_RailHands.wav` | Hand over hand along a rail: soft pats and a rubbery squeak (Should) | Slot to add: looping on the character while moving on a rail; set Looping. ATT_SFX_Small (contact) | **loop** (0.6 s) | `/Game/Audio/SFX/SFX_RailHands` |
| `SFX/SFX_PuffJet_01.wav` | A suit puff: a short 'pfft' of gas, variant 1 of 3 | Slot to add: at the backpack's `Puff` socket on every puff and push-off (random variant). ATT_SFX_Small | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_PuffJet_01` |
| `SFX/SFX_PuffJet_02.wav` | A suit puff, variant 2 of 3 | as above | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_PuffJet_02` |
| `SFX/SFX_PuffJet_03.wav` | A suit puff, variant 3 of 3 | as above | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_PuffJet_03` |
| `SFX/SFX_PushOff.wav` | A springy 'thwup' as you shove off a rail | Slot to add: on the character at push-off, with a puff variant. ATT_SFX_Small (contact) | one-shot (0.4 s) | `/Game/Audio/SFX/SFX_PushOff` |
| `SFX/SFX_GripBreak.wav` | Shaken off the rail: a rubbery BWANG, a rattle of suit gear, a comic slide whistle down | Slot to add: on the character at a grip break. ATT_SFX_Medium | one-shot (0.9 s) | `/Game/Audio/SFX/SFX_GripBreak` |
| `SFX/SFX_TetherTwang.wav` | The end of the line: a big elastic 'twoing' with a yo-yo wobble | Slot to add: on the character when the tether stops them. ATT_SFX_Medium | one-shot (0.7 s) | `/Game/Audio/SFX/SFX_TetherTwang` |
| `SFX/SFX_HullBump.wav` | A soft rubbery 'bonk' of a suit against the hull | Slot to add: on the character when they bump the hull. ATT_SFX_Small (contact) | one-shot (0.4 s) | `/Game/Audio/SFX/SFX_HullBump` |
| `SFX/SFX_SuitBreath.wav` | Calm breathing in a helmet: a slow in and out with a little valve tick, filtered, no voice | Slot to add: 2D on the wearer only while outside; set Looping. No attenuation | **loop** (4 s) | `/Game/Audio/SFX/SFX_SuitBreath` |
| `SFX/SFX_RadioCrackle_01.wav` | A radio squelch 'kssht', variant 1 of 3 (Could) | Slot to add: on voice chat start and end while suited. 2D | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_RadioCrackle_01` |
| `SFX/SFX_RadioCrackle_02.wav` | A radio squelch, variant 2 of 3 (Could) | as above | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_RadioCrackle_02` |
| `SFX/SFX_RadioCrackle_03.wav` | A radio squelch, variant 3 of 3 (Could) | as above | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_RadioCrackle_03` |
| `SFX/SFX_CrewOutBlip.wav` | One soft vibraphone note (C6) as CREW OUT lights (Should) | Slot to add: at the console's `CrewBar` socket when the lamp turns on. ATT_SFX_Small | one-shot (0.5 s) | `/Game/Audio/SFX/SFX_CrewOutBlip` |
| `SFX/SFX_AdriftBuzzer.wav` | A rasping, cheery two-tone buzzer, 1 s cycle, in step with the ADRIFT lamp | `SFX_AdriftBuzzer` (EVA C++, Source/ToTheMoon/EVA): looping at the console's `CrewBar` while anyone is adrift; set Looping. ATT_SFX_Medium | **loop** (1 s) | `/Game/Audio/SFX/SFX_AdriftBuzzer` |
| `SFX/SFX_MalletClang_01.wav` | The mallet on the hull: a wooden knock into a big ringing 'CLANG', variant 1 of 3 | Slot to add: at the mallet's `Face` on each hit (random variant). ATT_SFX_Medium (contact for the swinger) | one-shot (0.6 s) | `/Game/Audio/SFX/SFX_MalletClang_01` |
| `SFX/SFX_MalletClang_02.wav` | The mallet, variant 2 of 3 | as above | one-shot (0.6 s) | `/Game/Audio/SFX/SFX_MalletClang_02` |
| `SFX/SFX_MalletClang_03.wav` | The mallet, variant 3 of 3 | as above | one-shot (0.6 s) | `/Game/Audio/SFX/SFX_MalletClang_03` |
| `SFX/SFX_PlateSnap.wav` | The hull plate snapping flush: a deep magnetic 'THUNK' | Slot to add: at `PlateSeat_Out` when the plate snaps. ATT_SFX_Medium | one-shot (0.4 s) | `/Game/Audio/SFX/SFX_PlateSnap` |
| `SFX/SFX_MagClamps.wav` | Four magnet clamps biting one after another, 'clack-clack-clack-clack' | Slot to add: at the plate when solo mode holds it (2 s). ATT_SFX_Small | one-shot (0.6 s) | `/Game/Audio/SFX/SFX_MagClamps` |
| `SFX/SFX_PlateBlownOff.wav` | A hiss burst and a 'ploink' as the draft throws the plate off a holed zone | Slot to add: at the plate when it fails to seat. ATT_SFX_Medium | one-shot (0.8 s) | `/Game/Audio/SFX/SFX_PlateBlownOff` |
| `SFX/SFX_RivetGun.wav` | A rivet: a battery motor whine 'nnnng', a rattling 'brrrt', a final 'POP' at 1.22 s | Slot to add: at the gun's `Muzzle` for each 1.5 s rivet. ATT_SFX_Medium (contact for the holder) | one-shot (1.5 s) | `/Game/Audio/SFX/SFX_RivetGun` |
| `SFX/SFX_RivetDone.wav` | The last rivet: a satisfying clank and a cheery 'ding' | Slot to add: at the plate at Fixed. ATT_SFX_Medium | one-shot (0.8 s) | `/Game/Audio/SFX/SFX_RivetDone` |
| `SFX/SFX_Scrape.wav` | A rubber blade dragged over glass: a squeaky 'squeeeak' | Slot to add: at the junk piece's `ScrapePoint` on each stroke. ATT_SFX_Small (contact) | one-shot (0.6 s) | `/Game/Audio/SFX/SFX_Scrape` |
| `SFX/SFX_JunkPeel.wav` | A sticky 'thwip' and a fading tumble 'whup-whup-whup' | Slot to add: at `ScrapePoint` on the third stroke. ATT_SFX_Small | one-shot (0.6 s) | `/Game/Audio/SFX/SFX_JunkPeel` |
| `SFX/SFX_PryCreak.wav` | Metal groaning while bent back: a slow creak with pitch bends (two per loop) | Slot to add: looping at the pried part while pried; set Looping. ATT_SFX_Medium | **loop** (1 s) | `/Game/Audio/SFX/SFX_PryCreak` |
| `SFX/SFX_LanyardBonk_01.wav` | A dangling tool bonking the hull: a hollow 'tonk', variant 1 of 2 | Slot to add: at the tool when its dangle hits the hull (at most every 0.4 s). ATT_SFX_Small | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_LanyardBonk_01` |
| `SFX/SFX_LanyardBonk_02.wav` | A dangling tool, variant 2 of 2 | as above | one-shot (0.3 s) | `/Game/Audio/SFX/SFX_LanyardBonk_02` |
| `SFX/SFX_CockpitDoorSlide.wav` | The cockpit door sliding open or shut in 0.6 s: a latch 'pssh', a roller rumble, a soft rubber stop | Slot to add: at the door leaf (SM_CockpitDoor_Leaf) each time it slides. ATT_SFX_Medium | one-shot (0.6 s) | `/Game/Audio/SFX/SFX_CockpitDoorSlide` |
| `SFX/SFX_CockpitDoorKnock.wav` | Three hollow knuckle raps on the cockpit door, 'tok-tok-tok' | Slot to add: at the leaf's `Knock` socket when a passenger knocks on the shut door. ATT_SFX_Small | one-shot (0.6 s) | `/Game/Audio/SFX/SFX_CockpitDoorKnock` |
| `SFX/SFX_HullCamChannel.wav` | The hull-camera selector turning one detent: a short rotary 'clunk' | Slot to add: at the console's HullCamSelector socket each time the channel changes (AUTO, 1-4). ATT_SFX_Small | one-shot (0.12 s) | `/Game/Audio/SFX/SFX_HullCamChannel` |
| `SFX/SFX_HullCamOn.wav` | The Hull-O-Vision monitor warming up: a relay tick and a rising tube hum | Slot to add: at SM_FlightDeck_HullCamMonitor's Screen socket when it powers on (PowerOn 0 -> 1). ATT_SFX_Small | one-shot (0.4 s) | `/Game/Audio/SFX/SFX_HullCamOn` |
| `SFX/SFX_TugHonk.wav` | The Gopher Recovery Tug's horn: a cheery, wheezy, slightly off-key tugboat double honk 'HONK-HONNNK' | `UOutsideStateComponent::TugHonkSound` (EVA C++, loads `/Game/Audio/SFX/SFX_TugHonk`, falls back to SFX_DeliveryBuzzer); PlaySound2D on every client, no attenuation | one-shot (1.2 s) | `/Game/Audio/SFX/SFX_TugHonk` |
| `SFX/SFX_DockBeep.wav` | The BEEP-O-MATIC parking beeper: one bright round 'bip' (also the lever's step and the ON CENTRE tick) | `ADockingStation::BeepSound` (/Game/Audio/SFX/SFX_DockBeep): at the station's `Beeper` socket, repeated faster as the range closes. ATT_SFX_Medium | one-shot (0.16 s) | `/Game/Audio/SFX/SFX_DockBeep` |
| `SFX/SFX_DockChime.wav` | A clean latch: the airline's rising vibraphone 'ding-ding-DING' | `ADockingStation::HandOffChime` (/Game/Audio/SFX/SFX_DockChime): at the station's `Screen` socket. ATT_SFX_Medium | one-shot (1 s) | `/Game/Audio/SFX/SFX_DockChime` |
| `SFX/SFX_DockWaveOff.wav` | The depot's wave-off klaxon: two falling reedy horn blasts, 'BWAAH-bwaah' | `ADockingStation::WaveOffBuzzer` (/Game/Audio/SFX/SFX_DockWaveOff): at the station's `Beeper` socket. ATT_SFX_Medium | one-shot (1.1 s) | `/Game/Audio/SFX/SFX_DockWaveOff` |
| `SFX/SFX_DockBonk.wav` | A bump on the collar: a hollow cartoon 'BONK', a rubber squeak and a little crunch | `ADockingStation::BumpSound` (/Game/Audio/SFX/SFX_DockBonk): PlaySound2D on every machine for a bump or hard dock, no attenuation | one-shot (0.6 s) | `/Game/Audio/SFX/SFX_DockBonk` |
| `SFX/SFX_EngineCough.wav` | The sick engine cuts out: a stumbling 'putt-putt-pff', a wheezy 'ka-HUFF', then a cartoon backfire BANG and rattles | F7a sputter start (/Game/Audio/SFX/SFX_EngineCough): PlaySound2D on every machine when a sputter begins (the whole ship coughs), no attenuation | one-shot (0.9 s) | `/Game/Audio/SFX/SFX_EngineCough` |
| `SFX/SFX_EngineCatch.wav` | The engine catches again: a soft 'pff' and a putter that speeds up and settles | F7a sputter end (/Game/Audio/SFX/SFX_EngineCatch): PlaySound2D on every machine when the sputter ends, no attenuation | one-shot (0.9 s) | `/Game/Audio/SFX/SFX_EngineCatch` |
| `SFX/SFX_ThrusterRelight.wav` | A mended pod lights again: a deep ignition 'THOOMP' with a crack and a rising whoosh that settles and fades | F7a pod fixed (/Game/Audio/SFX/SFX_ThrusterRelight): at the mended pod's Exhaust socket (a bang from that side). ATT_SFX_Large | one-shot (1.1 s) | `/Game/Audio/SFX/SFX_ThrusterRelight` |

## Setup suggestions

- **Attenuation.** A Sound Wave with no attenuation plays at full volume everywhere, even through
  `PlaySoundAtLocation`. Make three Sound Attenuation assets and set them on the waves (or cues):
  - `/Game/Audio/ATT_SFX_Small`: inner radius 150 cm, falloff 1500 cm (clicks, buttons, clip, key, latch, crate bump, FizzPour, FizzServe, ScopePing, ScopeStatic;
    F5: BoxSparks, PlugWhistle, CorkWhistle, MagnetClack, WeldCrackle_01-04, TapeRip_01-03, TapeFlutter, WrenchRatchet, FuseClick, BoltClunk, ExtinguisherEmpty, FoamSplat;
    F6: AirlockBuzz, ClipOn, ReelRatchet, ReelPayout, ReelLever, SelfReel, RailGrab, RailHands, PuffJet_01-03, PushOff, HullBump, CrewOutBlip;
    F6b: MagClamps, Scrape, JunkPeel, LanyardBonk_01-02; ship layout: CockpitDoorKnock).
  - `/Game/Audio/ATT_SFX_Medium`: inner radius 300 cm, falloff 3000 cm (crate dents, pump sounds, buzzers, door, JunkSplat, RockCaution;
    F5: LeakHiss, FireCrackle, CorkThwump, CorkPop, PlateClunk, PlatePopClang, WeldBuzz, CableYank, TapePeel, BoxDoorSlam, SmackThud, StrapTwang, ExtinguisherSpray, FireWhoomph, SteamHiss, LostOverboard;
    F6: DoorWheel, DoorSeal, DoorSwing, SuitUp, SuitOff, GripBreak, TetherTwang, AdriftBuzzer; F7: DockBeep, DockChime, DockWaveOff;
    F6b: MalletClang_01-03, PlateSnap, PlateBlownOff, RivetGun, RivetDone, PryCreak; ship layout: CockpitDoorSlide).
    PumpThrum: same, so the crew hears the pump across the refuel pad but not from inside the far end of the ship.
  - `/Game/Audio/ATT_SFX_Large`: inner radius 1000 cm, falloff 8000 cm (ClampClunk, HoseRip, RockKlaxon, the four rock hits, RockWhoosh; F5: LeakBurst, WeldDone, Zap;
    F6: CycleOut, CycleIn, HatchOpen, HatchClose; F7a: ThrusterRelight).
  - No attenuation (2D): StampSlam (UI, PlaySound2D), PAChime, LaunchRumble and DraftWind (ship-wide beds);
    F6: SuitBreath (the wearer only), RadioCrackle_01-03; F6c: TugHonk (PlaySound2D); F7: DockBonk (PlaySound2D);
    F7a: EngineCough, EngineCatch (PlaySound2D: the whole ship coughs).
- **Variation.** Crate dents repeat a lot in a pile-up: wrap SFX_CrateDent / SFX_CrateDentFragile / SFX_CrateBump in
  Sound Cues (`SC_CrateDent` etc.) with a Modulator node (pitch 0.9-1.1, volume 0.85-1.0) and assign the cue
  to DamageSound instead of the wave. Add a Sound Concurrency of max 4 (stop quietest) so a toppled stack
  doesn't stack 20 crunches.
- **Loops.** The loops have no fade at either end (a fade would dip on every repeat); the start sample sits on
  a zero crossing so `Play()` doesn't click. For softer starts/stops the code could use `FadeIn`/`FadeOut`.
- **Volume.** Every file peaks at -3 dBFS, so the sustained ones are much louder than the clicks. Start the
  Sound Wave Volume at: DeliveryBuzzer and LaunchKeyBuzzer 0.35 (dense saturated buzz), PumpThrum 0.5,
  LaunchRumble 0.6, DraftWind 0.5, PAChime 0.7, ScopePing 0.4, ScopeStatic 0.5, RockCaution 0.5;
  F5: LeakHiss 0.5, FireCrackle 0.6 (times the fire's size), BoxSparks 0.5, PlugWhistle 0.3, CorkWhistle 0.3, WeldBuzz 0.45,
  WeldCrackle 0.6, TapeRip 0.6, TapeFlutter 0.4, WrenchRatchet 0.3, ExtinguisherSpray 0.5, SteamHiss 0.7;
  F6: CycleOut and CycleIn 0.7, ReelRatchet 0.4, ReelPayout 0.3, SelfReel 0.4, RailHands 0.3, SuitBreath 0.25, AdriftBuzzer 0.4;
  F6b: RivetGun 0.6, Scrape 0.5, PryCreak 0.5, LanyardBonk 0.6; F6c: TugHonk 0.6 (dense saturated reeds, heard 2D);
  F7: DockBeep 0.4 (it repeats), DockWaveOff 0.6; F7a: EngineCough 0.8, EngineCatch 0.6 (they repeat every 4-14 s), ThrusterRelight 0.9;
  everything else 1.0.
  Then mix by ear in PIE: the klaxon and the heavy hit are the loudest, the ping and the static the quietest; in F5 the
  zap, the weld clank (WeldDone) and LeakBurst are the loudest, the whistles and the ratchet the quietest.
- **Variants.** WeldCrackle_01-04 and TapeRip_01-03: pick one at random each time, or wrap them in a Sound Cue
  (`SC_WeldCrackle`, `SC_TapeRip`) with a Random node and a Modulator (pitch 0.92-1.08).
- **Outside (F6, Docs/Art/EVA_Brief.md "Sounds").** While the local player is past the hatch, world sounds go through
  a low-pass (about 800 Hz) at -12 dB, except contact sounds (marked contact above: their tool, rail, suit, the hull under
  their hands), which play at full level through a softer low-pass (about 3 kHz). Two Sound Classes (`SFX_World`,
  `SFX_Contact`) and a Sound Mix pushed while outside do it. PuffJet_01-03 and RadioCrackle_01-03 are random variants.
  F6b: MalletClang_01-03 and LanyardBonk_01-02 are random variants too (`SC_MalletClang`, `SC_LanyardBonk`).
- **Sound Class.** Put all of them in an `SFX` Sound Class (and later a Sound Mix) so a volume slider can reach them.
- **PA lines (F5, Docs/ShipFlightDamage_Plan.md F5.11).** Until Gibby's voice is decided (ArtStyle open question 14),
  each plays SFX_PAChime, then shows the line as a subtitle:
  - First leak: "Folks, that whistling is just the ship saying hello to space. Please keep your hats, and yourselves, away from it."
  - First fire: "Gopher Spacelines reminds you that smoking is not permitted in the cabin. That includes the cabin."
  - First weld: "And that's a genuine Gopher Spacelines Temporary Repair. Warranty void if hit."
  - A bag plugs a hole: "Our thanks to the passenger who has kindly volunteered their luggage."
