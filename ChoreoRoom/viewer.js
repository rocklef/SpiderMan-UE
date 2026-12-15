// The room you watch: renders sim.js worlds (one, or four fights at once) with posed figures, cars, webs and effects.
import * as THREE from 'three';
import { createWorld, step, K, SCENARIOS, rhinoVulnerable, rhinoWindingUp } from './sim.js';
import { loadModels, instance, play, twoBoneIK, strideSpeed, rotateChain, lookAtChain, footLock, SPIDEY_POOLS, loadCars, carInstance } from './models.js';
let CARS = [];
import { buildArena, studioEnv } from './arena.js';
let MODELS = null;
const RHINO_YAW = 0, SPIDEY_YAW = 0;   // turns each model so it faces its sim heading

// which pool of the game's clips each sim state plays: [pool, options]; a pool is a list of clip names
const RP = {
  idle: ['Idle_Loop'], loco: ['Walk_Loop', 'Jog_Fwd_Loop', 'Sprint_Loop'], guard: ['Shell_Fidget', 'Idle_Loop'], walk: ['Walk_Loop'], jog: ['Jog_Fwd_Loop'], sprint: ['Sprint_Loop'],
  wind: ['Shell', 'Crouch_Idle_Loop'], punch: ['Punch_Jab', 'Punch_Cross'], slam: ['Sword_Attack'], slam2: ['Ultimate_Start', 'Sword_Attack'],
  stunned: ['Fixing_Kneeling'], cocooned: ['Push_Loop'], tear: ['Punch_Enter', 'Ultimate_Start'], lift: ['PickUp_Table'], hold: ['Push_Loop'],
  throw: ['Punch_Cross', 'Spell_Simple_Shoot'], stagger: ['Hit_Chest', 'Hit_Head'], roar: ['Passive_OnStart', 'Punch_Enter'], entry: ['Entry', 'Punch_Enter'],
  skid: ['Jump_Land', 'Roll'], dead: ['Death01'],
};
function rhinoClip(r, w, view) {
  const turnStep = view && view.rTurning ? [['Walk_Loop'], { speed: clamp(Math.abs(view.rTurn) * 0.9, 0.6, 1.4), fade: 0.15 }] : null;   // A6: turning on the spot steps the feet
  const sp = Math.hypot(r.v.x, r.v.y);
  if (r.atk) return [[r.atk.clip], { loop: false, time: r.atk.clipTime(r.t), fade: 0.05 }];   // the sim's clip, on the sim's clock
  switch (r.state) {
    case 'Chase': case 'Fetch':
      if (w.t < 3.2 && sp < 300) return [RP.entry, { loop: false, fit: 3.2 }];
      if (sp > 60) return [RP.loco, { speed: sp / 100, match: true }];
      return turnStep || [r.guardT > 0 ? RP.guard : RP.idle];
    case 'ChargeWind': return [RP.wind, { loop: false, fit: r.dur }];
    case 'Charge': return [RP.loco, { speed: Math.hypot(r.v.x, r.v.y) / 100, match: true }];
    case 'Skid': return [RP.skid, { loop: false, fit: r.dur }];
    case 'Punch': return [RP.punch, { loop: false, fit: r.dur }];
    case 'Slam': return [r.phase > 1 ? RP.slam2 : RP.slam, { loop: false, fit: r.dur }];
    case 'Stunned': return [RP.stunned, { loop: false, rate: 1.2 }];
    case 'Cocooned': return [RP.cocooned, { rate: 1.9 }];
    case 'TearFree': return [RP.tear, { loop: false, fit: r.dur }];
    case 'Lift': return [RP.lift, { loop: false, fit: r.dur }];
    case 'Hold': return [RP.hold];
    case 'Throw': return [RP.throw, { loop: false, fit: r.dur }];
    case 'Stagger': return [[r.hitHigh ? 'Hit_Head' : 'Hit_Chest'], { loop: false, fit: r.dur * 1.4, fade: 0.04 }];
    case 'Taunt': return turnStep || [RP.guard, { fade: 0.15 }];
    case 'Leap': return r.t < 0.6 ? [['Jump_Start'], { loop: false, fit: 0.6, fade: 0.05 }] : r.t < 1.35 ? [['Jump_Loop'], { fade: 0.08 }] : [['Jump_Land'], { loop: false, fit: 0.9, fade: 0.03 }];
    case 'Roar': return [w.t < 4 ? RP.entry : RP.roar, { loop: false, fit: r.dur }];
    case 'Defeated': return [RP.dead, { loop: false }];
    default: return [RP.idle];
  }
}
function spideyClip(s, w, view) {
  const S = SPIDEY_POOLS, a = s.act, live = s.actT < s.actDur, sp = Math.hypot(s.v.x, s.v.y);
  if (s.mode === 'down') return [S.down, { loop: false }];
  if (s.mode === 'knock') return [S.flail, { loop: false }];
  if (s.mode === 'swing') {
    if (s.modeT < 0.3 || !s.anchor) return [S.swingIn, { loop: false, fit: 0.3 }];
    // the pose follows the pendulum: behind the anchor = start of the clip, under it = middle, past it = end
    const sp2 = Math.hypot(s.v.x, s.v.y) || 1, L = Math.hypot(s.p.x - s.anchor.x, s.p.y - s.anchor.y, s.p.z - s.anchor.z) || 1;
    const x = ((s.p.x - s.anchor.x) * s.v.x + (s.p.y - s.anchor.y) * s.v.y) / sp2 / L;
    return [S.swing, { loop: false, phase: clamp(0.5 + 0.5 * x / 0.8, 0.02, 0.98), fade: 0.12 }];
  }
  if (s.mode === 'zip') {   // A8: a hop up close, the straight fly pose mid-range, twirls and swirls far
    if (view.zipBand === 'hop') return [S.zipHop, { loop: false, fit: 0.55, fade: 0.06 }];
    return s.modeT < 0.25 ? [S.zipStart, { loop: false, fit: 0.25 }] : [view.zipBand === 'far' ? S.zipFar : S.zip];
  }
  if (s.mode === 'perch') return s.modeT < 0.6 ? [S.perchLand, { loop: false, fit: 0.6 }] : [S.perch];
  if (live && /^combo[1-4]$/.test(a)) return [S[a], { loop: false, fit: s.actDur * 1.6 }];
  if (live && ['kick', 'pull', 'webshot', 'throw', 'catch'].includes(a)) return [S[a], { loop: false, fit: Math.max(0.35, s.actDur * 1.3) }];
  if (s.mode === 'air' || s.mode === 'dodge') {
    if (live && ['flip', 'roll', 'jump', 'flail'].includes(a)) return [S[a], { loop: false, fit: s.actDur * 1.3 }];
    if (w.t - view.swingEndT < 1.1) return [S.release, { loop: false, fit: 1.1 }];
    const edge = K.HALF - 260;
    if (Math.abs(s.p.x) > edge || Math.abs(s.p.y) > edge) return [s.v.x * s.p.y - s.v.y * s.p.x > 0 ? S.wallL : S.wallR];
    if (s.v.z < -900) return [S.dive];
    if (Math.abs(s.v.z) < 220) return [S.apex];
    return [S.air];
  }
  if (live && a === 'land') return [S.land, { loop: false, fit: 0.5 }];
  if (live && a === 'getup') return [S.getup, { loop: false, fit: s.actDur }];
  if (sp > 80) return [S.loco, { speed: sp / 100, match: true }];
  return [Math.hypot(s.p.x - w.r.p.x, s.p.y - w.r.p.y) < 1100 ? S.ready : S.idle];
}

const $ = id => document.getElementById(id);
const P = p => new THREE.Vector3(p.x / 100, p.z / 100, p.y / 100);      // sim cm (Z up) -> metres (Y up)
const YAW = yaw => Math.PI / 2 - yaw;                                    // local +Z faces the sim heading
const clamp = (x, a, b) => Math.max(a, Math.min(b, x));

// ---------------------------------------------------------------- UI state
const qs = new URLSearchParams(location.search);
for (const [k, v] of Object.entries(SCENARIOS)) $('scenario').add(new Option(v.label, k));
$('scenario').value = qs.get('scenario') || 'brawl';
$('seed').value = qs.get('seed') || 1;
if (qs.get('skill')) $('skill').value = qs.get('skill');
let paused = false, stepOnce = false, speed = 1, slowFx = true, grid = qs.get('grid') === '1';

const renderer = new THREE.WebGLRenderer({ antialias: true });
const MOBILE = document.documentElement.classList.contains('m'), BAR = () => MOBILE ? 0 : 46;   // phones: no top bar, the room fills the screen
renderer.setPixelRatio(Math.min(devicePixelRatio, MOBILE ? 1.25 : 1.5));
renderer.shadowMap.enabled = true;
renderer.shadowMap.type = THREE.PCFShadowMap;
renderer.toneMapping = THREE.ACESFilmicToneMapping; renderer.toneMappingExposure = 0.8;
renderer.setScissorTest(true);
document.body.appendChild(renderer.domElement);

// ---------------------------------------------------------------- shared materials and geometry
const M = c => new THREE.MeshStandardMaterial({ color: c, roughness: 0.7, metalness: 0.05 });
const MAT = {
  red: M(0xc8202a), blue: M(0x2348b8), eye: new THREE.MeshStandardMaterial({ color: 0xffffff, emissive: 0x777777 }),
  rhino: M(0x7f858c), plate: new THREE.MeshStandardMaterial({ color: 0x5e646b, roughness: 0.45, metalness: 0.35 }), horn: M(0xe9e1cc),
  floor: M(0xc9ccd0), wall: M(0xe4e1db), pillar: M(0xb9b6b0), tyre: M(0x1b1b1b), glass: new THREE.MeshStandardMaterial({ color: 0x2b3a48, roughness: 0.15, metalness: 0.4 }),
  debris: M(0x9a968f), web: new THREE.MeshStandardMaterial({ color: 0xffffff, roughness: 0.9, transparent: true, opacity: 0.92 }),
};
const box = (w, h, d, m) => { const o = new THREE.Mesh(new THREE.BoxGeometry(w, h, d), m); o.castShadow = true; o.receiveShadow = true; return o; };
const cap = (r, l, m) => { const o = new THREE.Mesh(new THREE.CapsuleGeometry(r, l, 4, 10), m); o.castShadow = true; return o; };
const sph = (r, m) => { const o = new THREE.Mesh(new THREE.SphereGeometry(r, 16, 12), m); o.castShadow = true; return o; };

// ---------------------------------------------------------------- figures: a jointed rig posed by named poses
function limb(parent, len, rad, m, at) {
  const j = new THREE.Group(); j.position.copy(at); parent.add(j);
  const seg = cap(rad, Math.max(0.01, len - rad * 2), m); seg.position.y = -len / 2; j.add(seg);
  return j;
}
function makeRig(kind) {
  const S = kind === 'rhino';
  const d = S
    ? { leg: 1.25, thigh: 0.62, shin: 0.63, torso: 0.95, wide: 0.62, arm: 0.6, fore: 0.6, legR: 0.17, armR: 0.16, head: 0.3, mt: MAT.rhino, ml: MAT.rhino, ma: MAT.rhino, mf: MAT.rhino }
    : { leg: 0.88, thigh: 0.44, shin: 0.44, torso: 0.6, wide: 0.22, arm: 0.3, fore: 0.3, legR: 0.07, armR: 0.055, head: 0.13, mt: MAT.red, ml: MAT.blue, ma: MAT.blue, mf: MAT.red };
  const root = new THREE.Group();
  const flip = new THREE.Group(); root.add(flip);                 // whole-body flips spin round the hips
  const hips = new THREE.Group(); hips.position.y = d.leg; flip.add(hips);
  const pelvis = box(d.wide * 1.6, 0.22 * (S ? 1.4 : 1), d.wide * 0.9, d.ml); hips.add(pelvis);
  const spine = new THREE.Group(); spine.position.y = 0.08; hips.add(spine);
  const chest = new THREE.Group(); chest.position.y = d.torso * 0.45; spine.add(chest);
  const torso = S ? cap(d.wide * 0.95, d.torso * 0.55, d.mt) : cap(d.wide * 0.95, d.torso * 0.5, d.mt);
  torso.scale.set(S ? 1.25 : 1.15, 1, S ? 0.9 : 0.7); torso.position.y = -d.torso * 0.12; chest.add(torso);
  const neck = new THREE.Group(); neck.position.y = d.torso * 0.42; chest.add(neck);
  const head = new THREE.Group(); head.position.y = d.head * 0.9; neck.add(head);
  const skull = sph(d.head, S ? MAT.plate : MAT.red); skull.scale.set(1, 1.12, 1); head.add(skull);
  if (S) {
    const horn = new THREE.Mesh(new THREE.ConeGeometry(0.09, 0.42, 12), MAT.horn); horn.rotation.x = Math.PI / 2 - 0.5; horn.position.set(0, 0.06, d.head * 1.05); horn.castShadow = true; head.add(horn);
    const horn2 = new THREE.Mesh(new THREE.ConeGeometry(0.05, 0.18, 10), MAT.horn); horn2.rotation.x = Math.PI / 2 - 0.9; horn2.position.set(0, 0.2, d.head * 0.85); head.add(horn2);
    for (const sx of [-1, 1]) { const sh = sph(0.3, MAT.plate); sh.scale.set(1.1, 0.8, 1); sh.position.set(sx * d.wide * 1.15, d.torso * 0.32, 0); chest.add(sh); }
    const belly = box(d.wide * 1.3, d.torso * 0.5, 0.12, MAT.plate); belly.position.set(0, -d.torso * 0.15, d.wide * 0.78); chest.add(belly);
  } else {
    for (const sx of [-1, 1]) { const e = sph(0.04, MAT.eye); e.scale.set(1.3, 0.8, 0.4); e.position.set(sx * 0.055, 0.02, d.head * 0.92); e.rotation.y = sx * 0.4; head.add(e); }
  }
  const J = { root, flip, hips, spine, chest, neck, head };
  for (const [sx, n] of [[1, 'L'], [-1, 'R']]) {
    const sh = limb(chest, d.arm, d.armR, d.ma, new THREE.Vector3(sx * (d.wide * 1.25 + d.armR), d.torso * 0.32, 0));
    const el = limb(sh, d.fore, d.armR * 0.9, d.mf, new THREE.Vector3(0, -d.arm, 0));
    const hand = sph(d.armR * 1.25, d.mf); hand.position.y = -d.fore; el.add(hand);
    const hp = limb(hips, d.thigh, d.legR, d.ml, new THREE.Vector3(sx * d.wide * 0.55, -0.05, 0));
    const kn = limb(hp, d.shin, d.legR * 0.9, S ? d.ml : MAT.red, new THREE.Vector3(0, -d.thigh, 0));
    const foot = box(d.legR * 2.1, d.legR, d.legR * 3.4, S ? MAT.plate : MAT.red); foot.position.set(0, -d.shin, d.legR * 0.8); kn.add(foot);
    Object.assign(J, { ['sh' + n]: sh, ['el' + n]: el, ['hp' + n]: hp, ['kn' + n]: kn, ['hand' + n]: hand });
  }
  root.userData = { J, cur: {}, leg: d.leg };
  return root;
}
// a pose: angles in radians, "forward" positive (arms/legs raise forwards, elbows/knees bend naturally)
const KEYS = ['lift', 'lean', 'roll', 'spine', 'twist', 'head', 'shL', 'shR', 'abL', 'abR', 'elL', 'elR', 'hpL', 'hpR', 'knL', 'knR'];
function applyPose(rig, want, dt, rate) {
  const { J, cur, leg } = rig.userData, k = 1 - Math.exp(-rate * dt);
  for (const key of KEYS) { const t = want[key] || 0; cur[key] = cur[key] === undefined ? t : cur[key] + (t - cur[key]) * k; }
  const c = cur;
  J.hips.position.y = leg + c.lift; J.hips.rotation.set(c.lean, 0, c.roll);
  J.spine.rotation.set(c.spine, c.twist, 0); J.head.rotation.set(c.head, 0, 0);
  J.shL.rotation.set(-c.shL, 0, c.abL); J.shR.rotation.set(-c.shR, 0, -c.abR);
  J.elL.rotation.set(-c.elL, 0, 0); J.elR.rotation.set(-c.elR, 0, 0);
  J.hpL.rotation.set(-c.hpL, 0, 0); J.hpR.rotation.set(-c.hpR, 0, 0);
  J.knL.rotation.set(c.knL, 0, 0); J.knR.rotation.set(c.knR, 0, 0);
}
const run = (ph, amp, lean) => {   // a run cycle
  const s = Math.sin(ph), c = Math.cos(ph);
  return { lean, spine: 0.1, shL: -s * amp, shR: s * amp, elL: 0.9, elR: 0.9, hpL: s * amp, hpR: -s * amp, knL: 0.3 + Math.max(0, -c) * amp * 1.4, knR: 0.3 + Math.max(0, c) * amp * 1.4, lift: -Math.abs(s) * 0.04, abL: 0.12, abR: 0.12 };
};
function rhinoPose(r, w, cyc) {
  const t = r.t, sp = Math.hypot(r.v.x, r.v.y);
  switch (r.state) {
    case 'ChargeWind': return { lift: -0.25, lean: 0.55, spine: 0.25, head: 0.5, shL: -0.6, shR: -0.6, elL: 1.2, elR: 1.2, hpL: 0.9, hpR: 0.4, knL: 1.3, knR: 0.8, abL: 0.35, abR: 0.35, roll: Math.sin(t * 30) * 0.03 };
    case 'Charge': return { ...run(cyc * 1.6, 1.0, 0.75), spine: 0.3, head: 0.55, shL: -0.3, shR: -0.3, elL: 1.6, elR: 1.6 };
    case 'Punch': { const a = t / r.hitAt; return a < 1 ? { lean: -0.1, twist: 0.6 * a, shR: -0.3, elR: 2.0, shL: 0.4, elL: 1.2, hpL: 0.3, knL: 0.3, knR: 0.2 } : { lean: 0.25, twist: -0.5, shR: 1.55, abR: 0.1, elR: 0.05, shL: -0.3, elL: 1.3, hpL: 0.5, knL: 0.4, hpR: -0.2 }; }
    case 'Slam': { const a = t / r.hitAt; return a < 1 ? { lean: -0.25, spine: -0.2, head: -0.2, shL: 2.9, shR: 2.9, elL: 0.3, elR: 0.3, lift: 0.05, abL: -0.1, abR: -0.1 } : { lean: 0.7, spine: 0.4, head: 0.3, shL: 0.9, shR: 0.9, elL: 0.2, elR: 0.2, lift: -0.35, hpL: 1.0, hpR: 1.0, knL: 1.4, knR: 1.4 }; }
    case 'Stunned': return { lift: -0.55, lean: 0.35, roll: Math.sin(t * 2.2) * 0.12, spine: 0.3, head: 0.5 + Math.sin(t * 3) * 0.2, hpL: 1.4, knL: 1.6, hpR: -0.1, knR: 2.3, shL: 0.3, shR: 0.1, elL: 0.8, elR: 0.4, abL: 0.3, abR: 0.2 };
    case 'Cocooned': { const j = Math.sin(t * 25) * 0.05 * (1 + t / r.dur * 2); return { lift: -0.1, roll: j, twist: j * 2, shL: 0.05, shR: 0.05, abL: -0.05, abR: -0.05, elL: 0.6, elR: 0.6, head: 0.2 + j, hpL: 0.05, hpR: 0.05 }; }
    case 'TearFree': { const a = clamp(t / 0.35, 0, 1); return { lean: -0.35 * a, spine: -0.3 * a, head: -0.5 * a, shL: 1.2 * a, shR: 1.2 * a, abL: 1.3 * a, abR: 1.3 * a, elL: 0.3, elR: 0.3, hpL: 0.3, knL: 0.4 }; }
    case 'Fetch': return run(cyc * 1.2, 0.8, 0.25);
    case 'Lift': { const a = clamp(t / 0.9, 0, 1); return { lift: -0.3 * (1 - a), lean: 0.3 * (1 - a), shL: 1.0 + 1.9 * a, shR: 1.0 + 1.9 * a, elL: 0.6, elR: 0.6, hpL: 0.8 * (1 - a), hpR: 0.8 * (1 - a), knL: 1.2 * (1 - a), knR: 1.2 * (1 - a) }; }
    case 'Hold': return { lean: -0.15, spine: -0.15, shL: 2.9, shR: 2.9, elL: 0.5, elR: 0.5, abL: 0.1, abR: 0.1, hpL: 0.3, knL: 0.2, hpR: -0.2 };
    case 'Throw': { const a = clamp(t / 0.3, 0, 1); return { lean: 0.5 * a, spine: 0.3 * a, shL: 2.9 - 1.6 * a, shR: 2.9 - 1.6 * a, elL: 0.2, elR: 0.2, hpL: 0.6, knL: 0.6, hpR: -0.3 }; }
    case 'Stagger': return { lean: -0.4, spine: -0.3, head: -0.4, shL: 0.6, shR: 0.4, abL: 0.6, abR: 0.6, elL: 0.6, elR: 0.6, hpL: -0.2, hpR: 0.4, knR: 0.4 };
    case 'Roar': return { lean: -0.2, spine: -0.35, head: -0.6, shL: 0.5, shR: 0.5, abL: 1.0, abR: 1.0, elL: 1.4, elR: 1.4, hpL: 0.25, hpR: 0.25, knL: 0.3, knR: 0.3, lift: -0.08 };
    case 'Skid': return { lean: -0.35, shL: 0.4, shR: 0.4, abL: 0.5, abR: 0.5, hpL: 0.7, knL: 0.8, hpR: -0.3 };
    case 'Defeated': return { lift: -1.0, lean: -1.45, head: -0.2, shL: 1.5, shR: 1.2, abL: 0.6, abR: 0.8, hpL: 0.2, hpR: 0.1 };
    default:
      if (sp > 80) return run(cyc * (sp > 700 ? 1.2 : 0.8), sp > 700 ? 0.8 : 0.45, sp > 700 ? 0.3 : 0.1);
      return { lift: -0.04 + Math.sin(cyc * 0.3) * 0.02, lean: 0.12, shL: 0.2, shR: 0.2, abL: 0.25, abR: 0.25, elL: 0.6, elR: 0.6, hpL: 0.15, hpR: 0.15, knL: 0.2, knR: 0.2, head: 0.1 };
  }
}
function spideyPose(s, w, cyc) {
  const a = s.act, t = s.actT, sp = Math.hypot(s.v.x, s.v.y);
  if (s.mode === 'down') return { lift: -0.75, lean: -1.5, shL: 1.2, shR: 0.4, abL: 0.6, abR: 0.9, hpL: 0.4, knL: 0.6 };
  if (s.mode === 'knock') return { lean: -0.6, spine: -0.4, shL: 2.2, shR: 1.0, abL: 0.9, abR: 1.1, elL: 0.5, hpL: 0.8, knL: 1.2, hpR: -0.3, knR: 0.5, head: -0.4 };
  if (s.mode === 'swing') return { lean: -0.1, shR: 3.0, abR: 0.1, elR: 0.1, shL: 0.6, abL: 0.6, elL: 1.2, hpL: 0.5 + Math.sin(cyc) * 0.1, hpR: 0.3, knL: 0.8, knR: 0.5, head: -0.1 };
  if (s.mode === 'zip') return { lean: 1.3, spine: 0.1, head: -0.9, shL: 2.9, shR: 2.9, elL: 0.05, elR: 0.05, hpL: -0.1, hpR: 0.1, knL: 0.3, knR: 0.6 };
  if (s.mode === 'perch') return { lift: -0.5, lean: 0.7, spine: 0.25, head: -0.6, shL: 0.9, shR: 0.4, elL: 0.6, abR: 0.5, hpL: 1.8, hpR: 1.5, knL: 2.4, knR: 2.5 };
  switch (a) {
    case 'webshot': return { lean: 0.05, twist: -0.3, shR: 1.5, elR: 0.0, abR: 0.05, shL: 0.5, elL: 1.4, hpL: 0.5, knL: 0.6, knR: 0.4, lift: -0.15 };
    case 'pull': return { lean: -0.35, spine: -0.2, shL: 0.8, shR: 0.9, elL: 1.6, elR: 1.6, hpL: 0.7, knL: 0.8, hpR: -0.3, knR: 0.3, lift: -0.2 };
    case 'catch': return { lean: -0.2, shL: 1.9, shR: 1.9, elL: 0.6, elR: 0.6, abL: 0.3, abR: 0.3, hpL: 0.5, knL: 0.7, knR: 0.5, lift: -0.2 };
    case 'throw': return { lean: 0.45, twist: 0.4, shL: 1.4, shR: 1.6, elL: 0.2, elR: 0.2, hpL: 0.6, knL: 0.4, hpR: -0.4 };
    case 'combo1': return { lean: -0.3, twist: 0.4, shL: 0.6, shR: 0.3, abL: 0.6, abR: 0.6, elL: 1.4, elR: 1.4, hpR: 1.9 * Math.min(1, t / 0.12), knR: 0.2, hpL: -0.2 };
    case 'combo2': return { lean: -0.3, twist: -0.4, shL: 0.3, shR: 0.6, abL: 0.6, abR: 0.6, elL: 1.4, elR: 1.4, hpL: 1.9 * Math.min(1, t / 0.12), knL: 0.2, hpR: -0.2 };
    case 'combo3': return { lean: -0.2, shL: 1.0, shR: 1.0, abL: 0.8, abR: 0.8, hpL: 1.6, hpR: 0.4, knL: 0.1, knR: 1.6 };
    case 'combo4': case 'kick': return { lean: -0.6, spine: -0.2, shL: 0.4, shR: 0.4, abL: 1.0, abR: 1.0, hpL: 1.7, hpR: 1.7, knL: 0.1, knR: 0.1, head: 0.3 };
    case 'jump': return { shL: 1.2, shR: 1.2, abL: 0.6, abR: 0.6, hpL: 1.2, hpR: 1.0, knL: 1.8, knR: 1.6 };
    case 'getup': return { lift: -0.4, lean: 0.6, hpL: 1.4, knL: 2.0, hpR: 0.3, knR: 1.6, shL: 0.4, shR: 0.4 };
    case 'land': return { lift: -0.35, lean: 0.5, hpL: 1.2, hpR: 1.0, knL: 1.8, knR: 1.6, shL: 0.3, shR: -0.2, abL: 0.8, abR: 0.9, elL: 0.5 };
    case 'flail': return { lean: -0.4, shL: 2.4, shR: 1.4, abL: 1, abR: 1, hpL: 0.9, knL: 1.4 };
  }
  if (s.mode === 'air' || s.mode === 'dodge') return { shL: 0.6, shR: 0.6, abL: 0.9, abR: 0.9, elL: 0.8, elR: 0.8, hpL: 1.3, hpR: 1.1, knL: 1.9, knR: 1.7, head: 0.2 };
  if (sp > 80) return run(cyc * 1.5, 0.9, 0.35);
  return { lift: -0.22, lean: 0.35, spine: 0.15, head: -0.3, shL: 0.5, shR: 0.3, abL: 0.5, abR: 0.6, elL: 1.4, elR: 1.0, hpL: 0.9, hpR: 0.5, knL: 1.3, knR: 0.9 };
}
// whole-body flips for dodges, swing releases and the third kick
function flipAngle(s) {
  if (s.act === 'flip' || (s.act === 'combo3')) return clamp(s.actT / (s.actDur || 0.5), 0, 1) * Math.PI * 2;
  if (s.act === 'roll') return clamp(s.actT / 0.45, 0, 1) * Math.PI * 2;
  return 0;
}

// ---------------------------------------------------------------- cars
function makeCar(c) {
  const g = new THREE.Group(), body = new THREE.Group(); g.add(body);
  if (CARS.length) {   // the game's own cars: vans for the bigger slots, the yellow cab and the police car keep their livery
    const tpl = CARS[c.id % CARS.length];
    const livery = /vehicle1[23]/.test(tpl.name);
    body.add(carInstance(tpl, livery ? null : c.color));
    body.position.y = -0.75; g.userData.paint = null; return g;
  }
  const paint = M(c.color);
  const b = box(1.86, 0.62, 4.4, paint); b.position.y = 0.55; body.add(b);
  const cab = box(1.6, 0.5, 2.2, paint); cab.position.set(0, 1.1, -0.2); body.add(cab);
  const gl = box(1.62, 0.36, 2.0, MAT.glass); gl.position.set(0, 1.1, -0.2); body.add(gl);
  for (const [x, z] of [[-0.9, 1.35], [0.9, 1.35], [-0.9, -1.35], [0.9, -1.35]]) {
    const w = new THREE.Mesh(new THREE.CylinderGeometry(0.34, 0.34, 0.26, 14), MAT.tyre); w.rotation.z = Math.PI / 2; w.position.set(x, 0.34, z); w.castShadow = true; body.add(w);
  }
  body.position.y = -0.75;   // sim car position is its centre of mass
  g.userData.paint = paint;
  return g;
}

// ---------------------------------------------------------------- one view = one world + its scene
class View {
  constructor(opts) {
    this.opts = opts;
    this.scene = new THREE.Scene();
    this.scene.background = new THREE.Color(0xdfe2e5);
    this.cam = new THREE.PerspectiveCamera(50, 1, 0.1, 400);
    this.camYaw = 0; this.camYawOff = 0; this.zoom = 1; this.shake = 0; this.punch = 0; this.shakeDir = new THREE.Vector3(1, 0, 0); this.kicks = []; this.feetR = {}; this.feetS = {}; this.gripW = 0;
    this.el = document.createElement('div'); this.el.className = 'view'; document.body.appendChild(this.el);
    this.el.innerHTML = `<div class="tag"><div class="row"><span class="nm">RHINO</span><div class="hp"><i></i></div><span class="st r"></span></div>
      <div class="row"><span class="nm s">SPIDEY</span><div class="hp s"><i></i></div><span class="st s"></span></div><div class="meta"></div></div>
      <div class="banner"></div><div class="feed"></div>`;
    this.q = sel => this.el.querySelector(sel);
    this.reset(opts);
  }
  reset(opts) {
    this.opts = opts;
    this.w = createWorld(opts);
    this.acc = 0; this.evI = 0; this.overT = 0; this.feed = [];
    const sc = this.scene; while (sc.children.length) sc.remove(sc.children[0]);
    sc.environment = studioEnv(renderer); sc.environmentIntensity = 0.35;
    this.arena = buildArena(sc, K, this.w);
    this.pillars = this.arena.pillars;
    this.cars = new Map();
    this.rRig = MODELS ? instance(MODELS.rhino, RHINO_YAW) : makeRig('rhino'); sc.add(this.rRig);
    this.sRig = MODELS ? instance(MODELS.spidey, SPIDEY_YAW) : makeRig('spidey'); sc.add(this.sRig);
    this.rKey = this.sKey = ''; this.swingEndT = -9; this.prevMode = '';
    // web lines, the aim line, the cocoon
    const lineMat = new THREE.LineBasicMaterial({ color: 0xffffff });
    this.web = new THREE.Line(new THREE.BufferGeometry().setFromPoints([new THREE.Vector3(), new THREE.Vector3()]), lineMat); this.web.frustumCulled = false; sc.add(this.web);
    this.rope = new THREE.Line(new THREE.BufferGeometry().setFromPoints([new THREE.Vector3(), new THREE.Vector3()]), lineMat); this.rope.frustumCulled = false; sc.add(this.rope);
    this.aim = new THREE.Line(new THREE.BufferGeometry().setFromPoints([new THREE.Vector3(), new THREE.Vector3()]), new THREE.LineDashedMaterial({ color: 0xd01f1f, dashSize: 0.6, gapSize: 0.35 })); this.aim.frustumCulled = false; sc.add(this.aim);
    this.aimRing = new THREE.Mesh(new THREE.RingGeometry(1.3, 1.6, 40), new THREE.MeshBasicMaterial({ color: 0xd01f1f, transparent: true, opacity: 0.8, side: THREE.DoubleSide })); this.aimRing.rotation.x = -Math.PI / 2; sc.add(this.aimRing);
    this.cocoon = new THREE.Group(); sc.add(this.cocoon);
    for (let i = 0; i < 9; i++) {
      const t = new THREE.Mesh(new THREE.TorusGeometry(0.95 - Math.abs(i - 4) * 0.06, 0.035, 6, 30), MAT.web);
      t.position.y = 0.4 + i * 0.27; t.rotation.x = Math.PI / 2 + Math.sin(i * 2.3) * 0.35; t.rotation.y = i * 0.7; this.cocoon.add(t);
    }
    this.wrap = new THREE.Mesh(new THREE.CylinderGeometry(0.9, 0.8, 2.6, 18, 1, true), new THREE.MeshStandardMaterial({ color: 0xffffff, transparent: true, opacity: 0.45, roughness: 1, side: THREE.DoubleSide }));
    this.wrap.position.y = 1.45; this.cocoon.add(this.wrap);
    // telegraphs: what Rhino is about to do, drawn on the floor while he winds up
    const tmat = () => new THREE.MeshBasicMaterial({ color: 0xd01f1f, transparent: true, opacity: 0, depthWrite: false, side: THREE.DoubleSide });
    this.tele = {
      arc: new THREE.Mesh(new THREE.RingGeometry(1.2, 5.2, 32, 1, -Math.PI / 4, Math.PI / 2), tmat()),   // a swing's reach
      ring: new THREE.Mesh(new THREE.RingGeometry(8.9, 9.5, 64), tmat()),                                   // a slam's shockwave edge
      disc: new THREE.Mesh(new THREE.CircleGeometry(9.5, 64), tmat()),
      lane: new THREE.Mesh(new THREE.PlaneGeometry(2.6, 1), tmat()),                                         // a charge's lane
      sense: new THREE.Mesh(new THREE.RingGeometry(0.28, 0.4, 24), new THREE.MeshBasicMaterial({ color: 0xffffff, transparent: true, opacity: 0, depthWrite: false })),
    };
    for (const k of ['arc', 'ring', 'disc', 'lane']) { const m = this.tele[k]; m.rotation.x = -Math.PI / 2; m.renderOrder = 2; sc.add(m); }
    this.tele.lane.geometry.translate(0, 0.5, 0);
    sc.add(this.tele.sense);
    this.fx = [];
    this.debrisGeo = new THREE.BoxGeometry(1, 1, 1);
    this.camTarget = new THREE.Vector3(); this.camPos = null;
    this.feedEl = this.q('.feed'); this.feedEl.style.display = grid ? 'none' : '';
  }
  setRect(x, y, w, h) {
    Object.assign(this.el.style, { left: x + 'px', top: (y + BAR()) + 'px', width: w + 'px', height: h + 'px' });
    this.rect = { x, y, w, h }; this.cam.aspect = w / h; this.cam.updateProjectionMatrix();
  }
  simulate(realDt) {
    const w = this.w;
    if (w.over) { this.overT += realDt; if (grid && this.overT > 3) this.reset({ ...this.opts, seed: this.opts.seed + 4 }); return; }
    if (paused && !stepOnce) return;
    const dil = slowFx ? w.slow : 1;
    this.acc += stepOnce ? K.DT : Math.min(realDt * speed * dil, 0.25);
    while (this.acc >= K.DT) { step(w, K.DT); this.acc -= K.DT; }
  }
  events() {
    const w = this.w;
    if (this.evI > w.events.length) this.evI = 0;
    for (; this.evI < w.events.length; this.evI++) {
      const e = w.events[this.evI];
      switch (e.type) {
        case 'shake': this.shake = Math.min(1.5, this.shake + e.k * 0.6); break;
        case 'rhinoHit': {   // the blow's direction drives the spine kick and the camera shake
          const from = P(e.from), at = P(w.r.p), dir = at.clone().sub(from).setY(0).normalize();
          this.kicks.push({ who: 'r', dir, amp: e.heavy ? 0.35 : 0.16, t: 0 }); this.shakeDir.copy(dir); if (e.d >= 60) this.punch = 1;
          break;
        }
        case 'leap': this.leapAt = P(e.at); break;
        case 'debris': this.spawnDebris(P(e.p), e.n); break;
        case 'shockwave': this.spawnRing(P(e.p), e.r / 100); break;
        case 'tear': this.spawnShards(P(e.p)); break;
        case 'pillarBreak': this.pillars.forEach((m, i) => { if (!this.w.pillars[i].alive) { m.scale.y = 0.22; } }); break;
        case 'banner': this.banner(e.text); this.note(e.text); break;
        case 'note': this.note(e.text); break;
        case 'spideyHit': {
          this.note(`Spidey hit: ${e.what}`);
          const dir = new THREE.Vector3(e.push.x, 0, e.push.y).normalize();
          this.kicks.push({ who: 's', dir, amp: e.heavy ? 0.5 : 0.28, t: 0 }); this.shakeDir.copy(dir); if (e.heavy) this.punch = 1;
          break;
        }
        case 'dodge': if (e.why) this.note(`dodge (${e.why})`); break;
        case 'swing': this.note(`swing away (${e.why})`); break;
      }
    }
    // the sim trims its event list: keep our index valid
    if (w.events.length >= 300) { w.events.splice(0, w.events.length); this.evI = 0; }
  }
  note(text) {
    if (grid) return;
    this.feed.unshift(`<em>${this.w.t.toFixed(1)}s</em>${text}`); this.feed.length = Math.min(this.feed.length, 12);
    this.feedEl.innerHTML = this.feed.map(f => `<div>${f}</div>`).join('');
  }
  banner(text) { const b = this.q('.banner'); b.textContent = text; b.style.opacity = 1; b.style.fontSize = (grid ? 18 : 34) + 'px'; this.bannerT = 1.4; }
  spawnDebris(at, n) {
    for (let i = 0; i < n && this.fx.length < 260; i++) {
      const m = new THREE.Mesh(this.debrisGeo, MAT.debris), s = 0.08 + Math.random() * 0.22;
      m.scale.set(s, s * 0.7, s); m.position.copy(at).add(new THREE.Vector3((Math.random() - .5) * .6, Math.random() * .5, (Math.random() - .5) * .6)); m.castShadow = true;
      this.scene.add(m);
      this.fx.push({ m, v: new THREE.Vector3((Math.random() - .5) * 9, 3 + Math.random() * 7, (Math.random() - .5) * 9), life: 2.5, spin: Math.random() * 10 });
    }
  }
  spawnShards(at) {
    for (let i = 0; i < 40; i++) {
      const m = new THREE.Mesh(this.debrisGeo, MAT.web); m.scale.set(0.04, 0.6, 0.04); m.position.copy(at);
      this.scene.add(m);
      const d = new THREE.Vector3(Math.random() - .5, Math.random() * .7, Math.random() - .5).normalize();
      this.fx.push({ m, v: d.multiplyScalar(10 + Math.random() * 8), life: 1.2, spin: 8 });
    }
  }
  spawnRing(at, r) {
    const m = new THREE.Mesh(new THREE.RingGeometry(0.9, 1, 48), new THREE.MeshBasicMaterial({ color: 0xffffff, transparent: true, opacity: 0.8, side: THREE.DoubleSide }));
    m.rotation.x = -Math.PI / 2; m.position.copy(at); m.position.y = 0.05; this.scene.add(m);
    this.fx.push({ m, ring: r, life: 0.6, t: 0 });
  }
  render(dt) {
    const w = this.w, r = w.r, s = w.s, sc = this.scene;
    this.events();
    const cyc = performance.now() / 1000 * 9;
    // figures
    this.rRig.position.copy(P(r.p)); this.rRig.position.y += (r.hz || 0) / 100; this.rRig.rotation.y = YAW(r.yaw);
    this.sRig.position.copy(P(s.p)); this.sRig.rotation.y = YAW(s.yaw);
    const adt = paused && !this.stepped ? 0 : w.freezeT > 0 ? 0 : dt * speed * (slowFx ? w.slow : 1);   // hitstop freezes the bodies too
    this.stepped = false;
    if (this.rRig.userData.model) {
      // each new performance of a move draws a clip from its pool (seeded by when it started, so replays match)
      const drive = (rig, [pool, o = {}], key, keyName) => {
        if (!pool || !pool.length) return;
        const restart = this[keyName] !== key;
        let name = this[keyName + 'N'];
        if (o.match) {   // motion matching, in small: the loop whose measured stride is closest to the real speed (15% stickiness)
          const def = rig.userData.def, feet = rig === this.rRig ? ['LeftFoot', 'RightFoot'] : ['foot_l', 'foot_r'];
          const cost = n => { if (!def.clips.has(n)) { def.request(n); return Infinity; } const cs = strideSpeed(def, n, feet); return cs > 0.2 ? Math.abs(Math.log(o.speed / cs)) - (n === name ? 0.15 : 0) : Infinity; };
          const best = pool.reduce((a, n) => cost(n) < cost(a) ? n : a, pool[0]);
          if (cost(best) < Infinity) { name = best; this[keyName + 'N'] = name; this[keyName] = key; play(rig, name, { rate: clamp(o.speed / strideSpeed(def, name, feet), 0.6, 1.6), fade: 0.25 }); return; }
        }
        if (restart || !pool.includes(name)) {
          let h = 2166136261; for (const ch of key) h = Math.imul(h ^ ch.charCodeAt(0), 16777619);
          const recent = this[keyName + 'R'] || (this[keyName + 'R'] = []);   // A9: never one of the last two picks again
          const fresh = pool.filter(n => !recent.includes(n)), cand = fresh.length ? fresh : pool;
          name = cand[(h >>> 0) % cand.length];
          const def = rig.userData.def;
          if (!def.clips.has(name)) { def.request(name); name = cand.find(n => def.clips.has(n)) || pool.find(n => def.clips.has(n)) || name; }
          if (pool.length > 1) { recent.push(name); if (recent.length > Math.min(2, pool.length - 1)) recent.shift(); }
          this[keyName + 'N'] = name;
        }
        this[keyName] = key;
        const def = rig.userData.def.clips.get(name);
        if (o.phase !== undefined && def) o.time = o.phase * def.duration;
        let rate = o.time !== undefined ? 0 : o.fit && def ? def.duration / o.fit : (o.rate || 1);
        if (o.speed !== undefined && def) {   // stride matching: play at the rate that makes the planted foot keep pace with the ground
          const cs = strideSpeed(rig.userData.def, name, rig === this.rRig ? ['LeftFoot', 'RightFoot'] : ['foot_l', 'foot_r']);
          rate = cs > 0.2 ? clamp(o.speed / cs, 0.6, 1.6) : 1;
        }
        // snap into strikes and hit reactions, ease between loops
        const fade = o.fade ?? (o.loop === false ? 0.07 : 0.22);
        play(rig, name, { loop: o.loop !== false, rate, fade, restart: restart && o.loop === false });
        if (o.time !== undefined) { const act = rig.userData.actions.get(name); if (act) act.time = o.time; }
      };
      if (this.prevMode === 'swing' && s.mode !== 'swing') this.swingEndT = w.t;
      if (s.mode === 'zip' && this.prevMode !== 'zip') { const to = s.zipTo || r.p, L = Math.hypot(to.x - s.p.x, to.y - s.p.y, to.z - s.p.z); this.zipBand = L < 600 ? 'hop' : L < 1500 ? 'near' : 'far'; }
      this.prevMode = s.mode;
      let dyaw = r.yaw - (this.rYawPrev ?? r.yaw); while (dyaw > Math.PI) dyaw -= 2 * Math.PI; while (dyaw < -Math.PI) dyaw += 2 * Math.PI; this.rYawPrev = r.yaw;
      if (adt > 0) this.rTurn = (this.rTurn || 0) + (dyaw / Math.max(adt, 1e-3) - (this.rTurn || 0)) * Math.min(1, adt * 10);
      this.rTurning = Math.hypot(r.v.x, r.v.y) < 60 && Math.abs(this.rTurn || 0) > (this.rTurning ? 0.6 : 1.2);   // hysteresis
      drive(this.rRig, rhinoClip(r, w, this), r.state + ':' + Math.round(w.t * 60 - r.t * 60), 'rKey');
      const sc2 = spideyClip(s, w, this);
      drive(this.sRig, sc2, s.mode + ':' + s.act + ':' + Math.round(w.t * 60 - s.actT * 60) + ':' + Object.keys(SPIDEY_POOLS).find(k => SPIDEY_POOLS[k] === sc2[0]), 'sKey');
      this.rRig.userData.mixer.update(adt);
      this.sRig.userData.mixer.update(adt);
      // procedural layer, in order: planted feet, eyes on the opponent, hit kicks, hands on a held car (the web arm last)
      const RB = this.rRig.userData.bones, SB = this.sRig.userData.bones;
      this.rRig.updateMatrixWorld(true); this.sRig.updateMatrixWorld(true);
      const rStill = ['Chase', 'Taunt', 'Punch', 'Slam', 'Throw', 'Hold', 'ChargeWind'].includes(r.state) && Math.hypot(r.v.x, r.v.y) < 60;
      footLock(this.feetR, this.rRig, [[RB.LeftUpLeg, RB.LeftLeg, RB.LeftFoot], [RB.RightUpLeg, RB.RightLeg, RB.RightFoot]], rStill, dt);
      footLock(this.feetS, this.sRig, [[SB.thigh_l, SB.calf_l, SB.foot_l], [SB.thigh_r, SB.calf_r, SB.foot_r]], s.mode === 'ground' && Math.hypot(s.v.x, s.v.y) < 40 && !(s.actT < s.actDur), dt);
      const sHead = P(s.p); sHead.y += 1.6; const rHead = P(r.p); rHead.y += 2.6;
      const rAlert = !['Stunned', 'Cocooned', 'Defeated', 'TearFree', 'Stagger'].includes(r.state);
      this.lookR = clamp((this.lookR || 0) + (rAlert ? dt * 3 : -dt * 4), 0, rhinoWindingUp(r) || r.state === 'ChargeWind' ? 0.95 : 0.65);
      lookAtChain(this.rRig, [RB.Spine2, RB.Neck, RB.Head], [0.25, 0.3, 0.45], sHead, 70, this.lookR);
      const sAlert = s.mode === 'ground' || s.mode === 'perch';
      this.lookS = clamp((this.lookS || 0) + (sAlert ? dt * 3 : -dt * 4), 0, 0.7);
      lookAtChain(this.sRig, [SB.spine_03, SB.neck_01, SB.head], [0.2, 0.3, 0.5], rHead, 75, this.lookS);
      for (let i = this.kicks.length - 1; i >= 0; i--) {   // spine snaps away from the blow, springs back
        const k = this.kicks[i]; k.t += adt; if (k.t > 0.6) { this.kicks.splice(i, 1); continue; }
        const a = k.amp * (k.t < 0.05 ? k.t / 0.05 : Math.exp(-(k.t - 0.05) * 9) * Math.cos((k.t - 0.05) * 14));
        const axis = new THREE.Vector3().crossVectors(new THREE.Vector3(0, 1, 0), k.dir).normalize();
        const q = new THREE.Quaternion().setFromAxisAngle(axis, a);
        if (k.who === 'r') rotateChain([RB.Spine, RB.Spine1, RB.Spine2, RB.Head], [0.3, 0.3, 0.25, 0.15], q);
        else rotateChain([SB.spine_01, SB.spine_02, SB.spine_03, SB.head], [0.3, 0.3, 0.25, 0.15], q);
      }
      // a car over his head: both hands on its underside
      const holding = r.held && ['Lift', 'Hold', 'Throw'].includes(r.state);
      this.gripW = clamp(this.gripW + (holding ? dt / 0.2 : -dt / 0.15), 0, 1);
      if (holding) this.gripCar = P(r.held.p);
      if (this.gripW > 0 && this.gripCar) {
        const yawW = YAW(r.yaw), right = new THREE.Vector3(Math.cos(yawW), 0, -Math.sin(yawW));
        const base = this.gripCar.clone().add(new THREE.Vector3(0, 0.15, 0));
        twoBoneIK(RB.LeftArm, RB.LeftForeArm, RB.LeftHand, base.clone().addScaledVector(right, 0.85), this.gripW);
        twoBoneIK(RB.RightArm, RB.RightForeArm, RB.RightHand, base.clone().addScaledVector(right, -0.85), this.gripW);
      }
      // the web arm points at what it's webbing
      const B = this.sRig.userData.bones;
      let aim = null;
      if (s.carry) aim = P(s.carry.p);
      else if (s.mode === 'swing' && s.anchor) aim = P(s.anchor);
      else if (s.webT > 0 && s.webTarget) aim = P(s.webTarget);
      else if (s.act === 'throw' && s.actT < s.actDur) aim = P({ x: r.p.x, y: r.p.y, z: 170 });
      this.sRig.updateMatrixWorld(true);
      // two-bone IK on the web arm, eased in fast and out slower so it never pops
      if (aim) this.aimAt = aim;
      this.aimW = clamp((this.aimW || 0) + (aim ? dt / 0.08 : -dt / 0.15), 0, 1);
      if (this.aimAt && this.aimW > 0) twoBoneIK(B.upperarm_r, B.lowerarm_r, B.hand_r, this.aimAt, this.aimW);
    } else {
      applyPose(this.rRig, rhinoPose(r, w, cyc), dt, 12);
      applyPose(this.sRig, spideyPose(s, w, cyc), dt, 18);
      this.sRig.userData.J.flip.rotation.x = -flipAngle(s);
    }
    // cars
    for (const c of w.cars) {
      let g = this.cars.get(c.id);
      if (!g) { g = makeCar(c); sc.add(g); this.cars.set(c.id, g); }
      g.position.copy(P(c.p)); g.position.y += 0.75;
      g.rotation.set(c.pitch, YAW(c.yaw), c.roll, "YXZ");
      g.scale.y = Math.max(0.72, 1 - c.wreck * 0.05);
    }
    // web line from the hand
    const hand = new THREE.Vector3(); (this.sRig.userData.model ? this.sRig.userData.bones.hand_r : this.sRig.userData.J.handR).getWorldPosition(hand);
    let to = null;
    if (s.carry) to = P(s.carry.p);
    else if (s.webT > 0 && s.webTarget) to = P(s.webTarget);
    this.web.visible = !!to;
    if (to) this.web.geometry.setFromPoints([hand, to]);
    this.rope.visible = s.mode === 'swing' && !!s.anchor;
    if (this.rope.visible) this.rope.geometry.setFromPoints([hand, P(s.anchor)]);
    // aim line from what he holds or has thrown, and a ring where it's headed
    let aimFrom = null;
    if (r.held && (r.state === 'Hold' || r.state === 'Lift')) aimFrom = P(r.held.p);
    for (const c of w.cars) if (c.state === 'fly' && c.thrower === 1) aimFrom = P(c.p);
    this.aim.visible = this.aimRing.visible = !!aimFrom;
    if (aimFrom) {
      const at = P(s.p); at.y += 0.9;
      this.aim.geometry.setFromPoints([aimFrom, at]); this.aim.computeLineDistances();
      this.aimRing.position.set(at.x, 0.04, at.z); this.aimRing.material.opacity = 0.5 + 0.4 * Math.sin(performance.now() / 70);
    }
    // the web on him
    this.cocoon.position.copy(P(r.p)); this.cocoon.rotation.y = YAW(r.yaw);
    const rings = r.state === 'Cocooned' ? 9 : Math.floor(r.web / 12);
    this.cocoon.children.forEach((m, i) => { if (m !== this.wrap) m.visible = i < rings; });
    this.wrap.visible = r.state === 'Cocooned';
    if (this.wrap.visible) this.wrap.scale.setScalar(1 + Math.sin(r.t * 25) * 0.015 * (1 + r.t));
    // telegraphs
    {
      const T = this.tele, wind = rhinoWindingUp(r), k = wind ? clamp(r.t / r.hitAt, 0, 1) : 0;
      const at = P(r.p), yaw = YAW(r.yaw);
      for (const m of [T.arc, T.ring, T.disc, T.lane]) m.material.opacity = 0;
      if (wind && r.state === 'Punch') { T.arc.position.set(at.x, 0.03, at.z); T.arc.rotation.z = yaw - Math.PI / 2; T.arc.material.opacity = 0.15 + 0.45 * k; }
      if (wind && r.state === 'Slam') {
        const c = at.clone().add(new THREE.Vector3(Math.sin(yaw) * 2, 0, Math.cos(yaw) * 2));
        T.ring.position.set(c.x, 0.03, c.z); T.disc.position.set(c.x, 0.025, c.z);
        T.ring.material.opacity = 0.35 + 0.5 * k; T.disc.material.opacity = 0.12 * k;
      }
      if (r.state === 'Leap' && r.t < 1.35 && this.leapAt) {
        const c = P(r.leapTo || r.p);
        T.ring.scale.setScalar(15 / 9.5); T.disc.scale.setScalar(15 / 9.5);
        T.ring.position.set(c.x, 0.03, c.z); T.disc.position.set(c.x, 0.025, c.z);
        const kk = clamp(r.t / 1.35, 0, 1); T.ring.material.opacity = 0.4 + 0.5 * kk; T.disc.material.opacity = 0.1 + 0.15 * kk;
      } else if (r.state === 'Slam') { T.ring.scale.setScalar(1); T.disc.scale.setScalar(1); }
      if (r.state === 'ChargeWind') {
        const to = P(s.mode === 'perch' && s.perch ? s.perch.p : s.p), L = Math.max(4, Math.hypot(to.x - at.x, to.z - at.z) + 4);
        T.lane.position.set(at.x, 0.03, at.z); T.lane.scale.y = L; T.lane.rotation.z = Math.atan2(to.x - at.x, to.z - at.z) - Math.PI;
        T.lane.material.opacity = 0.12 + 0.3 * clamp(r.t / r.dur, 0, 1);
      }
      // Rhino's skin flushes red just before the blow lands
      const flush = wind && r.hitAt - r.t < 0.25 ? 1 - (r.hitAt - r.t) / 0.25 : 0;
      this.rRig.traverse(o => { if (o.isMesh && o.material.color) o.material.color.setRGB(1, 1 - 0.45 * flush, 1 - 0.45 * flush); });
      // spider-sense: a flicker over his head while a perfect dodge is on
      const sense = s.senseT > 0 && s.senseT < 0.35;
      T.sense.position.copy(P(s.p)); T.sense.position.y += 2.15; T.sense.quaternion.copy(this.cam.quaternion);
      T.sense.material.opacity = sense ? 0.6 + 0.4 * Math.sin(performance.now() / 25) : 0; T.sense.scale.setScalar(sense ? 1 + (0.35 - s.senseT) * 2 : 1);
    }
    // effects
    for (let i = this.fx.length - 1; i >= 0; i--) {
      const f = this.fx[i]; f.life -= dt;
      if (f.ring) { f.t += dt; const k = f.t / 0.6; f.m.scale.setScalar(0.2 + k * f.ring); f.m.material.opacity = 0.8 * (1 - k); }
      else {
        f.v.y -= 20 * dt; f.m.position.addScaledVector(f.v, dt); f.m.rotation.x += f.spin * dt; f.m.rotation.z += f.spin * dt * 0.7;
        if (f.m.position.y < 0.05) { f.m.position.y = 0.05; f.v.multiplyScalar(0.4); f.v.y = Math.abs(f.v.y) * 0.3; f.spin *= 0.5; }
      }
      if (f.life <= 0) { sc.remove(f.m); if (f.ring) { f.m.geometry.dispose(); f.m.material.dispose(); } this.fx.splice(i, 1); }
    }
    // camera: side-on to the two of them, far enough to frame both
    const a = P(r.p), b = P(s.p);
    const mid = a.clone().lerp(b, 0.5); mid.y = Math.max(1.4, (a.y + b.y) / 2 + 1.2);
    // V3: lead the frame toward where Rhino faces, and pull back while he charges or leaps
    const lead = P({ x: r.p.x + Math.cos(r.yaw) * 100, y: r.p.y + Math.sin(r.yaw) * 100, z: r.p.z }).sub(a); lead.y = 0;
    this.chargeK = (this.chargeK || 0) + (((r.state === 'Charge' || r.state === 'ChargeWind' || r.state === 'Leap') ? 1 : 0) - (this.chargeK || 0)) * (1 - Math.exp(-2.5 * dt));
    mid.addScaledVector(lead, 1.2 + 1.3 * this.chargeK);
    const sep = Math.hypot(a.x - b.x, a.z - b.z);
    const lineYaw = Math.atan2(b.x - a.x, b.z - a.z);
    let want = lineYaw + Math.PI / 2;
    let dy = want - this.camYaw; while (dy > Math.PI) dy -= 2 * Math.PI; while (dy < -Math.PI) dy += 2 * Math.PI;
    if (Math.abs(dy) > Math.PI / 2) { want += Math.PI; dy = want - this.camYaw; while (dy > Math.PI) dy -= 2 * Math.PI; while (dy < -Math.PI) dy += 2 * Math.PI; }
    this.camYaw += dy * (1 - Math.exp(-1.2 * dt));
    const dist = clamp(sep * 0.95 + 9, 11, 42) * this.zoom * (1 + 0.22 * this.chargeK);
    const yaw = this.camYaw + this.camYawOff;
    const pos = new THREE.Vector3(mid.x + Math.sin(yaw) * dist, mid.y + dist * 0.38, mid.z + Math.cos(yaw) * dist);
    const lim = K.HALF / 100 - 1;
    pos.x = clamp(pos.x, -lim * 1.6, lim * 1.6); pos.z = clamp(pos.z, -lim * 1.6, lim * 1.6);
    const look = qs.get('look');
    if (look) {   // close-up on one of them (?look=spidey or ?look=rhino), for checking the models
      const c = look === 'rhino' ? a : b, h = look === 'rhino' ? 1.6 : 1.0, dd = (look === 'rhino' ? 6 : 3.2) * this.zoom;
      mid.set(c.x, c.y + h, c.z); pos.set(c.x + Math.sin(yaw) * dd, c.y + h + 0.4, c.z + Math.cos(yaw) * dd);
    }
    this.camTarget.lerp(mid, 1 - Math.exp(-5 * dt));
    if (!this.camPos) { this.camPos = pos.clone(); this.camTarget.copy(mid); }
    this.camPos.lerp(pos, 1 - Math.exp(-3 * dt));
    this.shake = Math.max(0, this.shake - dt * 2.5);
    // shake mostly along the blow, plus a little noise; heavy hits punch the lens in
    const j = this.shake * this.shake * 0.35, osc = Math.sin(performance.now() / 22);
    this.cam.position.copy(this.camPos).addScaledVector(this.shakeDir, osc * j * 0.8).add(new THREE.Vector3((Math.random() - .5) * j * 0.4, (Math.random() - .5) * j * 0.6, (Math.random() - .5) * j * 0.4));
    this.punch = Math.max(0, this.punch - dt / 0.18);
    const fov = 50 - 5 * Math.sin(this.punch * Math.PI / 2);
    if (Math.abs(this.cam.fov - fov) > 0.01) { this.cam.fov = fov; this.cam.updateProjectionMatrix(); }
    this.cam.lookAt(this.camTarget);
    this.arena.update(this.cam, this.camTarget, dt);
    // HUD
    this.q('.hp:not(.s) i').style.width = (100 * r.hp / r.maxHp) + '%';
    this.q('.hp.s i').style.width = s.hp + '%';
    this.q('.nm.s').textContent = 'SPIDEY ' + '●'.repeat(Math.max(0, s.lives)) + '○'.repeat(Math.max(0, 3 - s.lives));
    this.q('.st.r').textContent = r.state + (r.web > 1 && r.state !== 'Cocooned' ? ` · web ${r.web.toFixed(0)}%` : '') + (r.guardT > 0 ? ' · guarded' : '');
    this.q('.st.s').textContent = s.mode + (s.act && s.actT < s.actDur ? ' · ' + s.act : '') + (s.focusT > 0 ? ' · FOCUS' : '');
    this.q('.meta').textContent = `${SCENARIOS[this.opts.scenario].label} · seed ${this.opts.seed} · ${w.t.toFixed(1)}s` + (w.slow < 1 && slowFx ? ' · slow-mo' : '') + (w.over ? ` · over: ${w.winner}` : '');
    if (this.bannerT !== undefined) { this.bannerT -= dt; if (this.bannerT <= 0) this.q('.banner').style.opacity = 0; }
    // draw
    const H = innerHeight - BAR(), { x, y, w: vw, h: vh } = this.rect;
    renderer.setViewport(x, H - y - vh, vw, vh); renderer.setScissor(x, H - y - vh, vw, vh);
    renderer.render(sc, this.cam);
  }
  dispose() { this.el.remove(); }
}

// ---------------------------------------------------------------- the page
let views = [];
function opts(i = 0) { return { scenario: $('scenario').value, seed: +$('seed').value + i, skill: +$('skill').value, limit: 600 }; }
function build() {
  views.forEach(v => v.dispose());
  views = (grid ? [0, 1, 2, 3] : [0]).map(i => new View(opts(i)));
  $("grid").classList.toggle("on", grid); window.__views = views;
  layout();
}
function layout() {
  if (!views.length) return;   // a resize can arrive before the first fight is built
  const W = innerWidth, H = innerHeight - BAR();
  renderer.setSize(W, H);
  if (grid) views.forEach((v, i) => v.setRect((i % 2) * W / 2, Math.floor(i / 2) * H / 2, W / 2, H / 2));
  else views[0].setRect(0, 0, W, H);
}
addEventListener('resize', layout);
$('restart').onclick = () => build();
$('scenario').onchange = $('skill').onchange = $('seed').onchange = () => build();
$('pause').onclick = () => { paused = !paused; $('pause').classList.toggle('on', paused); };
$('stepb').onclick = () => { paused = true; $('pause').classList.add('on'); stepOnce = true; views.forEach(v => v.stepped = true); };
$('speed').onchange = () => speed = +$('speed').value;
$('slowfx').onclick = () => { slowFx = !slowFx; $('slowfx').classList.toggle('on', slowFx); };
$('grid').onclick = () => { grid = !grid; build(); };
addEventListener('keydown', e => {
  if (e.target.tagName === 'INPUT' || e.target.tagName === 'SELECT') return;
  if (e.code === 'Space') { e.preventDefault(); $('pause').click(); }
  if (e.key === '.') $('stepb').click();
  if (e.key === 'g' || e.key === 'G') $('grid').click();
  if (e.key === 'r' || e.key === 'R') build();
});
// one finger or the mouse turns the camera; two fingers pinch to zoom
const pts = new Map(); let pinch0 = 0;
renderer.domElement.addEventListener('pointerdown', e => { pts.set(e.pointerId, { x: e.clientX, y: e.clientY }); pinch0 = 0; });
const lift = e => { pts.delete(e.pointerId); pinch0 = 0; };
addEventListener('pointerup', lift); addEventListener('pointercancel', lift);
addEventListener('pointermove', e => {
  const p = pts.get(e.pointerId); if (!p) return;
  const dx = e.clientX - p.x; p.x = e.clientX; p.y = e.clientY;
  if (pts.size === 1) { views.forEach(v => v.camYawOff -= dx * (MOBILE ? 0.008 : 0.006)); return; }
  const [a, b] = [...pts.values()], d = Math.hypot(a.x - b.x, a.y - b.y);
  if (pinch0) views.forEach(v => v.zoom = clamp(v.zoom * pinch0 / d, 0.4, 2.5));
  pinch0 = d;
});
renderer.domElement.addEventListener('wheel', e => { e.preventDefault(); views.forEach(v => v.zoom = clamp(v.zoom * (e.deltaY > 0 ? 1.1 : 0.9), 0.4, 2.5)); }, { passive: false });

try { CARS = await loadCars(); console.log('room: cars', CARS.map(c => c.name + ' paint ' + c.paints).join(', ')); } catch (e) { console.warn('cars', e); }
try { MODELS = await loadModels(); console.log('room: game models loaded', MODELS.rhino.clips.size, MODELS.spidey.clips.size); }
catch (e) { console.warn('room: game models failed, using stand-ins', e); }
build();
window.__roomReady = true; dispatchEvent(new Event('room-ready'));
let last = performance.now();
function frame(now) {
  const dt = Math.min(0.1, (now - last) / 1000); last = now;
  for (const v of views) v.simulate(dt);
  stepOnce = false;
  for (const v of views) v.render(dt);
  window.__room = { views: views.map(v => ({ t: v.w.t, r: v.w.r.state, s: v.w.s.mode, issues: v.w.issues })) };
  requestAnimationFrame(frame);
}
requestAnimationFrame(frame);
