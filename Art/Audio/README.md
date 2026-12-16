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

## Setup suggestions

- **Attenuation.** A Sound Wave with no attenuation plays at full volume everywhere, even through
  `PlaySoundAtLocation`. Make three Sound Attenuation assets and set them on the waves (or cues):
  - `/Game/Audio/ATT_SFX_Small`: inner radius 150 cm, falloff 1500 cm (clicks, buttons, clip, key, latch, crate bump, FizzPour, FizzServe).
  - `/Game/Audio/ATT_SFX_Medium`: inner radius 300 cm, falloff 3000 cm (crate dents, pump sounds, buzzers, door).
    PumpThrum: same, so the crew hears the pump across the refuel pad but not from inside the far end of the ship.
  - `/Game/Audio/ATT_SFX_Large`: inner radius 1000 cm, falloff 8000 cm (ClampClunk, HoseRip).
  - No attenuation (2D): StampSlam (UI, PlaySound2D), PAChime, LaunchRumble and DraftWind (ship-wide beds).
- **Variation.** Crate dents repeat a lot in a pile-up: wrap SFX_CrateDent / SFX_CrateDentFragile / SFX_CrateBump in
  Sound Cues (`SC_CrateDent` etc.) with a Modulator node (pitch 0.9-1.1, volume 0.85-1.0) and assign the cue
  to DamageSound instead of the wave. Add a Sound Concurrency of max 4 (stop quietest) so a toppled stack
  doesn't stack 20 crunches.
- **Loops.** The loops have no fade at either end (a fade would dip on every repeat); the start sample sits on
  a zero crossing so `Play()` doesn't click. For softer starts/stops the code could use `FadeIn`/`FadeOut`.
- **Volume.** Every file peaks at -3 dBFS, so the sustained ones are much louder than the clicks. Start the
  Sound Wave Volume at: DeliveryBuzzer and LaunchKeyBuzzer 0.35 (dense saturated buzz), PumpThrum 0.5,
  LaunchRumble 0.6, DraftWind 0.5, PAChime 0.7; everything else 1.0. Then mix by ear in PIE.
- **Sound Class.** Put all of them in an `SFX` Sound Class (and later a Sound Mix) so a volume slider can reach them.
