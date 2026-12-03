# Spiderbench (Unreal Engine 5.8)

Unreal port of the Three.js Spiderbench web-swinging game (`C:\Users\ASUS\spiderbench`). Phase 1: Spider-Man, the web-swing
physics and a greybox Manhattan to tune it in.

## Open / play
1. Double-click `Spiderbench.uproject` (UE 5.8). It opens the `Greybox` map.
2. Press **Play** (Alt+P).

| Input | Keyboard / mouse | Gamepad |
|---|---|---|
| Move | WASD | Left stick |
| Look | Mouse | Right stick |
| Jump | Space | A |
| Swing (hold) | Right mouse or Left Shift | Right trigger |
| Jump off the web | Space while swinging | A while swinging |

Hold swing in the air to attach to the nearest good facade ahead; let go to fly. Hold W through the bottom of the arc to
pump and climb. Swinging again within 1.8 s of the last web builds the momentum chain (higher top speed, bigger release).

## Code (Source/Spiderbench)
- `SpiderMovementComponent` — the swing, ported from `src/player/traversal/traversal.js` (`startSwing`, `stepSwing`,
  `releaseSwing`) and `anchors.js`. A custom movement mode, integrated at 120 Hz in metres with the JS constants 1:1:
  elastic web, momentum-preserving attach, pump, climb assist, first-arc carry, facade avoidance, wall-skip.
- `SpiderCharacter` — camera, Enhanced Input (built in code, no input assets), the web strand, body lean along the web,
  and clip selection from the 84 imported animations.
- `SpiderAnimInstance` — native anim graph, no Anim Blueprint: clip layers (crossfades + the swing's low / bottom / high
  poses blended by arc phase) -> procedural body layer (web arm along the strand, legs through the arc, spine wind,
  per-swing style: classic / tuck / corkscrew / superman / reach / kick) -> Physics Control (Rigid Body With Control,
  component-space limb springs on the suit's physics asset: legs trail and whip, limbs flail after a release).
  Launch with `-NoLimbPhysics` to compare without the physics layer.
- `GreyboxCity` — procedural street grid with podium towers toward midtown, plus its own sun / sky / fog.
- `SpiderGameMode` — default pawn; spawns the city and a start point if a map has none.

## Tools
- `Tools/glb_webp_to_png.py` — repacks a `.glb`'s WebP textures as PNG (Unreal's glTF importer has no WebP).
- `Tools/import_spiderman.py`, `Tools/make_greybox_map.py` — headless setup scripts (`UnrealEditor-Cmd -run=pythonscript`).
- `Tools/ue_mcp.py` — command-line client for the editor's MCP server on `127.0.0.1:8000`.
- Test autopilot: launch with `-AutoSwing` (optional `-AutoShots -AutoQuit=45`) and it swings up and down the avenue,
  logging `SB_AUTO` lines (fps, speed, height) to the log.
