# Video review: autopilot fight run (2026-12-04)

Sources:
- your screen recording `20261204-1514-08.mp4` (128 s; times are marked **u=**)
- my capture `Saved/Recordings/fight_run.mp4` (140 s)
- the run log `Saved/Logs/rec_run.log`

Both videos show the same autopilot run. Key frames are in `Saved/Recordings/review/`.

## What the numbers say
| Measure | Value | Healthy |
|---|---|---|
| Rhino helpless (stunned, staggered, roaring) | **68 %** of the fight | 10–20 % |
| Rhino throws | **0** | several |
| Charges | 1 | several |
| Seals (three leg webs) | **20** | 2–4 |
| Perfect dodges, each with slow motion | 24 | — |
| Time in slow motion | **33 s** of 140 s | under 8 s |
| Frame time: game / render / GPU thread | 15 / 15 / 9 ms | — |
| Hitches over 50 ms | 30 | — |

## Issues, worst first

### 1. Rhino frozen in one pose for 10–14 s at a time
- **Seen:** the log shows him in Roar from 18 to 26 s and 42 to 52 s, and Stunned from 28 to 40 s. His health doesn't move in those windows. On screen he stands still and doesn't fight back.
- **Cause:** a car Rhino threw that has come to rest still counts as "his". So the pilot presses web every 0.7 s to catch it. With nothing to catch, every press becomes a leg web, so every third press seals him (20 seals). The seal can also land while he's already stunned or roaring, which restarts the stun.
  - A real player mashing the web button would stun-lock him the same way.
- **Fix:**
  - the seal needs 12 s between uses, and can't land while he's stunned, staggered or roaring
  - only cars still in flight count as incoming
  - he can't be stunned again in the first 2 s after he recovers

### 2. Rhino cut off by the camera
- **Seen:** for long stretches only his legs and waist are in frame (u=8–20, 32–44, 96).
- **Cause:** the follow camera is set for Spider-Man's size. Rhino is about 4.5 m tall, and at 3–5 m away his head is above the top of the frame.
- **Fix:** in the fight, pull the camera back and up in proportion to the distance, and aim it between the two of them.

### 3. Spider-Man's attacks look like jumping with his arms up
- **Seen:** the combo plays swing poses (arms overhead) and flips. He leaps into Rhino's thighs or crotch (u=44–50, 74–106). There's no visible punch or kick landing.
- **Cause:** the combo uses `WebSwinging/Swings/*` and flip clips, not strike clips. The lunge aims at Rhino's chest, which is 2.5 m up, so he jumps at the groin.
- **Fix:**
  - use real punch and kick clips from the Spider-Man animation set
  - make the last hit a jumping kick aimed at Rhino's head or chest height
  - otherwise strike from the ground

### 4. Spider-Man stands in a T-pose / A-pose with his arms out
- **Seen:** idle between attacks, arms straight out (u=8–20, 30–42, 94; my capture 36–51).
- **Cause:** after a fight move ends, the fight idle blends to no clip or to the reference pose.
- **Fix:** give the fight a proper guard or idle loop, and blend back into it after every move.

### 5. Spider-Man hangs upside down in the air for about 15 s
- **Seen:** from u=52 to 72 he hangs head-down about 7 m up, away from the fight. The HUD reads AIR, 8 m/s.
- **Cause:** after a perfect dodge (a sideways launch plus a flip), the pilot's 3 s catch-up teleport and the swing system fight each other. He never lands.
- **Fix:**
  - after a dodge or a knock, force him back to falling and play the land animation
  - no teleport while he's in the air
  - in the fight, he can't be in swing mode without a web line

### 6. Cars stuck nose-up, and cars flying overhead
- **Seen:**
  - a car upside down flying past (u=66)
  - a car overhead (u=70)
  - a car hanging in mid-air (u=72)
  - a car standing upright on its nose against a building (u=104–110)
- **Cause:**
  - thrown and caught cars keep the pose they landed in, even when it's on their nose against a wall
  - the "set down" and "throw back" paths launch cars high
- **Fix:**
  - landed cars settle onto their wheels or roof, never their nose
  - a car touching a wall slides down
  - lower throw arcs

### 7. Traffic still drives through the fight
- **Seen:** cars drive past right next to Rhino while he fights (u=2–30, 96–104).
- **Cause:** the danger zone makes people run, but cars only slow down. The lanes beside the fight stay open.
- **Fix:** traffic within 40 m of Rhino stops and backs away. New cars aren't placed in that area.

### 8. White debris cubes everywhere, and they stay
- **Seen:** dozens of small white or beige cubes stay on the road (u=74–106).
- **Cause:** debris is the engine's basic cube mesh with a flat material. Cubes at rest last a long time.
- **Fix:**
  - use the street's own asphalt and concrete chunk meshes, or failing that, darker irregular rocks
  - fade debris out after 4 s

### 9. Web strands stretched across the street
- **Seen:** long thin white lines across the whole screen (u=4, 26–36).
- **Cause:** the seal's pinning strands are 3.8–5.6 m long, and with 20 seals they pile up. The strands are cleared only when he recovers, which keeps getting cut short.
- **Fix:** shorter pins (1.5–2.5 m) that start at his body, and clear old strands before a new seal (fixing issue 1 also helps).

### 10. Lighting washes out in direct sun
- **Seen:** in sunlit stretches Spider-Man's suit turns pale lavender and orange, and Rhino goes chrome-silver (u=74–106). In shade they look correct (u=10).
- **Cause:** auto-exposure adapts to the shaded street, and the sunlit patches blow out. The suit and armour materials are glossy, so they reflect the sky.
- **Fix:**
  - limit the range of auto-exposure in the fight
  - lower the specular and raise the roughness on the suit and Rhino's armour

### 11. Ending: Rhino defeated in mid-air, then a broken camera
- **Seen:**
  - "RHINO DEFEATED" shows while Rhino is in mid-air (u=110)
  - the camera ends up stuck under his foot looking up at buildings, with black shapes filling the frame (u=114–120)
- **Cause:**
  - the defeat plays wherever he is, even mid-leap or mid-launch
  - in the finale, the camera gets no target and clips into his mesh
- **Fix:**
  - wait until he's on the ground before the defeat
  - in the finale, use a fixed camera set to the side and back from him

### 12. Smaller
- The HUD still shows "ROUND 3/5" (left over from the round system). It should show his health only.
- 30 hitches over 50 ms, all on the game and render threads (the GPU is only at 9 ms). Their timing matches debris and car spawns and first-time shader use. Fix: reuse debris and props instead of spawning new ones.
- Rhino never threw a car in this run, because Spider-Man was always close. That's correct by the rule, but it means one of his powers never shows. Fix: if the fight stays close for 20 s, he shoves Spider-Man back and throws.

## Fix order (one pass)
1. **Gameplay:** issues 1, 5, 11 and 3 (stun lock, the upside-down hang, the ending, the attacks).
2. **Readability:** issues 2, 4 and 9 (camera, idle pose, webs).
3. **World:** issues 6, 7 and 8 (cars, traffic, debris).
4. **Look:** issue 10 (exposure and materials).
5. **Speed:** reuse debris and props (from issue 12).

## Status after the fix pass (2026-12-04)
All 12 fixes are in the code, and the build passes. The test run was cut off after 24 s because the game window was closed (the log shows "Win RequestExit"). So only the start of the fight was checked (`Saved/Recordings/after/sheet.jpg`).

**Confirmed in that clip:**
- Rhino is fully in frame (issue 2).
- Spider-Man holds a fists-up guard, not a T-pose (issue 4).
- Debris is dark (issue 8).
- No round counter (issue 12).
- No stretched web strands so far (issue 9).

**Still to check in a full run:** the stun-lock numbers (1), the hang (5), cars (6), traffic stopping (7), sun exposure (10), the ending (11) and the close-range throw (12).

**Still open:**
- Debris pooling, for hitches.
- The pale suit in sun. Only the highlight contrast was lowered; the material values were already matte.
