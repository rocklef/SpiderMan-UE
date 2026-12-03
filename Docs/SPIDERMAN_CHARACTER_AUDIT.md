# Spider-Man character audit (UE 5.8 port), 4 Dec 2026

This is a read-only audit: nothing was changed. It covers what drives every move he makes, which animation plays for each one, and whether the clip, the movement code and his body orientation agree.

The evidence comes from three places:
- **The code:** `SpiderMovementComponent.cpp`, `SpiderCharacter.cpp` and `SpiderAnimInstance.cpp`.
- **The clips, measured in the engine:** hands, feet, pelvis and head positions at the start, middle and end of 32 clips (script: scratchpad `clip_audit.py`).
- **The original SpiderMan Traversal Project:** variable and state names read out of its `SpiderManBP_Master` and `SpiderMan_AnimBP` blueprints, to see how the clips were meant to be used.

---

## 1. Your screenshot: why he hangs beside the wall with one hand on it

**What you see:** he is upright next to a brick wall, one hand flat on it, legs hanging in the air, with a web line running from his hand into the wall.

**What is happening:** he is in the **wall run** state.
- **When it starts:** since the last wall change, every wall contact starts a wall run (`TryStartWall` sets `Wall.bAuto = true` for every contact). That includes swinging into a facade, flying into one, or running into one on the street.
- **How long it lasts:** the run lasts 0.9 s, then launches him off the wall. If you are still pushing into the wall at that point, it turns into a climb instead.
- **The web line:** it is the web he just let go of. It snaps back to its anchor over 0.16 s, and that anchor was on this same wall.

**Why it looks wrong:** the clips don't match how the body is turned.

| | How the clip was made | How the game shows it |
|---|---|---|
| Clips | `WallRun_Left` / `WallRun_Right` | same clips |
| Body | lying along the root's forward axis (pelvis 59–70 cm high, head only 88–93 cm high and 1 m forward) | stays mostly upright |
| Frame | the root is on the wall: the wall is his floor and gravity points into it | 40° lean out from the wall (`UpdateBody`, wall-run branch) |

The original project rotates the whole character onto the wall. It uses `SetWallRunRotation`, `RotToWallUpDirection`, `FindSpideyWallRunRotation`, a "Wall Stick Force" and a separate wall-run gravity.

The port keeps him upright with a 40° lean, which is about **50° short** of lying on the wall. So instead of running *on* the wall with his feet planted, the clip shows a sideways run in mid-air: one hand reaches the wall, and the feet never touch it.

**Why you see it often now:** two changes add up.
- **Every contact is a wall run:** there is no cling or crawl first.
- **Swing anchors land on nearby walls:** they are often on the facade right beside him.

So most swings that end near a wall end in this pose for close to a second.

**A second problem in the same state:** if he hits the wall head-on, with almost no sideways speed, he moves mostly *up* during the run. The code still picks a left or right *sideways* run clip, using the small horizontal part of his speed, so he plays a sideways run while going straight up.

---

## 2. How he is built

- **Model:** `OldSchool` from the SpiderMan Traversal Project (`/Game/Character/Meshes`), on the UE4-mannequin skeleton.
  - Its root bone carries a 2× scale in the rest pose. That was the cause of the earlier shrinking bug, now fixed by pinning the root scale.
  - The pelvis uses "AnimationScaled" retargeting.
- **Capsule:** radius 36 cm, half-height 90 cm (1.8 m tall).
- **Animation graph:** written in C++ (`USpiderAnimInstance`). The original project's `SpiderMan_AnimBP` and its foot-IK graph `SpiderMan_IK_AnimBP` are not used. Each frame it does this:
  1. **Clip layers:** one clip per state, cross-faded, plus at most one extra pose blended in.
  2. **Procedural layer:** for this model it is switched to "raw" (`bRaw`), so clips play exactly as authored, with no bending of arms or legs.
  3. **Physics limbs:** off unless the game is started with `-LimbPhysics`.
- **Where the body faces:** the capsule always stays upright. All tilting (toward the web, onto a wall, diving) is done by rotating the *mesh* inside `UpdateBody`. A "body push" then moves the mesh up to 80 cm out of any facade his limbs go into.
- **Clip library:** 300 animation assets in `/Game/Character/Animation`, 238 of them plain clips. **27 are used.**

---

## 3. Every move, one by one

Verdicts:
- **OK:** clip, movement and orientation agree.
- **Partial:** works, but something is missing or approximate.
- **Mismatch:** the clip and the way the game uses it disagree, and you can see it.

### On the ground

| Move | What the code does | Clip played | Verdict |
|---|---|---|---|
| Stand | idle below 1 m/s | `Locomotion/Idle/Ground_Idle` (1.95 s loop; feet at 13 cm, pelvis 96 cm) | **OK** |
| Walk | there is no walk: from 1 m/s up he jogs | — | **Partial:** no walking clip in use, so slow movement is a slowed-down jog |
| Jog | 1–7.5 m/s | `Locomotion/Jog_Forward1`, in place, speed ÷ 4 | **Partial:** the play speed is a guess, not measured against stride length, so feet can slide |
| Run | above 7.5 m/s, top speed 9.8 m/s | `Locomotion/Running`, in place, speed ÷ 8 (capped at 1.4× speed) | **Partial:** same foot-sliding risk |
| Start, stop, turn on the spot | none | — | **Missing:** no start, stop, pivot or turn-in-place clips; every change is a 0.2 s cross-fade |
| Jump from the ground | 11.2 m/s straight up, about 2.6 m high | goes straight to `AirTime/Apex_F` | **Mismatch:** no take-off. `Unsorted/StartJump_F` exists (0.83 s, pelvis drops then rises 55 cm) but isn't used, so he goes from running to a still air pose in one fade |
| Crouch | none | — | **Missing:** `Crouching_Idle`, `Standing_To_Crouched` and `Crouched_To_Standing` exist but aren't used |
| Sit | none | — | **Not possible:** the traversal set has no sitting clip at all. The nearest is the perch crouch |
| Feet on slopes, stairs, curbs, car roofs | no foot IK | — | **Missing:** the original had a foot-IK graph (`EnableFootIK`, "Pelvis Dip On Land") that the port doesn't use, so feet float above or sink into anything that isn't flat |

### Web swinging

| Move | What the code does | Clip played | Verdict |
|---|---|---|---|
| Web fires and he grabs it | 0.07 s web shoot-out | `ToSwing/RightHand_Transition` (0.41 s) or `LeftHand_Transition` (0.17 s), chosen by web hand | **OK:** the measured poses have the correct hand raised |
| The swing itself | rope physics; arc position −1…+1 | 6-pose ladder `Straight/2_2 … 7_2`. Each is a **single frame**, and two neighbours are blended by arc position | **Mismatch: the body tilt is applied twice**, explained below the table |
| Which hand holds the web | random per swing | Straight poses hold the web with **both hands together overhead** (both hands about 170 cm up, 15 cm apart) | **OK:** the web is drawn from one hand, but both hands are at the same spot |
| One-handed and spinning swings | none | `RightHandSpin/3_x_R` and `LeftHandSpin/3_x_L` (proper one-arm swings: one hand at 167 cm, the other at 78 cm), `RightFoot` / `LeftFoot`, `WebPullSwing` | **Unused:** the original picked a swing type per swing (`E_SwingType`, "Can Swing Spin"). Only the plain two-hand swing is used here |
| Swing style variety (corkscrew, superman, tuck…) | picked per swing | only turns the whole mesh, and only the corkscrew and superman styles; tuck, reach and kick don't exist with this model in raw mode | **Partial** |
| Let go | trick roll: 75% chance when above 6 m and faster than 10 m/s | `ApexTwist_R_F` / `_L_F` (1.59 s), `CrazyFlip_F_R` / `_L` (**2.35 s**) | **Partial:** the crazy flip lasts longer than many falls, so landing often cuts it off mid-flip |
| Let go with no trick | — | `AirTime/Apex_F` (single frame) | **Mismatch, mild:** a frozen pose, see "In the air" |

**The swing tilt is counted twice.** The ladder poses already lean the body around the hands:
- **`2_2`:** feet about 2 m behind and level with the pelvis, so the body is laid out roughly 75° back from straight down.
- **`7_2`:** feet up in front.

On top of that, `UpdateBody` rotates the whole mesh so its up direction points at the anchor, and adds a 45% lean forward on the down-swing. So at both ends of the arc the lean is counted twice: once by the pose, once by the mesh rotation. The comment in the code says "the poses carry the body's tilt", but the mesh tilt was never switched off for this model.

### In the air

| Move | Clip | Verdict |
|---|---|---|
| Rising or at the top | `AirTime/Apex_F`: **a single frame**, frozen | **Mismatch:** a statue pose. The original drove the air pose from a 2D/3D blend space by speed (`BS_Airtime`, `BS_Airtime_3d`) and an aim offset (`AirPose_AO`), so the body reacted to speed and look direction |
| Falling faster than 8 m/s | `AirTime/SkyDivePose_F`: single frame | **Mismatch:** frozen pose; no `Falling_Additive` or flailing layer |
| Dropping off a curb | keeps the ground clip running | **OK** |
| Diving and gliding | movement code has dive and glide; the mesh pitches 40% toward the flight direction | **Partial:** `ShallowDive`, `StraightDive`, `FlyPoseTwirl`, `VerticalSwirl` and `HorizontalSwirl` exist but aren't used |

### Landing

| Move | Clip | Verdict |
|---|---|---|
| Normal landing | `Land/Land` (0.90 s, pelvis drops 34 cm) | **OK** |
| Hard landing (falling faster than 14 m/s) | `Land/LAnd_F` (1.04 s, superhero crouch) | **OK** |
| Rolls on landing | none | **Missing:** `SmallRoll`, `RollForward1` / `RollForward2` and `RolltoJumpExtension` aren't used |
| Running into a landing | the landing clip is cut short if he keeps moving faster than 6 m/s | **Partial:** pops straight into the run |

### Walls

| Move | What the code does | Clip | Verdict |
|---|---|---|---|
| Wall run (every contact) | 0.9 s along or up the wall with the speed he hit it at, then launch | `WallRunning/WallRun_Left` / `_Right` | **Mismatch: this is your screenshot** (section 1) |
| Head-on wall run | moves mostly straight up | still a left or right *sideways* run | **Mismatch** |
| Climbing (keep pushing into the wall) | 2.6 m/s, or 14 m/s with the swing button held | `WallRunning/LowCrawl_F` only, play speed follows his speed | **Partial:** the crawl is a floor crawl, laid onto the wall correctly (body up = wall normal). But it is **forward only**: climbing sideways or down still plays the forward crawl, even though `LowCrawl_L / R / B / FL / FR / BL / BR` all exist |
| Holding still on the wall | crawl at speed 0 | `LowCrawl_F` frozen on one frame | **Mismatch:** a frozen mid-step. `CrawlIdle_B / L / R` exist but aren't used |
| Fast run up the wall (swing button) | 14 m/s | same crawl clip, faster | **Partial:** the original used dedicated wall-run blend spaces (`WallRun_BS`, `WallRunCrawl_BS`) |
| Running down a wall | not possible | `RunningDownWall`, `WR_USD_L/R` (upside-down) unused | **Missing** |
| Jumping off the wall | launch velocity | `Jumps/JumpFromRun_L/R` (0.89 s) after a wall run; nothing after a climb | **Partial:** `JumpFromCrawl` exists, but it is a 12.7 s take, so it would need trimming first |
| Reaching the roof | vault: **teleports** onto the roof edge (`SetWorldLocation`) | nothing | **Mismatch:** an instant pop with no climb-over |
| Awning, balcony or cornice above | **teleports** round its edge (`ClimbRoundOverhang`) | nothing | **Mismatch:** pop |
| Outside corner | the wall "is lost": he falls off | — | **Missing:** no corner wrap |
| Ceiling or underside | not supported | — | **Missing** |
| Ledge hang or shimmy | not supported | — | **Missing:** there are no clips for it either |

### Web zip and perch

| Move | What the code does | Clip | Verdict |
|---|---|---|---|
| Zip to a point (fire, then fly along a curve, then catch) | three phases, up to 58 m | `Zip_To/ZipStart` (2.16 s, a standing pose with both hands forward) **for all three phases** | **Mismatch:** he flies 40–58 m in a standing pose. The original switched by flight type (`Zip_To_FlightType`: `FlyPose_Straight`, `FlyPose_Twirl`, `HorizontalSwirl`) and had a zip aim offset and pull clips (`M_ZipPull`). `FlyPose_Straight` is in the project, laid out flat with feet trailing |
| Zip to a wall | quick pull to the wall | same `ZipStart` | **Mismatch** |
| Landing on a perch | crouch on the roof edge | `Zip_To/LandInPerch` (2.5 s), then `Locomotion/Idle/Perch_F` | **OK:** measured as a proper crouch, hands down |
| Launching from a perch (Space) | point launch | no dedicated clip: goes to the air poses | **Partial:** `ZipBeginFromPerch` (a blend space) and `ZipStartFromPerch_F` exist |
| Swing button on a wall | pushes off | air poses | **Partial** |

---

## 4. How he meets the world

| Thing | What happens | Notes |
|---|---|---|
| **Building walls** | collide. Every contact is a wall run; pushing in turns it into a climb. A body push keeps his limbs out of facades | the body push can hide part of a wrong pose by pushing the whole mesh up to 80 cm off the wall; it doesn't fix the pose |
| **Roofs** | walkable; zip perch points sit on roof edges | |
| **Roads and pavements** | flat ground; walk / jog / run | no foot IK, so curbs and kerbs aren't stepped onto naturally |
| **Cars** | box collision; he can land and stand on roofs; cars brake for him in the road | no vault over a car and no landing reaction |
| **Street props** | the first part of each prop collides; bags, junk, signs and the like don't | no perching on lamp posts. The original had lamp-post zip points (`ZP_Lamppost`) |
| **People** | no collision | he walks straight through pedestrians |
| **Awnings, balconies, cornices** | a climb gets past them by teleporting round the edge | |
| **Windows and sills** | handled by the climb's slide-along | |

---

## 5. Clips: used and unused

**Used (27):** `Ground_Idle`, `Jog_Forward1`, `Running`, `Straight/2_2`, `3_2`, `4_2`, `5_2`, `6_2`, `7_2`, `RightHand_Transition`, `LeftHand_Transition`, `ApexTwist_R_F` / `_L_F`, `CrazyFlip_F_R` / `_L`, `Apex_F`, `SkyDivePose_F`, `Land`, `LAnd_F`, `ZipStart`, `LandInPerch`, `Perch_F`, `WallRun_Left` / `_Right`, `LowCrawl_F`, `JumpFromRun_L` / `_R`.

**In the project but unused, grouped by the move they'd serve:**
- **Ground:** `StartJump_F`, `StartJump_LowerArms`, `Running_Jump` (has 4.2 m of root motion), `Jog_Forward2`, `Running1`, crouch set (`Crouching`, `Crouching_Idle`, `Standing_To_Crouched`, `Crouched_To_Standing`, `Crouched_To_Sprinting`, `Crouch_Turn_To_Stand`), rolls (`SmallRoll`, `RollForward1/2`, `FrontRollFlip1`), aim-offset look poses (`AO_*`).
- **Swing:** one-hand spin swings (14), foot swings (6), web pull and shot swings (7), `EndSwing`, `4_3`.
- **Release:** `BackflipToApex`, `FlipToApex_*`, `CristoElRedentor` (arms-out glide), `DynamicLeap`, more apex twists.
- **Air:** `AirPose_High` / `Low`, `Apex_F2`, `Apex_M`, `ShallowDive`, `StraightDive`, `SkyDivePose`, `Falling_Additive`, `MyFlail1`, `FlyPoseTwirl`, `VerticalSwirl`, `Floating`, `DynamicJumpPose`, `HighJumpPose`.
- **Zip:** `FlyPose_Straight` / `Twirl` / `End`, `HorizontalSwirl`, `ZipPull*`, `M_ZipPull*`, `ZipStartFromPerch_F`, `RolltoZipJump`, `LandInCrouch`, `StraightenUp`.
- **Wall:** 7 more crawl directions, 3 crawl idles, `RunningDownWall`, upside-down runs `WR_USD_L` / `_R`, `JumpFromCrawl`, `WallRunStandingIdle`.
- **Landing:** `Land_Additive`, `New_land`, `Falling_To_Landing1`, `LandRecording`, `RealLandInPerch`.

**Blend spaces and aim offsets the original used (none are used here):** `BS_Loco`, `BS_Swing`, `BS_Swing_RightHand` / `LeftHand` / `RightFoot` / `LeftFoot`, `BS_PullSwing_L` / `R`, `BS_Airtime`, `BS_Airtime_3d`, `BS_Airtime_Skydive`, `WallRun_BS`, `WallRunCrawl_BS`, `WallRunUSD_BS`, `WallRun_Idle_BS`, `ApexTwist_BS`, `FlipToApex_BS`, `CER_BS`, `FrontRollFlip_BS`, `BS_LandInPerch`, `AirPose_AO`, `R_Ability_AO`.

---

## 6. How the original project drove these clips (from its blueprints)

- **Animation states:** Locomotion, Running_PreJump / StartJump / JumpApex / JumpExtension, Web Swinging (with transitions ToSwing, ToSwingFromApex, ToSwingFromDive), ApexTwist, CrazyFlip, FlipToApex, SkyDive, Land (with a predicted-landing alpha curve), LandInCrouch, Perch / PerchBounce / OnPerch, PointZip / PointZipIdle, Zip_To / ZipToAir, Wall Running (with `WR_UpSpeed`, `WR_RightSpeed`, `CrawlPlayRate`, `CrawlPhase`, idle states, "Zero out if upside down"), Wall Jump / WallRunBackflip.
- **Character blueprint:** rotates the whole actor onto the wall (`SetWallRunRotation`, `RotToWallUpDirection`, `FindSpideyWallTransitionRotation`, `WR_Transition` start/end location and rotation). It changes gravity on the wall ("Set Wall Run Gravity") and projects velocity onto the wall.
- **Foot IK and landing dip:** a separate `SpiderMan_IK_AnimBP` with `EnableFootIK` and a timeline for the pelvis dip on landing.

The port drives the same clips from a much smaller C++ state picker: one clip per state, the capsule always upright, and the body tilted by rotating the mesh. Most of the mismatches above come from that difference.

---

## 7. Ranked: what hurts most

1. **Wall run pose:** about 50° short of lying on the wall, and it happens on every wall contact. You see it near almost every building (your screenshot).
2. **Zip flight:** a standing pose for the whole 40–58 m flight.
3. **Frozen air poses:** `Apex_F`, `SkyDivePose_F`, `LowCrawl_F` at speed 0. He spends a lot of time in the air, and it reads as stiff.
4. **Swing lean counted twice:** at the ends of each arc.
5. **Teleports:** at the roof edge (vault) and past overhangs.
6. **No ground jump take-off, no walk, no start / stop / turn.**
7. **Climb clip is forward-only:** sideways and downward climbs play the forward crawl.
8. **No foot IK:** feet on curbs, stairs and car roofs.
9. **Crazy flip (2.35 s)** is often cut off by the landing.
10. **Missing moves altogether:** sit, crouch, ledge hang, ceiling crawl, outside-corner wrap, lamp-post perch, wall run down, people collision.

## 8. What this audit did not check

- **Moving pictures:** clip-to-movement agreement was measured on bone positions at three moments per clip and read from the code. I didn't look at the moves in motion frame by frame.
- **Foot sliding:** the jog and run play speeds weren't measured against stride length.
- **The screenshot cause:** the explanation in section 1 comes from the code paths and the clip measurements; there's no in-game log of that exact moment. It fits everything in the image: upright body, one hand on the wall, hanging legs, a web line ending on the same wall.
