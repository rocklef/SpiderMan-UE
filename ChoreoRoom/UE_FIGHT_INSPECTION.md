# UE fight: what looked wrong, and why (2026-12-04)

This covers the five problems you saw in the autopilot run. The causes come from reading `Source/Spiderbench/BruteFight.cpp` and `.h`. Each item says whether **my port caused it** or **it was already there**.

## 1. Rhino frozen in the air — caused by my port
- **Cause:** I ported hitstop as `Slow(0.03, frames/60)` (`BruteFight.h:215`), and it now runs on *every* hit in both directions (`BruteFight.cpp:1503`, `:1520`).
  - `Slow()` doesn't snap back. The time scale eases back to normal at about 6 per second (`BruteFight.cpp:1944`), so each hit leaves about 0.9 s of slow motion.
  - A fight has 40–55 hits, so the game spent much of the time crawling. Rhino hung in mid-leap, mid-jump and mid-launch.
  - Before the port, only heavy hits slowed time, and only to 0.08 for 0.12 s.
- **Also already there:** if a leap doesn't land within 1.5 s, Rhino teleports to 3 m above the target and drops (`:891`).
- **Fix:** make hitstop a real freeze that is set and cleared on exact real-time frames, with no easing back. Only meaningful blows trigger it: Spider-Man's finisher or counter, and Rhino landing a hit. It's skipped while another freeze is already running.

## 2. Rhino running away from Spider-Man — partly by design, partly a range bug (already there)
- **Travel between areas (design):** after each round the director sends him sprinting to the next part of the city (`OnArrived`, `:879`, `:899`). The test reached 5 areas in 200 s, which looks like fleeing.
- **Car fetch (bug):** he runs to cars up to 24 m away, or 35 m when Spider-Man is high (`:644`, `:653`, `:824`), so he turns his back and jogs off mid-fight. The room's design keeps fetches within 14 m.
- **Fix:** in the fight, fetch only cars within 14 m, and only ones not behind him relative to Spider-Man. Travel between areas is a design question for you; I'm leaving it alone.

## 3. Cars flying with no cause — already there, made worse by my port
- **Trample:** while he runs, any car within about 3.8 m of a point *ahead* of him is launched at 14 m/s forward plus 9.5 m/s upward, even if he never touches it (`:657–669`).
- **Shockwaves:** every slam or landing launches up to two parked cars anywhere inside 85 % of the radius (8 m for a slam, 12.7 m for my new quake), straight up at 11.5 m/s (`:1455`).
- My port made slams more frequent and added the quake, so there were more launches.
- **Fix:**
  - Trample only cars he actually runs into: capsule overlap plus a car's half-width. Push them along his motion with a small hop, not a launch.
  - Shockwaves only lift cars near the impact, scaled down with distance (a jolt, not a launch), and never more than one car.

## 4. Web shot from the head — already there
- **Cause:** the fight's web line starts at the body centre plus 40 cm, about neck height (`:1790`), not the hand. Swinging already uses the hand bone (`ASpiderCharacter::HandLocation`).
- **Fix:** start every fight web at the right hand bone.

## 5. Web looks like a thick white solid pole — already there
- **Cause:** the fight web is a separate straight engine cylinder 3 cm across in a flat grey material (`:1794`, set up at `:957`). It isn't the swing web: a thin tapered spline in the fibre material `M_Web`.
- **Fix:** draw fight webs with the same strand as swinging: about 0.8 cm at the hand, tapering, in `M_Web`, with a slight sag on long shots. The car tether gets the same treatment.

## How each fix gets checked
One build after the fixes. Then one autopilot run with automatic screenshots every few seconds (`-AutoShots`) and a log of:
- Rhino's height above the ground
- time spent slowed
- cars launched and their causes

The goal is to prove each fix from the screenshots and numbers, not by you watching it.

## Status after one fix pass (2026-12-04)
Backups of the pre-fix files are in `Saved/*.before-fixes.*`. The check run was closed at 118 s, so these numbers come from the per-second log and 14 screenshots.

| # | Problem | Status |
|---|---|---|
| 1 | Frozen in the air | **Fixed.** Hitstop is now a frame-exact freeze (≤0.15 s, one at a time) and only fires on heavy blows and on Rhino hitting Spider-Man. Slow time dropped from most of the fight to 7 of 59 samples, and those include the existing perfect-dodge slow-mo. The leap fallback now lands him on the ground instead of 3 m up. |
| 2 | Running away | **Fetch fixed** (cars within 14 m and toward Spider-Man only). **Travel remains:** the round system sends him across the city every 20 % of his health. In the screenshots he is 50–103 m away while Spider-Man chases. This is the main reason he looks like he's fleeing, and why his attack rate is low. It's your call. |
| 3 | Cars flying for no reason | **Fixed in code:** trample only shoves a car he runs into, and shockwaves jolt one car near the impact. **Still visible:** 26 street props in the air at once in round 2, and the debris is plain grey cubes (frame 4). |
| 4 | Web from the head | **Fixed in code:** fight webs leave from the right-hand bone. The screenshots didn't catch a web shot, so this isn't checked on screen yet. |
| 5 | Thick white pole | **Fixed in code:** the same tapered 0.8 cm fibre strand (`M_Web`) as the swing web. Not yet checked on screen. |

New:
6. Debris and smashed props are untextured grey cubes, and there are far too many of them. Next fix: real debris (asphalt and concrete chunks from the street kit) and a cap on how many fly at once.

## What the run 4 log actually shows (the new build, DLL from 19:23:05)
- **Fighting happened for about 22 of 118 s:** t=8–12, 24–30 and 40–48. Everything else was the entry and travel between areas.
- **Rhino in the air:** from t=50 to 118, he is stuck in a Travel, Leap, Land, Travel loop. A building blocks his route, the stuck check (`BruteFight.cpp:876`) fires every 2 s, and each leap goes about 14 m high, lands short, and repeats. This was already there. Hitstop wasn't the main cause.
- **Slow motion:** besides hitstop there are 13 slow-motion calls in the director: entry, round changes, dodges, catches, crashes and more. Several of them showed in the log at 0.15–0.25 speed.
- **Somersaults:** the autopilot dodges on every spider-sense warning, and each dodge plays `FrontRollFlip` or `SmallRoll`. The combo also ends in two flips. These come from the autopilot plus the existing combo.
- **Cars and props:** up to 26 of them were in the air at once during round 2. They come from the many smash, shockwave and fling paths in the director.
