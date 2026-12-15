# Porting the ChoreoRoom fight into UE 5.8

The ChoreoRoom sim (`sim.js`) is the design source. UE's `ABrute` / `ABruteFight` (`Source/Spiderbench/BruteFight.*`) keeps its city layer (rampage, travel between arenas, rounds, armour plates, dividers) and takes over the room's fight rules for the **Fight** state only. Nothing from the city layer is removed.

## Where things map

| Room (JS) | UE today | Port |
|---|---|---|
| Hit timing from each clip's contact frame (`moves.js`) | `HitAt = Dur * 0.45` (a guess) | A static C++ table of {length, contact} per Rhino clip and an `AttackTiming()` that returns wind, hitAt, activeEnd, recoverFrom and dur. The wind-up eases into the coil pose by setting the clip time explicitly (new `UBruteAnim::SetTime`). |
| 0.1 s active window; punch tested from the shoulder | one test at `HitAt` from the body | The test runs every tick from HitAt to ActiveEnd, from the shoulder (fwd 90, up 210), with reach 470. |
| Recovery is punishable (×1.2), stun ×1.6, cocoon ×1.8, guarded ×0.6 | `IsVulnerable()` = Stunned only | `IsRecovering()`, `IsVulnerable()` and a damage multiplier in `Strike()`. |
| Stun resistance (stuns shrink, decays over 40 s) | flat 3.6 s daze | `StunResist`; daze = (1.9 + bonus) × (1 − resist), and each stun adds 0.35 (max 0.75). |
| Attack budget (0.4/s, 0.6/s in phase 2) and a taunt after 3–4 attacks | free cooldowns; Taunt unused in the fight | `Budget`, `String`, `StringMax`; costs punch 0.6, slam 0.8, throw 0.7, charge 1.0, leap 1.2; a perfect dodge drains 0.6. |
| Hitstop (3/7/12 frames by damage) | `Slow()` only for set pieces | `Hitstop(frames)` = global dilation 0.02 for frames/60 real seconds, never longer than 0.25 s. |
| Phase-2 leap quake (15 m ring, 1.35 s hang, shockwave) | LeapWind/Leap/Land used for travel only | A fight leap that reuses those states, aims at Spider-Man, and calls `Shockwave()` on landing with a 15 m telegraph ring. |
| Directional hit reactions (Hit_Head/Hit_Chest by hit height) | Stagger plays one clip | Pick the clip by hit height; shake along the blow; FOV punch on heavy hits. |
| Floor telegraphs (punch arc, slam ring, charge lane, leap ring), red flush before impact | `Warn()` spider-sense only | Flat translucent red decals spawned per attack; the armour flash goes red in the last 0.25 s. |
| Stride-matched locomotion, turn-in-place steps | fixed rates per state | Stride speeds measured offline (the same method as `strideSpeed`) in a table; rate = speed ÷ stride, clamped 0.6–1.6. |
| Foot lock, head look-at, two-hand car grip (two-bone IK) | none | In `FBrutePoseNode::Evaluate_AnyThread` with `AnimationCore::SolveTwoBoneIK`, after the clip pose. |
| Spidey: swing phase sync, zip clip by distance, no back-to-back repeats | SpiderAnimInstance picks | The same rules in `USpiderAnimInstance`. |
| Camera: lead toward Rhino's facing, pull back 22 % on charge/leap | side-on follow | In the fight camera. |

## Order of work
1. **Rules (`BruteFight.cpp` only)**: contact timing, active window, recovery and damage multipliers, stun resistance, budget and taunt, hitstop, phase-2 leap quake, directional reactions. These change how the fight plays, so they go first.
2. **Readability**: the floor telegraphs, red flush, directional shake and FOV punch.
3. **Animation**: stride matching, turn steps, foot lock, look-at, car grip, and Spidey's swing/zip/variant rules.
4. **Camera**: the lead framing and charge pull-back.
5. **Check**: build with UBT, then run the existing autopilot (`AutoPilot`) with `SpiderTelemetry` and compare against the room's batch. The targets are Rhino attacks of about 24–32/min, Rhino helpless 10–20 %, and a solid Spidey winning about 70–90 %. Take one look in the editor.

## Limits
- The C: drive has about 28 GB free. Builds are incremental, and no new content is imported for steps 1–2.
- The room is 2D with height; UE has real collision and streets. Ranges are kept in the same units (cm), but the reach and spacing numbers may need one tuning pass after the telemetry run.

## Status (2026-12-04)
Step 1 (rules) is ported to `BruteFight.cpp` and builds. Ported:
- contact-frame timing with a coil wind-up
- the 0.1 s active window, punch tested from the shoulder
- chained punches
- punishable recovery (×1.2)
- stun resistance
- the attack budget with taunt rest beats
- hitstop scaled by damage
- the phase-2 leap quake
- Hit_Head or Hit_Chest by hit height
- fight cooldowns aligned to the room

A new `SB_FIGHT design` log line reports helpless time and attacks per minute. Backups are in `Saved/BruteFight.before-port.*`.

Autopilot runs (`-BossNow -BossTest -AutoQuit=200`) beat the boss with no crashes at 60 fps. Helpless time was 14–16 %, inside the 10–20 % target. Rhino attacks were **4–6 per minute against the room's 24–32**, and the leap quake never fired. Likely causes still to check:
- The UE autopilot spends long stretches high above him or travelling between arenas, where `Think()` only allows throws.
- Throws chosen from the "Spider-Man is high" branch are not counted.
- The fight clock may include travel time.

Next: log where the time goes (high, far, travelling), then tune.
