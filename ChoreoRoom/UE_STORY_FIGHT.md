# Story fight in UE: one street, five beats (2026-12-04)

Everything happens on one boulevard (`Arenas[0]`). There's no travel between areas, so Rhino never runs off across the city.

| Beat | What you see | Code |
|---|---|---|
| A. Rampage | Rhino is already on the street (no drop from the sky). He rips cars up and throws them down the boulevard, slams and tramples props. | `Begin()` spawns him on the ground and enters `EBrute::Rampage`. The Rampage state already does fetch, throw, slam and walk. |
| B. Spider-sense | Two seconds in, Spider-Man's sense flashes and a banner reads "SPIDER-SENSE: something's wrong". The camera turns toward the noise and a hint says to follow the marker. | A new `bSensed` step in the Rampage tick sets `SenseT`, shows the banner and turns the controller. |
| C. Arrival | People run from him (CityLife threat 3.5 km round him). Spider-Man lands with a short slow-motion arc and yanks one car clear of the crowd. | `Entry` is kept. The grey streetlight pole and the 0.15 landing slow-motion are cut. |
| D. Spidey fights | He punches and kicks in close (the four-hit combo), shoots webs at range (web jab, leg webs, car catch), and seals Rhino: three leg webs wrap him in web strands and pin him for a stun. Each later stun is shorter. | `PlayerWeb()`: the third leg web calls a new `Seal()`, which stuns him and wraps him in thin web strands that are cleared when he tears free. |
| E. Rhino fights | He runs at Spider-Man and punches, slams, charges, and (at half health) does the leap quake. He throws a car only when Spider-Man is in the air or more than 15 m away. | `Think()`: throws are gated on `bAir \|\| D > 1500`. Health floors 80/60/40/20 % become phase changes **in place** (roar and more rage, no travel). |

## Cut, because the logs showed them causing the mess
- Travel, and the travel leap loop: no `Go(Travel)` from the fight.
- Slow motion trimmed to four moments: the entry arc, a perfect dodge, a car catch and the finale. Removed: round change, big damage, charge crash, divider, plate crack, car landing and entry landing.
- The round-1 concrete divider (grey cubes).
- Debris: at most 40 chunks alive, half as many per impact, smaller.
- Autopilot: it only dodges when the attack can actually reach it, so no flips for no reason.

## Check
One build. Then one autopilot run (`-BossNow -BossTest -AutoShots -AutoShotEvery=6 -AutoQuit=150`), checked against `SB_FIGHT beat` lines and screenshots:
- the beats arrive in order A to E
- fight time is at least 70 % of the run after entry
- no `Travel`
- slowed time is under 8 s
- throws happen only from the air or at long range

## Status after the build (2026-12-04)
Backups are in `Saved/BruteFight.before-story.*`. I ran three autopilot checks. Runs 2 and 3 were closed from outside the game partway through, so the numbers below come from run 1 (full length) and run 3 (first 40 s).

**Working:**
- The beats arrive in order in every run:
  - rampage at 0 s, with Spider-Man 30 m away
  - spider-sense at 2.5 s, still 32 m away
  - entry at 6.7 s
  - fight at 10.8 s
  - the seal fires (run 1)
  - phases change on the same street (no Travel in any run)
- Rhino is on the ground in every screenshot, chasing, punching, charging and staggering.
- The street keeps its parked cars, with no stacks or flips. The cause was the web button ripping cars off the street and tethering a second car into Rhino, which also stunned him every time. That's removed.
- Slow motion only on perfect dodges, the entry, catches and the finale.
- 60 fps.

**Still to fix:**
- Debris chunks are still small beige cubes; they need real chunk meshes.
- Rhino stood on a taxi roof once; he needs to shove the car instead of stepping onto it.
- The camera sits too close in melee, so Rhino is cut off at the top.
- Fight length with the autopilot is about 20 % of his health per 14 s (around 75 s in all). The autopilot attacks far more often than a player would.
