# Crew Animation Plan: sitting, spacewalk floating and cabin zero-g (stages A1-A5)

**Owner:** game-designer (this spec), gameplay-coder (the anim instance C++ and the replicated bits in section 5),
physics-netcode (the cabin zero-g movement in section 7, mesh tumble limits), art-director (the motion style, section 3),
pipeline-artist (the animation clips), editor-operator (AnimBlueprints, Control Rig wiring, the 2-player test).
**Status:** spec written 18 Dec 2026 (Claude, while Jake was away; Jake asked to "keep in mind" the animations, low
priority). Not built.
**Depends on:** F1 seats (`APilotSeat`, `ACopilotSeat`), F6a EVA movement (`EVA_Rail`, `EVA_Float`, brace, reel), the
scripted roll gravity (as built). Cabin zero-g needs the gravity flicker event (`Docs/Vision.md` event 4), which has no
movement yet: section 7 specifies the minimum.
**Read with:** `Docs/EVA_Plan.md` ("Moving outside", "Felt motion"), `Docs/ShipFlightDamage_Plan.md` section 1,
`Docs/ArtStyle.md` ("Crew characters: simple aliens"), `Docs/Mechanics.md` (EVA and flying entries).

All timings are PLACEHOLDERS for playtest unless marked otherwise.

## 1. What we have today

- **The pawn** (`AToTheMoonCharacter`): the UE 5.8 First Person template setup. A third-person body (`GetMesh()`, the
  Manny mannequin, seen by everyone else) and first-person arms (`FirstPersonMesh`, seen only by the owner, attached to
  the body). The camera is attached to the arms' `head` bone. The template's Unarmed set is in the project
  (`ABP_Unarmed`, `BS_Idle_Walk_Run`, walk, jog, jump, fall, land) and `ABP_FP_Copy` for the arms.
- **Seats:** the seated player is teleported to the seat with movement mode None and the body yaw locked. The pilot's
  camera moves to the seat's `PilotEye` and the **first-person arms are hidden** while seated. Other players see the
  standing idle pose floating in the seat.
- **EVA:** `EVA_Rail` and `EVA_Float` custom movement modes. The rail has a placeholder "hand over hand" arm loop and a
  camera bob. Floating has no pose: the standing idle drifts through space.
- **Cabin zero-g:** not built. The scripted roll exists (cabin gravity turns round the nose; players fall round the cabin).
- **Crew art:** the alien crew mesh is not made yet (`Docs/ArtStyle.md`: one body base, about 3 heads tall, big hands
  and heads). Passengers use the tinted mannequin.

## 2. Design calls (Claude, 18 Dec 2026, while Jake was away; change any)

1. **One skeleton for everyone.** Crew aliens and human passengers are skinned to the UE5 mannequin skeleton
   (`SK_Mannequin`), with the alien proportions handled by bone translation retargeting (the skeleton's per-bone
   "Skeleton" / "Animation Scaled" modes). Every clip in this plan then works on crew and passengers, and the template's
   locomotion keeps working. No IK Retargeter pass per clip.
2. **Author on the body, the arms copy it.** All clips are made for the third-person body. The first-person arms copy
   the body's pose (`ABP_FP_Copy`), so the owner sees their own hands do the same thing. One clip set, two views.
3. **The camera never tumbles.** A floating body may spin for others to see, but the owner's view stays level with
   their look direction. Because the camera rides the arms' `head` bone, any whole-body rotation (tumble, float lean)
   is applied in the body's AnimBP **after** the pose the arms copy, or the arms' AnimBP strips it from the pelvis.
   This is a hard rule (motion sickness and aiming). The first check of stage A3.
4. **Show the pilot's hands on the yoke.** Seated pilots see their own arms again: both hands IK'd to the yoke's grips,
   moving with the yoke input. Feeling your hands fly the ship is worth more than any other clip here.
5. **Animation is driven only by state that is already replicated** (seat state, movement mode, EVA flags, nav render
   state), plus two small additions in section 5. No montage RPCs for loops; one-shots fire from replicated serials so
   late joiners don't replay them.
6. **Procedural where it can be.** Floating is mostly a few keyed poses plus springs (limbs lag behind velocity changes,
   the body leans into a push). Seat jolts come from the felt push. This keeps the clip count low and reacts to real
   physics instead of canned shakes.
7. **Style:** 1960s TV cartoon timing for everything on the ground and in seats: pose to pose, quick moves, short
   holds, a bit of overshoot, 1.3x exaggeration (`Docs/ArtStyle.md` proportions). Floating is the contrast: slow,
   smooth and dreamy, until something goes wrong and it turns into a flail.

## 3. The clips

**Priority:** Must = needed for the stage to ship. Should = in the stage if time allows. Could = later.
**Loop** clips loop; **one-shot** clips play once (montage or state transition).

### 3.1 Sitting (stage A1)

| Clip | Type | Length | Priority | Notes |
| --- | --- | --- | --- | --- |
| `Seat_Pilot_Idle` | loop | 4 s | Must | Back against the seat, both hands on the yoke. Hands are IK'd to the yoke grip sockets (`Grip_L`, `Grip_R` on the yoke mesh) with two-bone IK, so the yoke's own movement moves the arms. |
| `Seat_Copilot_Idle` | loop | 4 s | Must | Hands on the armrests, one foot tapping. |
| `Seat_Generic_Idle` | loop | 4 s | Must | Any other seat (passenger seats if crew sit in them, the pillbox gun seat later; passengers reuse it). |
| `AO_Seated` | aim offset | - | Must | Head, neck and upper spine follow the look: yaw +-100 degrees, pitch +-60 (the seat's look clamp). Others see where the pilot is looking. |
| `Seat_Sit` / `Seat_Stand` | one-shot | 0.5 s / 0.4 s | Should | Turn and drop into the seat; push up and step out. Must fallback: a 0.25 s blend into or out of the idle. |
| `Seat_Throttle_Reach` | layered | 0.3 s in, hold | Should | The pilot's right hand leaves the yoke for the throttle lever while the throttle input changes, back 1.5 s after it stops (IK to the lever's knob). |
| `Seat_Press_Reach` | additive one-shot | 0.4 s | Should | Copilot (and pilot) reach toward the pressed control: AUTO, the radar knob. IK target = the control's location. |
| `Seat_Jolt` lean | additive blend space | - | Must | Body leans away from the felt push (fore/aft, left/right, up to 15 degrees at the hard-manoeuvre threshold) with a spring (0.4 s settle). Kicks and the launch shake give a short head snap. |
| `Seat_Belted_Idle` | loop | 4 s | Could | Passengers' belted variant (hands on the lap belt). |

### 3.2 Spacewalk (stage A2 and A3)

| Clip | Type | Length | Priority | Notes |
| --- | --- | --- | --- | --- |
| `Eva_Rail_Climb_Fwd` / `_Bwd` | loop | 1.2 s | Must | Hand over hand along the rail; play rate follows the rail speed (150 cm/s = 1.0). Hands IK'd to the rail line. Replaces the placeholder arm loop. |
| `Eva_Rail_Idle` | loop | 3 s | Must | One hand on the rail, the body trailing and turning slowly, legs drifting. |
| `Eva_Rail_Lean` | additive blend space | - | Must | A/D lean, up to 30 degrees off the rail. |
| `Eva_Brace` | loop | 2 s | Must | Both hands on the rail, knees tucked to the hull, head down. Readable from the cockpit monitor: "they're braced". |
| `Eva_Rail_Grab` | one-shot | 0.3 s | Must | Catching a rail from a float: reach, grab, swing in. |
| `Eva_Rail_PushOff` | one-shot | 0.3 s | Should | Crouch and push away (Jump on the rail). |
| `Eva_Float_Idle` | loop | 5 s | Must | The starfish drift: arms and legs out and slowly swaying, slow and calm. Springs add limb lag from velocity changes. |
| `Eva_Float_Puff` | additive one-shot | 0.4 s | Must | A suit puff: the body bends against the push, legs trail. Fires from the puff serial (section 5). |
| `Eva_Float_Flail` | loop | 1 s | Must | Thrown off the rail (grip break) or the tether's yank: windmilling arms, cycling legs. Plays for 1.5 s after a throw, then blends back to `Eva_Float_Idle`. |
| `Eva_Float_Reel` | loop | 1 s | Must | Pulling yourself in along the tether hand over hand (self-reel held). |
| `Eva_Tether_Yank` | additive one-shot | 0.3 s | Should | Hitting the end of the tether: a whip through the body. |
| `Eva_Hull_Bump` | additive one-shot | 0.3 s | Should | The soft hull bounce: hands out, a little "oof". |
| `Eva_Hatch_Out` / `_In` | one-shot | 0.5 s | Should | Crossing the open hatch: legs lift, arms out (out); legs swing down to the floor (in). Must fallback: a 0.3 s blend. |
| `Eva_Rail_ToolUse_*` | layered (right arm) | per tool | Should | Tool use on a rail with one hand: the inside tool clips on the right arm from `spine_03` up, the left hand stays on the rail. |
| Tumble | procedural | - | Must | See section 4.3. |

### 3.3 Cabin zero-g (stage A4)

Reuses the float set, plus:

| Clip | Type | Length | Priority | Notes |
| --- | --- | --- | --- | --- |
| `ZeroG_Surprise` | one-shot | 1.2 s | Must | The first moment gravity cuts: feet leave the floor, arms shoot up, a big "whoa" take (cartoon timing here on purpose). Then `Eva_Float_Idle`. |
| `ZeroG_Handhold_Idle` | loop | 3 s | Must | One hand on a seat back, rack edge or handrail, the body trailing. Same rig as `Eva_Rail_Idle`, different hand target. |
| `ZeroG_PushOff` | one-shot | 0.3 s | Must | Pushing off a wall, the floor or the ceiling (reuse `Eva_Rail_PushOff` with feet planted). |
| `ZeroG_Carry` | layered | - | Should | Hugging a carried crate while floating (the carry pose on the arms). |
| `ZeroG_Drop_Land` | one-shot | 0.6 s | Must | Gravity comes back: a short fall, then a hard landing stumble (from 2 m or more: hands to knees). Shorter drops use the template land. |
| `ZeroG_Grab_Passenger` | layered | - | Could | Towing a floating passenger back to a seat by the ankle (`Docs/Vision.md`: "they float off and have to be towed back"). |

The scripted full roll needs no new clips: players fall round the cabin in the template fall loop; the body is already
aligned to the turned gravity by the movement component.

### 3.4 Not in this plan (the backlog, for later)

Noted so nobody forgets them; each needs its own small spec: carrying a crate (two-handed hug), throwing, the Use press,
carrying a passenger over the shoulder, leading one by the hand, the human cork in a hole (F5c), the zap (antennae
stand on end, waits for the head rig), the extinguisher spray, the pillbox gunner's swing, emotes, face expressions.

## 4. How the AnimBlueprints work

### 4.1 The pose state

A native anim instance base `UTTMCrewAnimInstance` (gameplay-coder, `Source/ToTheMoon/Animation/`) gathers the state
on the game thread and exposes it to a thread-safe update. `ABP_Crew` (body) derives from it. Top-level state:

`ECrewAnimPose`: `Ground` (template locomotion), `SeatPilot`, `SeatCopilot`, `SeatOther`, `EvaRail`, `EvaBrace`,
`EvaFloat`, `CabinFloat`, `CabinHandhold`, `Cork` (F5c, later).

| Value | From (already replicated unless marked) |
| --- | --- |
| Seated and which seat | `FPilotSeatNetState::Pawn` on the pilot and copilot seats (a `GetSeatFor(Pawn)` helper) |
| Rail, brace, float | `ACharacter`'s replicated movement mode and custom mode, `ReplicatedEvaRailIndex`, `ReplicatedEvaFlags` |
| Reeling | `IsSelfReeling()` (replicated to other players) |
| Yoke and throttle | `UShipNavComponent` render state (`GetYoke`, `GetThrottleLever`) |
| Felt push | `UShipNavComponent::GetRenderFeltSample` (every machine computes it) |
| Look pitch | `GetBaseAimRotation` (the engine's `RemoteViewPitch`) |
| Look yaw while seated | **new**: section 5 |
| Puff, throw and yank one-shots | **new**: section 5 |
| Gravity off in the cabin | **new**: section 7 (the cabin float mode) |

### 4.2 Layers

1. Base: the state machine on `ECrewAnimPose` (template locomotion for `Ground`).
2. Aim offset: `AO_Seated` in seats, the template's look in `Ground`, none while floating.
3. Additives: seat jolt lean, puff, bump, yank.
4. Layered arm: tool use on a rail, carrying in zero-g, the throttle reach.
5. IK (Control Rig `CR_Crew_HandIK`): hands to the yoke grips, the throttle knob, the rail line, a handhold.
6. Body-only: the float tumble (4.3). The arms' AnimBP does not take this layer (design call 3).

### 4.3 Float tumble and lean (every machine, cosmetic)

- While floating (outside or in the cabin) the body mesh may rotate round the capsule centre. A throw (grip break, a
  hard kick, the tether yank) gives it a spin from the push: up to 180 degrees/s, damped over 3 s. Holding a move key
  or puffing rights it toward the look direction over 1.5 s. Idle floating drifts toward a gentle 15 degree lean along
  the velocity.
- The spin is cosmetic and **not replicated**: each machine starts it from the same replicated one-shot serial with the
  same push, so the spins look alike without being identical. The capsule, the collision and the camera never rotate.
- physics-netcode confirms the movement component never reads the mesh rotation in `EVA_Float` (the capsule stays
  upright for the sweep).

## 5. Small replication additions (gameplay-coder)

1. **Seated look yaw:** the seated body's yaw is locked, so others can't see the head turn. Add
   `uint8 ReplicatedSeatedLookYaw` (quantized, `COND_SkipOwner`) on the character, set by the server from the control
   rotation relative to the seat while seated. About 2 bytes per seated player, only when it changes.
2. **One-shot serials:** `uint8 AnimEventSerial` plus `uint8 AnimEventType` (puff, throw, tether yank, hull bump,
   zero-g surprise, hard landing) on the character, `COND_SkipOwner`. The owning client plays its own one-shots
   predicted; others play them on the serial change. A late joiner seeds its serial from the first copy and plays
   nothing. The puff is a per-move flag today (`TTMEvaMoveFlag::Puff`), not a counter other machines can see, so it
   goes through this serial.
3. **Seat lookup:** `APilotSeat::FindSeatFor(const APawn*)` (any side, from the replicated seat state), used by the anim
   instance and the debug line.

All of it is server-owned state; clients only read it. No new RPCs.

## 6. First-person view details

- **Seated pilot:** stop hiding the arms; the arms copy the body, so the hands sit on the yoke and follow it. The
  camera stays at `PilotEye` (the seat's rule wins over the head bone). Check the yoke rim does not fill the view;
  if it does, lower the arms with the first-person scale, not the seat camera.
- **Copilot:** arms shown, on the armrests; the reach plays when they press AUTO or the radar knob.
- **Rail and brace:** you see both gloves on the rail; brace pulls them in close.
- **Floating:** arms drift into view at the edges in the starfish pose; the flail shows windmilling arms (the camera
  stays level).
- **Zero-g surprise:** arms shoot up into view. That alone tells a player gravity is gone.
- The suit's gloves and cuffs take the player's suit colour (already true of the third-person suit).

## 7. Cabin zero-g movement (minimum, physics-netcode)

The animations need a movement mode to read. The minimum, recorded here until the gravity flicker event gets its own spec:

- **`Cabin_Float`** custom mode: the `EVA_Float` simulation with no tether and no felt-push drift, inside the ship.
  Entered on every crew member inside the hull when the server cuts cabin gravity; left when gravity comes back
  (into falling, then landing).
- **Moving:** touching any surface (floor, wall, ceiling, seat), Jump pushes off along the look direction at 250 cm/s.
  Suited crew also have their puffs. Mid-air with nothing in reach you only drift (the comedy). Grab near a seat back,
  the luggage rack edge or a new handrail puts you on a handhold (`CabinHandhold`, like a short rail with no travel).
- **Loose things:** crates, tools and passengers lose gravity too (the passenger float is in `Docs/Vision.md`; that is
  the event's spec, not this one).
- Side: server-authoritative, owner-predicted, like `EVA_Float`. The mode and the handhold go into the saved move.

## 8. Stages

| Stage | What | Who | Size |
| --- | --- | --- | --- |
| **A1. Seats** | `UTTMCrewAnimInstance`, `ABP_Crew` with `Ground` and the three seat poses, `AO_Seated`, the seat jolt lean, the yoke hand IK, the pilot's arms shown, the seated look yaw. On the mannequin. | gameplay-coder, pipeline-artist (clips), editor-operator (ABP, Control Rig, test) | 1 PR |
| **A2. Rail** | Rail climb, idle, lean, brace, grab, push-off; the one-shot serials. Replaces the placeholder arm loop. | gameplay-coder, pipeline-artist, editor-operator | 1 PR |
| **A3. Float** | Float idle, puff, flail, reel, yank, bump, hatch in/out, the tumble, the camera rule check. | gameplay-coder, physics-netcode (tumble limits), pipeline-artist, editor-operator | 1 PR |
| **A4. Cabin zero-g** | `Cabin_Float` and handholds (section 7) and its clips. Lands with the gravity flicker event. | physics-netcode, gameplay-coder, pipeline-artist, editor-operator | with the event |
| **A5. The alien crew body** | Swap the mannequin for the crew mesh on the same skeleton; check every clip on the 3-heads-tall proportions (hands still reach the yoke and rails). | pipeline-artist, art-director, editor-operator | when the crew mesh exists |

**Order and priority:** low priority (Jake). A1 first: the pilot seat is used every run and it is the most-watched
pose (the copilot and passengers see it). A2 and A3 next, after F6 ships, because spacewalks are where players watch
each other. A4 waits for the gravity flicker event. A5 follows the crew character art.

**Smallest version worth playtesting:** A1 with only the pilot idle, the yoke IK and the arms shown.

**How clips get made:** pipeline-artist keys them in Blender on an exported `SK_Mannequin` rig (pose to pose, 30 fps),
imports them headless onto `/Game/Characters/Mannequins/Meshes/SK_Mannequin` under `/Game/Characters/Crew/Anims/`.
editor-operator wires the AnimBlueprints and Control Rig. Placeholder quality is fine for A1-A3; the art-director
reviews the poses against `Docs/ArtStyle.md` before polish.

## 9. Test (editor-operator, then reviewer-qa)

2-player PIE (listen server plus one client, 100 ms emulated lag):

- [ ] Host sits in the pilot seat: the client sees the host seated with hands on the yoke; the yoke and the hands move
  together on both screens; the host's head turns where the host looks.
- [ ] The host sees their own hands on the yoke; the camera is at `PilotEye`, no clipping into the yoke.
- [ ] Hard manoeuvre and the launch shake: both seated players lean away from the push, then settle.
- [ ] Client on a rail outside: hand over hand at walking speed, no foot sliding along the rail; brace reads clearly on
  the pilot's hull camera monitor.
- [ ] Unbraced client thrown off: flail and spin on the host's screen; the client's own view stays level.
- [ ] Self-reel: the reel loop plays on both machines; puffs play their one-shot once each.
- [ ] A late joiner during an EVA sees the right pose at once and no replayed one-shots.
- [ ] (A4) Gravity cut: everyone in the cabin does the surprise take, floats, pushes off walls; gravity back: hard
  landings from high up, normal landings from low.
