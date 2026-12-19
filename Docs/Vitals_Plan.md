# Vitals, Death and Spectating Plan (milestone 5, stage 17)

**Status (19 Dec 2026): spec only, nothing built.** Owner: game-designer. Build spec for stage 17 of
`Docs/MissionFlow_Plan.md`. It comes first in the side gig block because the Saboteur and the Foil (stage 20), the
bomb and the alien (stages 19-20) and the rough-housing tether unhook (stage 18) all need people who can die.
Numbers marked PLACEHOLDER are starting points for economy-designer and playtest. Every design call made while Jake was
away is marked **[Claude, 19 Dec 2026]**; change any.

## Jake's direction (19 Dec 2026)

"Players should be able to die so there should be a vitals system. Like if you run out of air during a space walk, or
freeze/choke outside without a suit. Players that die should be able to spectate the players still alive."

This **drops the old rule "the crew wins or loses together; nothing can lose a crew member for good"** (MissionFlow
section 11, 15 Dec 2026). Death is now part of the chaos. It still never ends the *company*: a death lasts until the
end of the mission, and everyone is back in uniform at the next `MissionStart`.

## Goal and player fantasy

Space is trying to kill you, Gibby's safety budget is not helping, and your friends might be helping it. Vitals turn
the existing outside, blowout and hull systems into real danger, and give the saboteur and smuggler gigs teeth. Dying
should be funny and short, not a punishment: you black out, your friends get a few seconds to save you, and if they
don't you float around as a spectator heckling them until the payout.

## The three vitals [Claude, 19 Dec 2026]

Every crew member has three vitals, owned by the server and shown only to that player (plus a heartbeat sound the
people next to you can hear when you are low).

| Vital | Full | Drains when | Refills when |
| --- | --- | --- | --- |
| **Air** | 100 | Outside without a suit (fast), suit tank in use outside, a vented hold or a room with an unpatched hole (slow) | Back in a pressurised room (fast); suit tank refilled at the suit locker |
| **Warmth** | 100 | Outside without a suit (fast), standing in a vented hold (slow), a few seconds in the depot's freezer cargo (Could) | Inside a pressurised room (steady) |
| **Health** | 100 | Hard hits: the bomb's blast, the alien's bite, a ray gun shot, a crushing crate fall (Could) | Slowly on its own after 10 s without a hit (1 per s PLACEHOLDER) |

**Starting PLACEHOLDER numbers (seconds from full to empty):**

| Situation | Air | Warmth |
| --- | --- | --- |
| Inside, pressurised | refills to full in 5 s | refills to full in 10 s |
| Suited, outside | the suit tank: **4 min**, shown on the wrist strip `AIR 2:41` | no drain (the suit heats) |
| Unsuited, outside, with the passenger bubble hood (blown out by a burst or the lever) | **30 s** (the crew get the economy hood: "Passenger hoods are for passengers.") | 45 s |
| Unsuited, outside, no hood (walked out of an open airlock) | **10 s** | 30 s |
| In a vented hold (rear door open in flight, hold not repressurised) | 60 s | 90 s |
| In a room with an unpatched Holed zone | 3 min (one hole), faster with more | no drain |

- **The suit tank** starts full when you put the suit on and refills to full in 10 s when you hold Use on the suit
  locker while suited ("Top up your air"). It only drains outside. Clipped or adrift makes no difference: running out
  of air on a long spacewalk is the risk Jake named.
- **Cold** is the slower killer: an unsuited person outside chokes before they freeze, unless they have a hood. It
  matters most in the vented hold, where Air and Warmth both drop and the frost on the screen is the warning.
- Vitals never drain outside a running mission, in the crew quarters at the start, or during Payout.

## Blackout, revive, death [Claude, 19 Dec 2026]

1. **Low:** under 30, the vital's icon blinks on the wrist strip, the screen edge frosts (Warmth), narrows and goes
   grey (Air) or flashes red (Health), and a heartbeat plays (others hear it within 3 m).
2. **Blackout:** when Air or Warmth hits 0 you **black out** for **15 s** PLACEHOLDER: you drop what you hold, go limp
   (the rough-housing knock-out body, stage 18), and your screen goes dark with a slow heartbeat. A crewmate can
   **revive** you in that window by getting you to air and warmth: carry or tow you inside a pressurised room, reel you
   in on the life ring or the tether, or **slap a spare air canister on you** (new prop: hold Use 2 s on the blacked-out
   person; one canister refills Air to 50 and Warmth to 50, two canisters in the hold, refilled at Payout). Revived:
   you wake on the spot with that vital at 25 and stand up after 2 s.
3. **Death:** a blackout that runs out, or **Health reaching 0** (no blackout for Health: the bomb is the bomb), kills
   you. You go limp for good. A small cartoon halo pops above the body and a Gibby PA plays ("Gopher Spacelines
   regrets to announce a sudden vacancy in the crew.").
4. **The body** stays where it fell as a heavy grabbable ragdoll prop (like a passenger to carry, 70 kg). Bringing it
   back aboard before Payout halves the death fee ("Body recovered") and is a small, dark, very Gibby job. A body
   outside drifts like an adrift person and the tug fetches it at Arrival like anyone else.

**Not deaths:**
- A knock-out from a thrown object (stage 18) is 1-3 s and never kills.
- Falling inside the ship never hurts.
- Passengers: see "Passengers and NPCs" below.

## Spectating [Claude, 19 Dec 2026]

- A dead player becomes a **spectator** at once. The camera moves to the first living crew member's eyes (or a
  shoulder view, toggle with Jump), Next/Prev (left and right mouse) cycles through the living crew. With nobody alive,
  the camera is the hull camera.
- A small banner: "You are deceased. Gibby is sorry for your loss. Watching: Zib". Dead players keep voice chat and can
  heckle; they never see another player's dossier or wrist card (owner-only stays owner-only).
- Dead players stay dead until the mission ends. A dead player who disconnects and rejoins in the same mission comes
  back as a spectator (the server keeps the dead list keyed by unique net id, the same way the gigs keep assignments),
  so leaving and rejoining is not a free life. A brand-new player joining mid-mission spawns alive in the crew quarters
  as today.
- At `MissionStart` every dead player respawns in the crew quarters in uniform.

## When everyone is dead [Claude, 19 Dec 2026]

The mission can now end early for the first time. When **no crew member is alive** (solo included):
- The phase jumps straight to Payout. Gopher Recovery Tug #7 tows the ship home (the existing TOWED stamp and the
  F3 tow fee, 4,500 PLACEHOLDER), cargo still aboard is delivered Late and Damaged, passengers aboard are delivered
  Furious, and the results get a red **TOTAL LOSS** stamp and a "Crew: 0 of 3 reported for duty" line.
- This never happens because a player *left*: a crew whose last living player drops still follows the old rule
  (the mission never fails just because someone left; the host carries on).

## Money and the results [Claude, 19 Dec 2026, PLACEHOLDERS for economy-designer]

- **Crew death:** "Crew replacement and paperwork" 300 per dead crew member, category Airlock and recovery (renamed
  **Accidents and recovery** when this is built). "Body recovered" halves it.
- **Passenger death:** the fare is refunded and "Passenger compensation" 1,000 is billed. It blocks EXEMPLARY.
- **Results card:** a CREW row ("Crew 2/3 | Zib: ran out of air, 4:12 into the flight") and gag cause lines ("Kit:
  froze solid in the cargo hold. Brave, though.").
- Dying costs the dead player nothing personally, except what their gig says (most gigs need you alive, see
  `Docs/SideGigs_Plan.md`).

## Passengers and NPCs [Claude, 19 Dec 2026; open question 1 for Jake]

Jake's Saboteur gig counts "survivors, which could include NPCs", so NPCs have to be able to die. To keep the
Express Disembarkation gag and the stowaway jettison non-lethal (they are built and tested, and an airline that
spaces stowaways for real is a different joke), passengers and stowaways die **only from the big threats**:
- the smuggled bomb's blast, the loose alien's bites, ray gun shots (Health, same numbers as crew);
- being outside with **no** hood (a crew member carries one out of an open airlock, or the alien cycles one out).

A passenger blown out by a burst or the lever still gets the bubble hood and the float ring and is still fetched alive
by the tug, as built. Passengers have no Warmth or Air drain inside the ship (vented hold included: they wear the good
hoods). A dead passenger is a 70 kg body prop like a dead crew member.

Stowaways count as NPCs for the Saboteur and the Foil.

## What this changes in things already built (knock-on effects)

| Built today | Changes to |
| --- | --- |
| **F6c adrift and the tug:** an adrift crew member is always picked up alive by the tug (beacon 60 s, or 60 m out) | Kept, but the suit tank keeps draining: a spacewalker low on air when they unclip can black out before the tug arrives. The tug collects whatever it finds (alive, blacked out = revived on pickup, or a body). |
| **Stage 11 blowout:** an unsuited crew member blown out gets the bubble helmet and float ring; ring deflates over 45 s, then the tug | Crew get the economy hood: 30 s of Air. The life ring rescue becomes a real race. If nobody reels them in, they black out at 30 s and die at 45 s, so the tug (honk at 45 s, pickup at 55 s) collects a body. Passengers are unchanged. |
| **Crew respawn at the crew quarters** (lift-off shuttle, tug pickup, falling out of the world) | Still used for those cases (a living crew member is moved, not killed). Dead players do not respawn until `MissionStart`. Falling out of the world stays a respawn (it is a level bug, not a death). |
| **"The mission never ends early"** (mission director, soft timers) | Still true for timers and for players leaving. New exception: everyone dead jumps to Payout. |
| **The vented hold after a blowout** (draft until the rear door is shut) | Now drains Air and Warmth for anyone standing in it: shutting the door is urgent. |
| **Holed hull zones (F3, F5)** | Now slowly drain the room's Air: patching is urgent, not just a bill. |
| **Join in flight** | New players spawn alive as today; a dead player who rejoins stays a spectator. |
| **Solo** | One death ends the run with TOTAL LOSS. A 1.25x timer stays; the suit tank and hood times are the same. |

## Server and client split

| Piece | Runs on | Replicated as |
| --- | --- | --- |
| Vitals values, drains, refills, blackout and death | Server | `UCrewVitalsComponent` on the character: the three vitals as bytes **owner-only**; a small `EVitalState` (Fine, Low, BlackedOut, Dead) to everyone (for the heartbeat, the limp body, the halo, the revive prompt) |
| Room pressure (pressurised, vented, holed) | Server (from the airlock, rear door and the built leak state, `UAirLeakComponent` / `FAirLeakZoneNetState`: a hole sealed by a plate, tape, a plug or a human cork doesn't drain Air) | Not new: each machine reads the existing states for the frost and hiss cues |
| Revive (carry inside, canister) | Server | The canister is a normal prop; the revive is the state change |
| Dead list for the mission | Server, keyed by unique net id | `bIsDead` on the player state (everyone) |
| Spectator camera | Owning client only (a spectator pawn or view target on the living crew) | Nothing new |
| All-dead end | Server (mission director) | The phase change, as today |

## Debug (not in Shipping)

`Vitals` (your three values and state), `VitalsSet <Air|Warmth|Health> <0-100> [player]`, `Blackout [player]`, `Kill
[player]`, `Revive [player]`, `VitalsGod` (no drain, for other tests), `SpectateNext`. HUD debug line on the owner:
`Air 64 (-3.3/s, outside no suit) | Warmth 90 | Health 100 | Fine`.

## Tests (2-player PIE, then 3)

- [ ] Suited spacewalk: the wrist strip counts the tank down; top up at the locker; let it run out: blackout 15 s, the
  other player tows you inside in time: revived at 25 Air.
- [ ] Unsuited, step out of an open airlock: blackout at 10 s; the other player slaps a canister on: revived.
- [ ] Nobody helps: death, halo, PA; the dead player spectates the living one and cycles to the hull camera with one
  player left; dead player rejoins: still a spectator.
- [ ] Blowout with one crew member unsuited: hood 30 s, life ring race; again with nobody reeling: the tug collects a
  body; results show the death line and fee.
- [ ] Both players die: jump to Payout, TOWED and TOTAL LOSS stamps; `MissionStart`: both alive in uniform.
- [ ] A passenger ejected by the lever: hood, ring, tug, alive (unchanged).
- [ ] Lag 200 ms: blackout and death timing match on both machines within the ping.

## Owners

- **gameplay-coder:** `UCrewVitalsComponent`, room pressure lookups, drains, blackout, revive, death, the dead list,
  spectating, the all-dead end, results lines, debug.
- **physics-netcode:** the limp body (shared with the stage 18 knock-out ragdoll), the body as a carryable prop, the
  body adrift.
- **economy-designer:** the death, compensation and recovery fees; a check that a death costs about as much as a bad
  late fee so it stings without ruining a run.
- **art-director / pipeline-artist:** wrist strip vitals icons, frost and grey-out screen edges, the halo, the
  economy hood, the spare air canister, PA lines (tone: cheery, corporate, never gory).
- **editor-operator:** canisters in the hold, the tests above.
- **reviewer-qa:** check no vitals values reach other machines, then `Docs/Mechanics.md`.

## Design calls made (19 Dec 2026, Claude while Jake was away; change any)

1. Three vitals: Air, Warmth, Health. Air and Warmth black you out at 0; Health kills at 0.
2. A 15 s blackout before death, with three ways to revive (carry to air, reel or tow in, a spare air canister).
3. Suit tank 4 min, crew economy hood 30 s, no hood 10 s; vented holds and holed rooms drain slowly.
4. Dead players spectate the living crew until the mission ends; rejoining doesn't revive you.
5. Everyone dead ends the mission at once: towed home, TOTAL LOSS.
6. Passengers die only from the gig threats (bomb, alien, ray gun) and from being outside with no hood; the lever, the
   blowout and the tug stay non-lethal for them.
7. Death costs the team a fee (300 crew, 1,000 plus the fare for a passenger), halved for a recovered crew body.
