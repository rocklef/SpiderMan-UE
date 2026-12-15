# Rhino Room vs. AAA practice: what we got wrong and what to change

Written 2026-12-04, after reading what big studios have published on melee combat, enemy AI, animation and IK.
Each finding points at our code. The fixes are ordered so the room (sim.js / viewer.js) leads and BruteFight.cpp follows,
because sim.js is the design spec the UE fight is tuned from.

## What the studios teach (short)

| Area | Practice | Source |
|---|---|---|
| Attack anatomy | Every attack has three phases: anticipation (telegraph), active (can hit), recovery (punishable). Telegraph length scales with danger; the recovery is the player's reward window. | [Anatomy of an Enemy Attack in Dark Souls 3](https://www.gamedeveloper.com/game-platforms/anatomy-of-an-enemy-attack-in-dark-souls-3), [Enemy attacks and telegraphing](https://gamedeveloper.com/design/enemy-attacks-and-telegraphing), [Boss design: tips from a combat designer](https://gamedeveloper.com/design/opinion-boss-design---tips-from-a-combat-designer) |
| Pacing aggression | Enemies need a token before they may attack (Doom 2016; Insomniac's Spider-Man). Difficulty grows the token pool; a dodge gives enemies a short idle so the fight keeps flowing. | [Cyber-demons: the AI of DOOM](https://www.gamedeveloper.com/design/cyber-demons-the-ai-of-doom-2016-), [Designing AI to do anything a spider can](https://www.gamedeveloper.com/programming/designing-ai-to-do-anything-a-spider-can-in-i-marvel-s-spider-man-i-), [Marvel's Spider-Man AI postmortem (GDC 2019)](https://gdcvault.com/play/1025828/-Marvel-s-Spider-Man) |
| Hit feel | Hitstop: freeze attacker and target for a few frames, longer for stronger hits, with a cap. The victim snaps to its hit pose on the first frame. Reactions may break reality (big poses, launches) to sell power. | [Sakurai on hitstop](https://sourcegaming.info/2015/11/11/thoughts-on-hitstop-sakurais-famitsu-column-vol-490-1/), [God of War devs on combat feel](https://blog.playstation.com/?p=370399), [The secrets of brutality: God of War](https://www.gamedeveloper.com/design/the-secrets-of-brutality-i-god-of-war-i-s-combat-design) |
| Transitions | Crossfading two poses for a fixed time is mushy and costly. Gears of War switches instantly and decays the pose difference (inertialization). | [Inertialization, GDC 2018](https://gdcvault.com/play/1025165/Inertialization-High-Performance-Animation-Transitions), [Bollo, SIGGRAPH 2017](https://history.siggraph.org/wp-content/uploads/2022/09/2017-Talks-Bollo_High-Performance-Animation-in-Gears-of-War-4.pdf), [Dead blending](https://theorangeduck.com/page/dead-blending) |
| Responsiveness | Motion matching picks clips by how well they match the desired future trajectory; responsiveness is an explicit cost term. | [Motion Matching, GDC 2016](https://www.gdcvault.com/play/1022985/Motion-Matching-and-The-Road) |
| Procedural animation | A few key poses plus procedural layers (springs, IK, physics blend) beat many canned clips. | [An Indie Approach to Procedural Animation, GDC 2014](https://gdcvault.com/play/1020049/Animation-Bootcamp-An-Indie-Approach) |
| Hit reactions | Ramp a physics blend weight from the hit bone down (0 → 1 → 0) on top of the animation, or play directional additive reacts. | [UE physics-driven animation](https://dev.epicgames.com/documentation/en-us/unreal-engine/physics-driven-animation-in-unreal-engine) |
| Feet | Match play rate to real ground speed (speed warping / planting) and lock planted feet with IK, or feet slide. | [UE: fix foot sliding](https://dev.epicgames.com/documentation/unreal-engine/fix-foot-sliding-with-ik-retargeter-in-unreal-engine), [Foot locking](https://deepmotion.com/article/foot-locking) |
| Arm / aim IK | Use an analytic two-bone solver with a pole vector for arms and legs, and an aim solver with an offset for head and spine. | [ozz-animation IK](https://guillaumeblanc.github.io/ozz-animation/documentation/ik), [UE TwoBoneIK](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Plugins/ControlRig/FRigUnit_TwoBoneIKSimple) |
| Spider-Man traversal | Swinging is a pendulum with tuned (non-real) forces; zip-to-point varies by distance (a short hop for close targets) and blends from any prior state. | [Insomniac's swing took 3 years](https://www.gamesradar.com/it-took-three-whole-years-for-insomniac-to-get-marvels-spider-mans-web-swinging-just-right), [Spider-Man Zip-to-Point talk](https://amara.org/subtitles/969aFDROorFp/en/1/download/Spider-Mans%20Animation%20The%20Zip%20To%20Point.en.txt) |
| Camera | Pull the camera back far enough to track every threat; lock-on picks by threat and screen centre. | [God of War devs](https://blog.playstation.com/?p=370399), [Six ingredients for a dynamic third-person camera](https://www.unrealengine.com/tech-blog/six-ingredients-for-a-dynamic-third-person-camera), [Improving Elden Ring's lock-on](https://uxdesign.cc/improving-elden-rings-lock-on-experience-3207035bea28) |

Several sources are talk summaries or third-party write-ups, not the slides; the GDC Vault recordings are the primary material.

## Our mistakes, mapped

Priority: **P1** = players notice in the first minute, **P2** = noticeable once combat reads well, **P3** = polish.

### Combat rules (sim.js)

| # | What we do | Why it's wrong | Fix | P |
|---|---|---|---|---|
| C1 | Tuned balance by win rate only. Rhino spent 54% of brawls stunned, cocooned or roaring before anyone looked. | Studios track time-in-state and attacks per minute as design metrics; win rate hides a boss that never attacks. | Add a state-time table and enemy-attacks-per-minute to `batch.mjs` with targets: helpless < 30%, Rhino attack ≥ 6/min. Fail the batch when they miss. | P1 |
| C2 | Each attack is one hit frame at a fixed fraction of its length (`sim.js:200` `hitAt = dur * 0.45`). There's no active window and no designed recovery. | There's no clear anticipation → active → recovery, so no punish window to teach the player. | Give each move `{wind, active, recover}` data. Hit is tested every frame of `active` (a swept arc). Recovery is when Rhino takes ×1.5 damage and can't cancel. Telegraph length scales with damage. | P1 |
| C3 | Sim timing is set first and clips are stretched to fit it (`fit: r.dur`). | Squashing anticipation ruins the readable windup, and the visible contact frame drifts off the hit frame. | Make timing data-driven from the clip: store each clip's contact time (notify) and derive `active` from it. Allow at most ±20% play-rate change. In UE use AnimNotifies. | P1 |
| C4 | Stun-lock was fixed with a flat `guardT` timer. | Ad hoc. AAA uses diminishing returns: posture/poise, hitstun decay, stun immunity that grows per stun. | Track `stunResist` that rises 35% per stun within 20 s and decays. Stun length = base × (1 − resist). Web build-up uses the same curve. | P1 |
| C5 | Rhino decides every 0.25 s from whatever is off cooldown (`rhinoThink`, `sim.js:258`). | No pacing: bursts and dead time are random. Studios run an aggression budget (tokens) and an intensity curve with rest beats. | Add an attack budget that refills over time (faster in phase 2 and on higher difficulty). Attacks spend it, a perfect dodge drains it (Insomniac's idle-after-dodge), and an empty budget forces a reposition or taunt beat. | P2 |
| C6 | Phase 2 only scales numbers (rage, armour, read). | Boss phases are memorable because they add moves and change the arena. | Phase 2 adds a new move: a ground-pound shockwave that flips every parked car, or a chained double charge off a wall. Pillars start cracking on their own. | P2 |
| C7 | Spidey's combo hits on Rhino have no hitstop (only combo 3, `sim.js:590`), and Rhino's hits on Spidey have none either. | Hitstop is the cheapest impact feel there is. | Per-hit freeze of 2–4 frames for light hits, 6–8 for heavy, 12+ for charge or car impacts, capped. Apply it in the sim as `w.freezeT` so it's deterministic and ports to UE as a global time dilation. | P1 |
| C8 | The punch is a distance plus cone test from Rhino's centre. | In a real fight, hits should come from the fist or shoulder bone during active frames. | Room: arc test from a shoulder point. UE: sphere sweep from the hand socket during the active window. | P2 |
| C9 | Hits on Spidey all go to `knock` with one flail clip (`viewer.js:47`). Rhino's stagger picks a clip at random (`viewer.js:38`). | Reactions aren't directional or graded, so hits don't read. | Choose the reaction by hit direction (front/back/left/right) and strength (flinch, stagger, launch). Add a short physics-style additive kick on the hit bone (spring, 0 → 1 → 0 over 0.3 s). | P2 |

### Animation (models.js / viewer.js)

| # | What we do | Why it's wrong | Fix | P |
|---|---|---|---|---|
| A1 | Every clip change is a 0.18 s crossfade (`models.js:136`), attacks and hit reactions included. | Attacks start late and look mushy; hit reactions should snap. | Inertialize: switch instantly and decay the old pose offset over 0.1–0.25 s. At minimum use per-transition fades: 0.04 into attacks and hits, 0.12 into stops, 0.25 in locomotion. | P1 |
| A2 | Root motion is dropped (`models.js:69`), and run speed is matched by a guess (`viewer.js:23`, `sp / 900`). | Feet slide; the clip's stride and the sim's speed disagree. | At load, measure each locomotion clip's ground speed from its root or foot travel. Play rate = sim speed / clip speed, clamped to 0.7–1.4, and pick the clip whose speed is closest (a small motion-matching step). | P1 |
| A3 | No foot IK or foot locking. | Feet float or sink, worst on Rhino with retargeted clips. | Two-bone leg IK: lock a foot while its clip height is near zero and its speed is low; pelvis drops to reach. | P2 |
| A4 | The web arm aim (`models.js:154`, `viewer.js:385`) rotates the upper arm, then the forearm toward the target. It isn't two-bone IK, has no pole, and snaps on and off. | The elbow flips, the arm hyper-extends, and it pops at start and end. | Analytic two-bone IK (law of cosines) with the elbow pole down and out. Weight eases in over 0.08 s and out over 0.15 s. Add a spine and head aim chain spread over 3 bones (40/30/30). | P1 |
| A5 | No head look-at on either character. | Characters feel blind; Rhino should lock eyes before charging. | Head and neck aim at the opponent, clamped to ±70° yaw, always on with weight 0.6 (0.9 during wind-ups). | P2 |
| A6 | Rhino turns on the spot by rotating the whole body (`faceR`). | Feet skate during turns. | Above 45° per step, play a turn-in-place clip, or lock the feet with A3 while the hips rotate. | P3 |
| A7 | Swing clips free-play (`viewer.js:48`), ignoring where Spidey is in his pendulum arc. | Insomniac syncs the pose to the swing; ours can show the apex pose at the bottom of the arc. | Drive the swing clip's time from the pendulum angle (bottom = 50% of the clip); release plays the transition clip that matches exit speed. | P2 |
| A8 | Zip always plays the long flight pose. | Insomniac uses a short hop for close targets. | Under 6 m, a hop clip; 6–15 m, a straight fly pose; over 15 m, twirl or swirl variants. | P3 |
| A9 | Variant choice is a hash, so the same clip can repeat back to back. | Repeats read as robotic. | Avoid repeating the last two picks; weight variants by context (left/right foot lead, distance, height). | P3 |
| A10 | The held car is positioned by the sim, not the hands. | Hands float off the car. | Attach the car to a midpoint between Rhino's hands, then run two-bone IK so both hands reach grip points on the car. | P2 |

### Camera and readability (viewer.js)

| # | What we do | Fix | P |
|---|---|---|---|
| V1 | Camera shake is random jitter. | Directional shake along the hit vector plus a short FOV punch (−4° for 0.1 s) on heavy hits. | P2 |
| V2 | Telegraphs are only the dashed throw line. | Give each Rhino attack a visible windup cue: a red flash on Rhino before unblockables, a ground ring for slams, a lane line for charges. Spider-sense flashes on Spidey when `senseT` is in the perfect-dodge window. | P1 |
| V3 | The camera frames the midpoint only. | Lead the framing toward the threat (Rhino's facing) and pull back during charges, as God of War does. | P3 |

## Plan

1. **Readable, punchy combat (P1):** C1, C2, C3, C4, C7, V2, A1, A4, A2. Re-run `batch.mjs` with the new metrics and check one fight in the room.
2. **Bosses with character (P2):** C5, C6, C8, C9, A3, A5, A7, A10, V1.
3. **Polish (P3):** A6, A8, A9, V3.
4. **Port to UE:** move data (wind/active/recover), stun resistance, hitstop, attack budget → BruteFight.cpp; anim side → AnimNotifies, Inertialization nodes, Control Rig two-bone IK and foot locking, UE's built-in hit reactions (physical animation blend).

Each step ends with one batch run and one look in the room, not a loop of screenshots.

## Step 1 status (2026-12-04)

Done: C1 (batch prints helpless % and Rhino attacks/min, flags misses), C2 (wind-up / active / recovery per attack; the fist is live for the active window; recovery is punishable), C3 (`Tools/clip_contacts.mjs` measures each clip's strike frame into `moves.js`; the wind-up holds the cocked pose and the strike plays at clip speed, so the hit lands on the contact frame), C4 (stun resistance that builds per stun and fades), C7 (hitstop 3–12 frames, capped, bodies freeze too), V2 (floor telegraphs: swing arc, slam ring, charge lane; red flush before impact; spider-sense flicker in the perfect-dodge window), A1 (per-transition fades: 0.05 into strikes, 0.07 into one-shots, 0.22 between loops; not full inertialization), A2 (stride speed measured from the planted foot; loop picked by nearest stride and played at the matching rate), A4 (exact analytic two-bone IK on the web arm, eased in 0.08 s / out 0.15 s; unit-tested to 0 error).

Brawl after step 1: Rhino helpless ~20% (was 54% two passes ago), ~22 attacks/min. Spidey wins 8/16 as a rookie, 16/16 solid, 15/16 pro: reading telegraphs and punishing recoveries now decides the fight.

## Step 2 status (2026-12-04)
Done: C5 attack budget + taunt rest beat after 3-4 attacks, C6 phase-2 leap quake (15 m ring telegraph, airborne arc, shockwave), C8 punch tested from the shoulder for the whole active window, C9 directional hit reactions (Hit_Head / Hit_Chest + spring kicks), A3 foot lock via leg IK, A5 head/spine look-at, A7 swing clip phase-synced to the pendulum, A10 two-hand grip IK on a held car, V1 directional shake + FOV punch on heavy hits.
Batch (16 seeds x 240 s, rookie/solid/pro Spidey wins): brawl 11/16/16, cocoon 3/11/14, quake 9/15/16. Helpless 1-13 %, Rhino attacks 24-32/min, taunts 3-7/min.
Open: fetchTimeout in 2 brawl fights (car at 12.3 m, just past the 12 m grab range; replay ?scenario=brawl&seed=23&skill=0.75).

## Step 3 status (2026-12-04)
Done:
- A6: when Rhino turns on the spot faster than about 70°/s, he plays a stride-matched walk step instead of spinning frozen. Hysteresis stops it from flickering.
- A8: Spidey's zip clip depends on the distance measured at launch: a hop under 6 m, the straight fly pose from 6 to 15 m, and twirl or swirl variants beyond 15 m.
- A9: variant picks skip the last two clips used, and stay seeded so replays still match.
- V3: the camera frame leans toward where Rhino faces, and pulls back about 22% during a charge or leap.
- The car grab range is now 14 m, so the batch reports no rule bugs.

Batch results (Spidey wins out of 16, by skill):

| Scenario | Rookie | Solid | Pro |
|---|---|---|---|
| Brawl | 6 | 14 | 15 |
| Cocoon | 3 | 11 | 14 |
| Quake | 9 | 15 | 16 |

Brawl got harder (it was 11, 16, 16) because Rhino now finishes car grabs he used to abandon.
