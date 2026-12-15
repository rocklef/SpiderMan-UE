# Spiderbench: handoff prompt for a new chat

Paste everything below the line into a new chat.

---

I'm continuing work on **Spiderbench**, a Spider-Man vs Rhino boss fight in **Unreal Engine 5.8** (C++). It's at `C:\Users\ASUS\spiderbench-ue`. Please read `C:\Users\ASUS\spiderbench-ue\HANDOFF.md` and `ChoreoRoom\UE_VIDEO_REVIEW.md` first.

## How to build and run
- **Build** (about 60–100 s; the game and editor must be closed first, check with `tasklist | grep -i unreal`):
  `"/c/Program Files/Epic Games/UE_5.8/Engine/Build/BatchFiles/Build.bat" SpiderbenchEditor Win64 Development -Project="C:/Users/ASUS/spiderbench-ue/Spiderbench.uproject" -WaitMutex -NoHotReloadFromIDE`
- **Play** (the fight starts straight away):
  `UnrealEditor.exe Spiderbench.uproject -game -windowed -ResX=1600 -ResY=900 -BossNow`
- **Autopilot test** (add these): `-BossTest -AutoShots -AutoShotEvery=5 -AutoQuit=140 -abslog=<path>`
- **Recorded test:** a script launches the game, waits for `SB_FIGHT state Calm -> Rampage` in the log, then records with ffmpeg. It must use `-f lavfi -i "gfxcapture=window_title=^Spiderbench:capture_cursor=0:max_framerate=30,hwdownload,format=bgra"`, because gdigrab records frozen frames on DX12. Output goes to `Saved/Recordings/fight_run.mp4` and the log to `Saved/Logs/rec_run.log`.
  - The old script was `record_run.sh` in a temporary folder that may be gone. Recreate it if needed.
  - Ask me before launching test runs. Don't touch the game window while it runs: the last two runs ended early with "Win RequestExit" at 24 s and 54 s.
- **Editor Python** (asset changes): `UnrealEditor-Cmd.exe Spiderbench.uproject -run=pythonscript -script=<abs path> -unattended -nop4 -nosplash`

## Log lines to read
- `SB_FIGHT t=` every 2 s: state, Rhino's state, HP, distance, rhinoAir, detours, grounded.
- `SB_FIGHT beat ...` (story beats, seals, throws), `SB_FIGHT rampage throw`, `SB_FIGHT throw failed`.
- `SB_ROAD running on road X of N samples, thrown=N`.
- `SB_FIGHT summary/design/where`, `SB_PERF`, `SB_HITCH`.

## Key code (Source/Spiderbench)
- **BruteFight.cpp/.h:**
  - The fight director, ABruteFight: story states Calm → Rampage → Entry → Fight → Finale → Done, the autopilot, HUD, seal and webs.
  - Rhino, ABruteBoss: Tick, Think, Move with detour steering, Enter(state).
  - Thrown cars and props, AFlungProp.
- **Rhino states (EBrute):** Rampage, Chase, Punch, Slam, ChargeWind, Charge, Skid, Fetch, Lift, Hold, Throw, Stunned, Stagger, Roar, Taunt, Leap, LeapWind, Land, Drop, Travel, Defeated.
- **Rhino's decisions:** Think() runs every 0.25 s, **but only in the Chase state**. Throws go Fetch → Lift → Hold → Throw. Cars come from CityLife traffic: CarNear → NearestCar, TakeCar → GrabCar.
- **SpiderCharacter.cpp/.h:**
  - Spider-Man's movement, camera, and animation picking. Clips are keyed `tr:<path under /Game/Character/Animation/>`; PlayCombat(path, hold, rate).
  - `bInFight` and `FightFocus` turn on the wider fight camera and the fists-up guard idle (`Combat/ualPunchEnter`).
- **CityLife.cpp/.h:** traffic with the IDM model, and pedestrians.
  - SetThreat(P, R, s) stops cars near Rhino.
  - New RoadAhead(Near, Dir, Ahead, Out) and RoadDist(P) find road lanes.
- **Combat clips:** `/Game/Character/Animation/Combat/ualPunchJab, ualPunchCross, ualPunchEnter, ualHitChest, ualHitHead, ualRoll`, retargeted by `Tools/retarget_combat.py`.
- **Backups before each change pass:** `Saved/*.before-review.*` and `Saved/*.before-road`.

## Done and working
- Story beats in order: rampage → spider-sense → Spider-Man enters → fight → phases change in place with a "RHINO ROARS" banner → finale.
- Rhino stays grounded: rhinoAir is 2 cm in every log, and detour steering stops him running in place.
- Stun-lock fix: seal cooldown of 12 s, and 2.5 s of stun immunity after he recovers.
- Spider-Man throws real punches. Fight camera frames Rhino fully. Guard idle replaces the T-pose.
- Short web strands, dark debris that fades fast, no ROUND counter, ending waits for Rhino to be on the ground.
- Traffic stops near the fight. Cars land on their wheels or roof.
- Cleanup and optimisation done earlier.

## What the user asked for (current task, not yet done)
1. **Rhino must RUN ON THE ROAD.**
   - Rampage now sprints along road lanes, which works.
   - In the fight he only uses the road when Spider-Man is more than 15 m away. Spider-Man is usually 2–7 m away, so the user mostly doesn't see it.
   - Charges should also follow the road.
2. **Rhino must THROW CARS.**
   - In the last test: 1 throw during the rampage, **0 throws in 43 s of fighting**. Still broken.
   - Causes:
     - Think() only runs in Chase, and Rhino spends the fight in Stagger, Stunned, Roar or Taunt because the autopilot hits him constantly.
     - `SinceThrow` only counts up in Chase.
     - A throw that's due still needs D > 500.
   - Planned fix:
     - count SinceThrow in every fighting state
     - a due throw ignores distance and the action budget
     - Fetch, Lift, Hold and Throw get stagger armour (hits don't interrupt them)
     - a throw is due every ~8 s
     - also log the throw count in the summary
   - Then test: the log should show several `beat E throw` lines, and the video should show cars flying.

## Still open (lower priority)
- Suit turns pale lavender in direct sun. Only the camera's highlight contrast was lowered (0.4); the materials are already matte.
- About 30 hitches over 50 ms on the game and render threads. Reusing debris and props would help.
- Rhino is helpless (stagger) too often because the autopilot hits so often.

## Rules for working with me
- Fix in one pass, keep build and test loops to a minimum, and verify with the log plus video frames.
- Ask before deleting anything, before downloads, and before launching test runs. Don't publish the game.
- Never build while the game or editor is running.
- Test with one game window only.
- Don't commit unless I ask.
- UI style: white and red, no dark or purple "AI" look.
