// Rhino vs Spider-Man choreography room: the fight's rules with no engine attached.
// Units match Unreal (cm, seconds, Z up), so tuned numbers port straight back into BruteFight.cpp.
// Deterministic: same seed + scenario + fixed dt = same fight (the batch finds a bug, the viewer replays it).

import { attackTiming } from './moves.js';

export const K = {
  HALF: 3000,            // room half size (60 m x 60 m)
  CEIL: 1900,            // web anchors hang under the ceiling
  PILLAR_R: 170, PILLAR_H: 1100,
  G: 1960, PROP_G: 980,
  R_RAD: 120, R_H: 290,  // Rhino capsule (radius, height)
  S_RAD: 40,
  CAR_R: 210, CAR_H: 150,
  DT: 1 / 60,
};

// ---------------------------------------------------------------- tiny vector kit
const V = (x = 0, y = 0, z = 0) => ({ x, y, z });
const add = (a, b) => V(a.x + b.x, a.y + b.y, a.z + b.z);
const sub = (a, b) => V(a.x - b.x, a.y - b.y, a.z - b.z);
const mul = (a, s) => V(a.x * s, a.y * s, a.z * s);
const len = a => Math.hypot(a.x, a.y, a.z);
const len2 = a => Math.hypot(a.x, a.y);
const d2 = (a, b) => Math.hypot(a.x - b.x, a.y - b.y);
const d3 = (a, b) => Math.hypot(a.x - b.x, a.y - b.y, a.z - b.z);
const flat = a => { const l = Math.hypot(a.x, a.y); return l > 1e-6 ? V(a.x / l, a.y / l, 0) : V(); };
const perp = a => V(-a.y, a.x, 0);
const dot2 = (a, b) => a.x * b.x + a.y * b.y;
const dot3 = (a, b) => a.x * b.x + a.y * b.y + a.z * b.z;
const clamp = (x, a, b) => Math.max(a, Math.min(b, x));
const lerpV = (a, b, k) => V(a.x + (b.x - a.x) * k, a.y + (b.y - a.y) * k, a.z + (b.z - a.z) * k);
const yawOf = a => Math.atan2(a.y, a.x);
const finite = a => Number.isFinite(a.x) && Number.isFinite(a.y) && Number.isFinite(a.z);
export const vec = { V, add, sub, mul, len, len2, d2, d3, flat, perp };

function mulberry(seed) {
  let a = seed >>> 0;
  return () => { a = (a + 0x6D2B79F5) | 0; let t = Math.imul(a ^ (a >>> 15), 1 | a); t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t; return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
}

// What each side may do in a scenario (the rest of the brain is switched off, so one stunt can be drilled in isolation)
export const SCENARIOS = {
  brawl:  { label: 'Full brawl',             R: ['punch', 'slam', 'charge', 'throw', 'leap'], S: ['dodge', 'swing', 'perch', 'web', 'wrap', 'pull', 'catch', 'combo', 'steal'] },
  charge: { label: 'Charge through cars',    R: ['charge'],                            S: ['dodge', 'perch', 'web', 'wrap', 'combo'] },
  volley: { label: 'Car volley',             R: ['throw'],                             S: ['dodge', 'catch', 'swing', 'steal', 'combo', 'wrap'] },
  cocoon: { label: 'Web him up / tear free', R: ['punch', 'slam', 'charge', 'leap'],   S: ['dodge', 'web', 'wrap', 'combo', 'swing'], startStunned: true },
  quake:  { label: 'Phase 2: leap quake',    R: ['leap', 'punch', 'slam'],             S: ['dodge', 'swing', 'perch', 'web', 'wrap', 'combo'], phase2: true },
  escape: { label: 'Swing away',             R: ['charge', 'throw', 'punch'],          S: ['swing', 'perch', 'dodge'] },
};

// ---------------------------------------------------------------- the world
export function createWorld({ seed = 1, scenario = 'brawl', skill = 0.75, limit = 240 } = {}) {
  const rng = mulberry(seed * 9973 + 17);
  const sc = SCENARIOS[scenario] || SCENARIOS.brawl;
  const w = {
    seed, scenario, skill, limit, rng, t: 0, freezeT: 0, over: false, winner: null,
    allowR: new Set(sc.R), allowS: new Set(sc.S),
    pillars: [], cars: [], anchors: [], events: [], issues: [], issueCount: {},
    stats: {}, slow: 1, slowT: 0, nextCarId: 1,
  };
  const P = 1300;
  for (const [x, y] of [[-P, -P], [P, -P], [-P, P], [P, P]]) w.pillars.push({ p: V(x, y, 0), hp: 3, alive: true });
  for (let x = -2400; x <= 2400; x += 600) for (let y = -2400; y <= 2400; y += 600) w.anchors.push(V(x, y, K.CEIL));
  // cars parked in two rows and a few strays, so charges and throws always have something to use
  const spots = [];
  for (let i = -2; i <= 2; i++) { spots.push([i * 700, -2300, 0]); spots.push([i * 700, 2300, 0]); }
  spots.push([-2300, 300, Math.PI / 2], [2300, -300, Math.PI / 2], [400, 600, 0.6], [-500, -700, -0.4]);
  for (const [x, y, yaw] of spots) addCar(w, V(x, y, 0), yaw + (rng() - 0.5) * 0.3);

  w.r = {
    p: V(0, 1500, 0), v: V(), yaw: -Math.PI / 2, state: 'Roar', t: 0, dur: 1.2, hitAt: 0, struck: false,
    hp: 3200, maxHp: 3200, phase: 1, web: 0, poise: 0, rage: 1, chargeDir: V(0, -1, 0), held: null, carSpot: null,
    cd: { punch: 0.5, slam: 3, charge: 2, throw: 2, leap: 4 }, legWebs: 0, legWebT: 0, stunBonus: 0, think: 0,
    lastP: V(0, 1500, 0), stuckT: 0, cocoonMax: 0, slowT: 0, chargeFrom: V(), guardT: 6, stunResist: 0, atk: null, clip: null, budget: 1, string: 0, stringMax: 3, hz: 0, leapFrom: null, leapTo: null, hitHigh: false,
  };
  w.s = {
    p: V(0, -1200, 0), v: V(), yaw: Math.PI / 2, mode: 'ground', modeT: 0, act: 'idle', actT: 0, actDur: 0,
    hp: 100, lives: 3, lastHitT: -99, move: V(), cd: { web: 0, attack: 0, dodge: 0, pull: 0, catch: 0, swing: 0 },
    combo: 0, comboT: 9, invuln: 0, senseT: 0, senseLead: 0, focusT: 0, counterT: 0, think: 0.4 + rng() * 2,
    anchor: null, rope: 0, zipTo: null, zipFor: null, perch: null, carry: null, carryT: 0, carryMode: null,
    downT: 0, webTarget: null, webT: 0, skill,
  };
  if (sc.startStunned) { enterR(w, 'Stunned'); w.r.p = V(0, 600, 0); w.s.p = V(0, -400, 0); }
  if (sc.phase2) { w.r.phase = 2; w.r.hp = w.r.maxHp * 0.5; w.r.rage = 0.8; w.r.guardT = 0; }
  ev(w, 'banner', { text: sc.label });
  return w;
}

function addCar(w, p, yaw) {
  const pal = [0xf2f2f0, 0x1a1a1c, 0x8d9196, 0x1f2d4a, 0x6e1a1a, 0x2f4a3a, 0xd6d6d2];   // the game's CityLife car paints
  w.cars.push({ id: w.nextCarId++, p: V(p.x, p.y, 0), v: V(), yaw, spin: 0, pitch: 0, roll: 0, state: 'park', thrower: 0, holder: null, color: pal[(w.nextCarId * 3) % pal.length], wreck: 0, restT: 0, flyT: 0 });
}

const ev = (w, type, data = {}) => { w.events.push({ t: w.t, type, ...data }); if (w.events.length > 400) w.events.splice(0, 100); };
const inc = (w, k, n = 1) => { w.stats[k] = (w.stats[k] || 0) + n; };
function issue(w, type, detail) {
  w.issueCount[type] = (w.issueCount[type] || 0) + 1;
  if (w.issueCount[type] === 1) w.issues.push({ t: +w.t.toFixed(2), type, detail });
}
// hitstop: the whole fight freezes for a few frames on a hit, longer for heavier ones, capped
const hitstop = (w, frames) => { w.freezeT = Math.min(0.25, Math.max(w.freezeT || 0, frames / 60)); };
const slowmo = (w, k, secs) => { if (k < w.slow || w.slowT <= 0) { w.slow = k; w.slowT = secs; } };

// ---------------------------------------------------------------- shared physics
function pushOutOfPillars(w, p, rad, maxZ = K.PILLAR_H) {
  let hit = null;
  for (const pl of w.pillars) {
    if (!pl.alive || p.z > maxZ) continue;
    const dd = d2(p, pl.p), m = K.PILLAR_R + rad;
    if (dd < m) { const n = dd > 1 ? flat(sub(p, pl.p)) : V(1, 0, 0); p.x = pl.p.x + n.x * m; p.y = pl.p.y + n.y * m; hit = pl; }
  }
  return hit;
}
function keepInRoom(p, rad) {
  const L = K.HALF - rad; let hit = false;
  if (p.x < -L) { p.x = -L; hit = true; } if (p.x > L) { p.x = L; hit = true; }
  if (p.y < -L) { p.y = -L; hit = true; } if (p.y > L) { p.y = L; hit = true; }
  return hit;
}
function hitPillar(w, pl, at, force) {
  pl.hp -= force; ev(w, 'debris', { p: at, n: 14 }); ev(w, 'shake', { k: 0.8 });
  if (pl.hp <= 0 && pl.alive) { pl.alive = false; inc(w, 'pillarsBroken'); ev(w, 'pillarBreak', { p: pl.p }); ev(w, 'debris', { p: V(pl.p.x, pl.p.y, 500), n: 40 }); }
}

// ---------------------------------------------------------------- cars
function launchCar(w, c, vel, thrower, spin = 250) {
  c.state = 'fly'; c.v = vel; c.thrower = thrower; c.read = w.rng(); c.holder = null; c.spin = spin * (w.rng() < 0.5 ? -1 : 1); c.flyT = 0;
  if (c.p.z < 10) c.p.z = 10;
}
function stepCars(w, dt) {
  const s = w.s, r = w.r;
  for (const c of w.cars) {
    if (c.state === 'fly') {
      c.flyT += dt;
      c.v.z -= K.PROP_G * dt;
      c.p = add(c.p, mul(c.v, dt));
      c.yaw += c.spin * dt * Math.PI / 180; c.pitch += c.spin * 0.6 * dt * Math.PI / 180;
      // walls and pillars
      const L = K.HALF - K.CAR_R * 0.7;
      for (const ax of ['x', 'y']) if (Math.abs(c.p[ax]) > L) {
        c.p[ax] = Math.sign(c.p[ax]) * L; const into = Math.abs(c.v[ax]);
        c.v[ax] = -c.v[ax] * 0.35; c.v.x *= 0.7; c.v.y *= 0.7; c.wreck++;
        if (into > 600) { ev(w, 'debris', { p: V(c.p.x, c.p.y, c.p.z), n: 6 }); ev(w, 'shake', { k: Math.min(into / 3000, 0.6) }); }
        if (c.thrower) c.thrower = 0;
      }
      for (const pl of w.pillars) if (pl.alive && c.p.z < K.PILLAR_H && d2(c.p, pl.p) < K.PILLAR_R + K.CAR_R * 0.7) {
        const n = flat(sub(c.p, pl.p)), into = -dot2(c.v, n);
        if (into > 0) { c.v.x += n.x * into * 1.35; c.v.y += n.y * into * 1.35; }
        c.p.x = pl.p.x + n.x * (K.PILLAR_R + K.CAR_R * 0.7); c.p.y = pl.p.y + n.y * (K.PILLAR_R + K.CAR_R * 0.7);
        if (into > 900) hitPillar(w, pl, c.p, 1);
        c.thrower = 0; c.wreck++;
      }
      // the floor: bounce, then settle on its wheels or its roof
      if (c.p.z <= 0) {
        c.p.z = 0;
        const into = -c.v.z;
        if (into > 500) { ev(w, 'debris', { p: V(c.p.x, c.p.y, 0), n: 8 }); ev(w, 'shake', { k: Math.min(into / 2500, 0.7) }); c.wreck++; }
        c.v.z = into * 0.3; c.v.x *= 0.6; c.v.y *= 0.6; c.spin *= 0.5;
        if (len(c.v) < 260) {
          c.state = 'rest'; c.v = V(); c.spin = 0; c.restT = 0; c.thrower = 0;
          c.pitch = Math.round(c.pitch / Math.PI) * Math.PI; c.roll = 0;
        }
      }
      // what it hits
      if (c.thrower === 1 && s.mode !== 'down' && d3(c.p, add(s.p, V(0, 0, 90))) < K.CAR_R + 60) {
        if (s.invuln <= 0) { hitSpidey(w, 28, add(mul(flat(c.v), 1200), V(0, 0, 500)), 'car'); inc(w, 'rHitsCar'); }
        else inc(w, 'carsDodgedClose');
        c.thrower = 0;
      } else if (c.thrower === 2 && d3(c.p, add(r.p, V(0, 0, 150))) < K.CAR_R + K.R_RAD + 20) {
        inc(w, 'carHitsOnRhino');
        damageRhino(w, 70, true, true);
        ev(w, 'shake', { k: 0.9 }); ev(w, 'debris', { p: V(c.p.x, c.p.y, c.p.z), n: 12 });
        slowmo(w, 0.25, 0.4);
        c.v = add(mul(c.v, -0.25), V(0, 0, 450)); c.thrower = 0; c.wreck += 2;
      }
      if (c.flyT > 12) issue(w, 'carFlyingTooLong', `car ${c.id} at z=${c.p.z.toFixed(0)}`);
    } else if (c.state === 'rest' || c.state === 'park') {
      if (c.state === 'rest') c.restT += dt;
      // never left inside a pillar
      pushOutOfPillars(w, c.p, K.CAR_R * 0.7, 9e9);
      keepInRoom(c.p, K.CAR_R * 0.7);
    }
  }
  // cars resting on top of each other get nudged apart
  for (let i = 0; i < w.cars.length; i++) for (let j = i + 1; j < w.cars.length; j++) {
    const a = w.cars[i], b = w.cars[j];
    if ((a.state !== 'rest' && a.state !== 'park') || (b.state !== 'rest' && b.state !== 'park')) continue;
    const dd = d2(a.p, b.p), m = K.CAR_R * 1.1;
    if (dd < m) { const n = dd > 1 ? flat(sub(b.p, a.p)) : V(1, 0, 0), push = (m - dd) * 0.5; b.p = add(b.p, mul(n, push)); a.p = sub(a.p, mul(n, push)); }
  }
}
function nearestCar(w, p, maxD, filter = c => c.state === 'park' || c.state === 'rest') {
  let best = null, bd = maxD;
  for (const c of w.cars) if (filter(c)) { const dd = d2(c.p, p); if (dd < bd) { bd = dd; best = c; } }
  return best;
}

// ---------------------------------------------------------------- Rhino
const VULN = new Set(['Stunned', 'Cocooned', 'Stagger']);
// recovery: the back end of a swing, a slam or a throw, where he's committed and open
const ATTACKS = new Set(['Punch', 'Slam', 'Throw']);
export const rhinoRecovering = r => (ATTACKS.has(r.state) && r.atk && r.t > r.atk.recoverFrom) || (r.state === 'Leap' && r.t > 1.45) || r.state === 'Taunt';
export const rhinoWindingUp = r => (r.atk && r.t < r.atk.hitAt) || (r.state === 'Leap' && r.t < 1.35);
export const rhinoVulnerable = r => VULN.has(r.state) || rhinoRecovering(r);
function enterR(w, st) {
  const r = w.r, rage = r.rage;
  r.state = st; r.t = 0; r.struck = false; r.atk = null; r.clip = null;
  if (st === 'Punch' && !r.chain || st === 'Slam' || st === 'Leap' || st === 'ChargeWind' || st === 'Fetch') r.string++;
  if (st === 'Stunned' || st === 'Stagger' || st === 'Cocooned') r.string = 0; r.read = r.phase > 1 ? Math.pow(w.rng(), 0.5) : w.rng();   // phase 2: feints, harder to read
  switch (st) {
    case 'Punch': {   // wind-up is the telegraph: long for the opener, short for the follow-up swing of a chain
      const clip = r.chain ? (r.lastClip === 'Punch_Jab' ? 'Punch_Cross' : 'Punch_Jab') : (r.read < 0.5 ? 'Punch_Jab' : 'Punch_Cross');
      r.atk = attackTiming(clip, (r.chain ? 0.28 : 0.5) * Math.sqrt(rage), clamp(1 / Math.sqrt(rage), 0.85, 1.25));
      r.clip = r.lastClip = clip; r.dur = r.atk.dur; r.hitAt = r.atk.hitAt; warn(w, r.hitAt); inc(w, 'punches'); break;
    }
    case 'Slam': {
      const clip = r.phase > 1 && r.read < 0.5 ? 'Ultimate_Start' : 'Sword_Attack';
      r.atk = attackTiming(clip, (clip === 'Ultimate_Start' ? 0.35 : 0.75) * Math.sqrt(rage), clamp(1 / Math.sqrt(rage), 0.85, 1.2));
      r.clip = clip; r.dur = r.atk.dur; r.hitAt = r.atk.hitAt; warn(w, r.hitAt); inc(w, 'slams'); break;
    }
    case 'ChargeWind': r.dur = 0.55 + 0.5 * rage; warn(w, r.dur + 0.25); break;
    case 'Charge': r.chargeFrom = V(r.p.x, r.p.y, 0); r.legWebs = 0; inc(w, 'charges'); break;
    case 'Skid': r.dur = 0.6; r.cd.charge = 5 * rage; break;
    case 'Stunned': dropHeld(w); r.dur = (1.9 + r.stunBonus) * (1 - r.stunResist); r.stunResist = Math.min(0.75, r.stunResist + 0.35); r.stunBonus = 0; r.cd.charge = 5 * rage; inc(w, 'stuns'); break;
    case 'Cocooned': dropHeld(w); r.dur = (2.6 + w.rng() * 0.8) * (1 - 0.5 * r.stunResist); r.cocoonMax = r.dur + 1.5; r.stunResist = Math.min(0.75, r.stunResist + 0.25); inc(w, 'cocoons'); ev(w, 'banner', { text: 'WEBBED UP' }); slowmo(w, 0.35, 0.5); break;
    case 'TearFree': r.atk = attackTiming('Punch_Enter', 0.3, 1); r.clip = 'Punch_Enter'; r.dur = r.atk.dur; r.hitAt = r.atk.hitAt; break;
    case 'Fetch': r.dur = 4; break;
    case 'Lift': r.dur = 0.9; break;
    case 'Hold': r.dur = 0.35 + 0.45 * rage; warn(w, r.dur + 0.5); break;
    case 'Throw': { const clip = r.read < 0.5 ? 'Punch_Cross' : 'Spell_Simple_Shoot'; r.atk = attackTiming(clip, 0.12, 1.1); r.clip = clip; r.dur = r.atk.dur; r.hitAt = r.atk.hitAt; break; }
    case 'Stagger': dropHeld(w); r.dur = 0.75; break;
    case 'Roar': r.dur = w.t < 4 ? 1.6 : 0.8; break;
    case 'Chase': r.think = 0.1; break;
    case 'Taunt': r.dur = 0.8 + w.rng() * 0.4; inc(w, 'taunts'); break;
    case 'Leap': {   // phase 2: he jumps at Spider-Man and the landing throws every car around
      const s = w.s, to = s.mode === 'perch' && s.perch ? s.perch.p : s.p, dir = flat(sub(to, r.p)), dist = Math.min(1500, d2(to, r.p));
      r.leapFrom = V(r.p.x, r.p.y, 0); r.leapTo = add(r.leapFrom, mul(dir, dist)); r.dur = 0.6 + 0.75 + 0.9; r.hitAt = 1.35;
      warn(w, r.hitAt); inc(w, 'leaps'); ev(w, 'leap', { at: r.leapTo }); break;
    }
    case 'Defeated': dropHeld(w); r.dur = 99; break;
  }
}
function dropHeld(w) {
  const c = w.r.held; if (!c) return;
  w.r.held = null; launchCar(w, c, V((w.rng() - 0.5) * 300, (w.rng() - 0.5) * 300, 100), 0, 80);
}
function warn(w, lead) { w.s.senseT = lead + 0.2; w.s.senseLead = w.s.senseT; }
function laneClear(w, a, b, rad) {
  const ab = sub(b, a), L = len2(ab); if (L < 1) return true;
  const n = mul(ab, 1 / L);
  for (const pl of w.pillars) {
    if (!pl.alive) continue;
    const k = clamp(dot2(sub(pl.p, a), n), 0, L);
    if (d2(add(a, mul(n, k)), pl.p) < K.PILLAR_R + rad) return false;
  }
  return true;
}
function rhinoMove(w, to, speed, dt) {
  const r = w.r;
  let dir = flat(sub(to, r.p));
  // steer round pillars in the way
  for (const pl of w.pillars) {
    if (!pl.alive) continue;
    const rel = sub(pl.p, r.p), along = dot2(rel, dir), dd = len2(rel);
    if (along > 0 && along < 600 && dd < 700) {
      const side = dot2(rel, perp(dir)) > 0 ? -1 : 1;
      const lat = Math.abs(dot2(rel, perp(dir)));
      if (lat < K.PILLAR_R + K.R_RAD + 80) dir = flat(add(dir, mul(perp(dir), side * 1.4)));
    }
  }
  const k = speed * (1 - 0.5 * clamp(r.web / 100, 0, 1)) * (r.slowT > 0 ? 0.55 : 1);
  const want = mul(dir, k);
  const a = Math.min(1, 8 * dt);
  r.v.x += (want.x - r.v.x) * a; r.v.y += (want.y - r.v.y) * a;
  faceR(w, add(r.p, dir), 260, dt);
}
function faceR(w, at, degS, dt) {
  const r = w.r, want = yawOf(sub(at, r.p));
  let dy = want - r.yaw; while (dy > Math.PI) dy -= 2 * Math.PI; while (dy < -Math.PI) dy += 2 * Math.PI;
  const m = degS * Math.PI / 180 * dt;
  r.yaw += clamp(dy, -m, m);
}
function rhinoThink(w) {
  const r = w.r, s = w.s, A = w.allowR;
  const d = d2(r.p, s.p), high = s.p.z > 450;
  // aggression budget (attack tokens for a single boss): attacks spend it, time refills it, a perfect dodge drains it
  // after a string of 3-4 attacks he takes a breath: the boss's rest beat
  if (r.string >= r.stringMax && d < 1600 && !high) { r.string = 0; r.stringMax = 3 + (w.rng() < 0.5 ? 1 : 0); return enterR(w, 'Taunt'); }
  const can = cost => r.budget >= cost && (r.budget -= cost, true);
  if (A.has('leap') && r.phase > 1 && d > 700 && d < 2200 && !high && r.cd.leap <= 0 && can(1.2)) return enterR(w, 'Leap');
  if (A.has('punch') && d < 520 && !high && r.cd.punch <= 0 && can(0.6)) return enterR(w, 'Punch');
  if (A.has('slam') && d < 850 && r.cd.slam <= 0 && (high ? d < 500 : w.rng() < 0.7) && can(0.8)) return enterR(w, 'Slam');
  if (A.has('throw') && (d > 1000 || high) && r.cd.throw <= 0) {
    const c = nearestCar(w, r.p, high ? 3500 : 2600);
    if (c && can(0.7)) { r.carSpot = c; return enterR(w, 'Fetch'); }
  }
  if (A.has('charge') && d > 650 && d < 4800 && r.cd.charge <= 0 && (!high || s.mode === 'perch')) {
    // a charge at a perched Spider-Man goes for the pillar he is standing on
    const target = s.mode === 'perch' && s.perch ? s.perch.p : s.p;
    if ((s.mode === 'perch' || laneClear(w, r.p, target, K.R_RAD)) && can(1)) return enterR(w, 'ChargeWind');
  }
  // spent and in his face: a rest beat (he shells up and glares), which is the player's opening
  if (d < 1100 && r.budget < 0.6 && r.state === 'Chase' && w.rng() < 0.25) return enterR(w, 'Taunt');
}
function stepCharge(w, dt) {
  const r = w.r, s = w.s;
  if (r.t < 0.7) {   // homes in for a moment, then he is committed
    const target = s.mode === 'perch' && s.perch ? s.perch.p : s.p;
    const want = flat(sub(target, r.p));
    const a = Math.acos(clamp(dot2(r.chargeDir, want), -1, 1));
    const m = Math.min(a, 70 * Math.PI / 180 * dt);
    const sgn = Math.sign(r.chargeDir.x * want.y - r.chargeDir.y * want.x) || 1;
    const c = Math.cos(m * sgn), sn = Math.sin(m * sgn);
    r.chargeDir = flat(V(r.chargeDir.x * c - r.chargeDir.y * sn, r.chargeDir.x * sn + r.chargeDir.y * c, 0));
  }
  const sp = 2000 * (r.slowT > 0 ? 0.6 : 1) * (1 - 0.4 * clamp(r.web / 100, 0, 1));
  r.v = mul(r.chargeDir, sp);
  r.yaw = yawOf(r.chargeDir);
  // cars in his way go flying
  for (const c of w.cars) if ((c.state === 'park' || c.state === 'rest') && d2(c.p, r.p) < K.CAR_R + K.R_RAD + 40) {
    const side = perp(r.chargeDir), sg = dot2(sub(c.p, r.p), side) > 0 ? 1 : -1;
    launchCar(w, c, add(add(mul(r.chargeDir, 1400), mul(side, 700 * sg)), V(0, 0, 950)), 1, 320);
    inc(w, 'carsRammed'); ev(w, 'shake', { k: 0.5 }); ev(w, 'debris', { p: V(c.p.x, c.p.y, 60), n: 8 });
    r.v = mul(r.v, 0.85);
  }
  if (!r.struck && s.mode !== 'perch' && s.mode !== 'down' && d2(s.p, r.p) < 240 && s.p.z < 260) {
    r.struck = true;
    if (s.invuln <= 0) { hitSpidey(w, 32, add(mul(r.chargeDir, 1900), V(0, 0, 750)), 'charge'); inc(w, 'rHitsCharge'); }
  }
  // wall or pillar ahead: he crashes and is left dazed
  const ahead = add(r.p, mul(r.chargeDir, 60));
  let crashed = null;
  for (const pl of w.pillars) if (pl.alive && d2(ahead, pl.p) < K.PILLAR_R + K.R_RAD) crashed = pl;
  const wall = Math.abs(ahead.x) > K.HALF - K.R_RAD || Math.abs(ahead.y) > K.HALF - K.R_RAD;
  if (crashed || wall) {
    if (crashed) {
      hitPillar(w, crashed, add(r.p, mul(r.chargeDir, K.R_RAD)), 1.5);
      if (s.mode === 'perch' && s.perch === crashed) { knockOffPerch(w); inc(w, 'perchShaken'); }
      inc(w, 'pillarCrashes');
    } else inc(w, 'wallCrashes');
    ev(w, 'shake', { k: 1.2 }); ev(w, 'debris', { p: add(r.p, mul(r.chargeDir, 150)), n: 20 });
    slowmo(w, 0.35, 0.35);
    r.v = mul(r.chargeDir, -200);
    return enterR(w, 'Stunned');
  }
  if (r.t > 2.6 || d2(r.p, r.chargeFrom) > 4800) enterR(w, 'Skid');
}
function stepRhino(w, dt) {
  const r = w.r, s = w.s;
  r.budget = Math.min(1.6, r.budget + dt * (r.phase > 1 ? 0.6 : 0.4)); r.t += dt; r.slowT -= dt; r.legWebT -= dt; r.guardT -= dt; r.stunResist = Math.max(0, r.stunResist - dt / 40);
  r.poise = Math.max(0, r.poise - 25 * dt);
  for (const k in r.cd) r.cd[k] -= dt / Math.max(r.rage, 0.3);
  if (r.state !== 'Cocooned') r.web = Math.max(0, r.web - (r.state === 'Stunned' ? 2 : 8) * dt);
  const d = d2(r.p, s.p);
  let moving = false;
  switch (r.state) {
    case 'Chase':
      if (d > 380) { rhinoMove(w, s.mode === 'perch' && s.perch ? s.perch.p : s.p, (d > 1500 ? 950 : 720) / Math.sqrt(r.rage), dt); moving = true; }
      else faceR(w, s.p, 220, dt);
      if ((r.think -= dt) <= 0) { r.think = 0.25; rhinoThink(w); }
      break;
    case 'Punch':
      if (r.t < r.hitAt) faceR(w, s.p, 220, dt);
      if (!r.struck && r.t >= r.hitAt && r.t <= r.atk.activeEnd) {   // the fist is live for the whole active window
        const fwd = V(Math.cos(r.yaw), Math.sin(r.yaw), 0), sh = add(r.p, add(mul(fwd, 90), V(0, 0, 210))), to = sub(s.p, r.p);
        if (d3(s.p, sh) < 470 && Math.abs(to.z) < 260 && dot2(flat(to), fwd) > 0.3 && s.invuln <= 0 && s.mode !== 'down') { r.struck = true; hitSpidey(w, 18, add(mul(fwd, 950), V(0, 0, 380)), 'punch'); inc(w, 'rHitsPunch'); }
      }
      if (!r.struck && r.t > r.atk.activeEnd) { r.struck = true; inc(w, 'punchesMissed'); }
      if (r.t >= r.dur) {   // he chains a second swing when Spider-Man is still in reach
        if (!r.chain && d < 520 && s.mode !== 'down' && w.rng() < 0.6) { r.chain = true; enterR(w, 'Punch'); r.chain = true; }
        else { r.chain = false; r.cd.punch = 0.8; enterR(w, 'Chase'); }
      }
      break;
    case 'Slam':
      if (r.t < r.hitAt * 0.8) faceR(w, s.p, 200, dt);
      if (!r.struck && r.t >= r.hitAt) {
        r.struck = true;
        const fwd = V(Math.cos(r.yaw), Math.sin(r.yaw), 0), at = add(r.p, mul(fwd, 200));
        ev(w, 'shockwave', { p: at, r: 950 }); ev(w, 'shake', { k: 1 }); ev(w, 'debris', { p: at, n: 16 });
        for (const c of w.cars) if ((c.state === 'park' || c.state === 'rest') && d2(c.p, at) < 800) launchCar(w, c, add(mul(flat(sub(c.p, at)), 500), V(0, 0, 1000)), 0, 200);
        const ds = d2(s.p, at);
        if (ds < 950 && s.p.z < 60 && s.invuln <= 0 && s.mode !== 'down') { hitSpidey(w, 24 * (1 - 0.5 * ds / 950), add(mul(flat(sub(s.p, at)), 900), V(0, 0, 650)), 'slam'); inc(w, 'rHitsSlam'); }
        else inc(w, 'slamsAvoided');
      }
      if (r.t >= r.dur) { r.cd.slam = 4.5; enterR(w, 'Chase'); }
      break;
    case 'ChargeWind':
      faceR(w, s.mode === 'perch' && s.perch ? s.perch.p : s.p, 300, dt);
      if (r.t >= r.dur) { r.chargeDir = V(Math.cos(r.yaw), Math.sin(r.yaw), 0); enterR(w, 'Charge'); }
      break;
    case 'Charge': stepCharge(w, dt); moving = true; break;
    case 'Skid': if (r.t > r.dur) enterR(w, 'Chase'); break;
    case 'Stunned': if (r.t >= r.dur) { r.fromDaze = true; enterR(w, 'Roar'); } break;
    case 'Cocooned':
      // the web holds him while it lasts; Spider-Man can add strands to hold him longer
      if (r.t >= r.dur || r.t > r.cocoonMax) enterR(w, 'TearFree');
      break;
    case 'TearFree':
      if (!r.struck && r.t > r.hitAt) {
        r.struck = true; r.web = 0; inc(w, 'tearFrees');
        ev(w, 'tear', { p: add(r.p, V(0, 0, 150)) }); ev(w, 'shake', { k: 1.1 }); ev(w, 'banner', { text: 'HE TORE THROUGH IT' });
        if (d < 700 && s.invuln <= 0 && s.mode !== 'down') { hitSpidey(w, 16, add(mul(flat(sub(s.p, r.p)), 1400), V(0, 0, 600)), 'tear'); inc(w, 'rHitsTear'); }
        r.rage = Math.max(0.55, r.rage * 0.9);   // angrier each time
        r.cd.charge = 0.4; r.cd.throw = 1; r.cd.punch = 0;
      }
      if (r.t >= r.dur) { r.fromDaze = true; enterR(w, 'Roar'); }
      break;
    case 'Fetch': {
      const c = r.carSpot;
      if (!c || (c.state !== 'park' && c.state !== 'rest')) { r.cd.throw = 2; enterR(w, 'Chase'); break; }
      rhinoMove(w, c.p, 750, dt); moving = true;
      if (d2(r.p, c.p) < K.CAR_R + K.R_RAD + 60 || (r.t > 2 && d2(r.p, c.p) < 1400)) { c.state = 'held'; c.holder = 'r'; c.thrower = 0; r.held = c; r.liftFrom = { ...c.p }; enterR(w, 'Lift'); }
      else if (r.t > r.dur) { r.cd.throw = 3; enterR(w, 'Chase'); issue(w, 'fetchTimeout', `car ${c.id} d=${d2(r.p, c.p).toFixed(0)}`); }
      break;
    }
    case 'Lift': faceR(w, s.p, 200, dt); if (r.t >= r.dur) enterR(w, 'Hold'); break;
    case 'Hold': faceR(w, s.p, 260, dt); if (r.t >= r.dur) enterR(w, 'Throw'); break;
    case 'Throw':
      if (r.held && r.t >= r.hitAt) {
        const c = r.held; r.held = null;
        const from = c.p; let to = add(s.p, V(0, 0, 90));
        const tf = clamp(d3(from, to) / 2400, 0.55, 1.5);
        to = add(to, mul(s.v, tf * 0.6));
        const v = mul(sub(to, from), 1 / tf); v.z += 0.5 * K.PROP_G * tf;
        launchCar(w, c, v, 1, 220); inc(w, 'carsThrown'); ev(w, 'shake', { k: 0.3 });
      }
      if (r.t >= r.dur) { r.cd.throw = 4.5; enterR(w, 'Chase'); }
      break;
    case 'Stagger': if (r.t >= r.dur) enterR(w, 'Chase'); break;
    case 'Taunt': faceR(w, s.p, 120, dt); if (r.t >= r.dur) enterR(w, 'Chase'); break;
    case 'Leap': {
      if (r.t < 0.6) faceR(w, r.leapTo, 200, dt);
      else if (r.t < 1.35) {   // airborne: a parabola, steered a little toward where Spider-Man went
        const k = (r.t - 0.6) / 0.75;
        r.leapTo = lerpV(r.leapTo, V(s.p.x, s.p.y, 0), dt * 0.8);
        const p = lerpV(r.leapFrom, r.leapTo, smooth(k)); r.p.x = p.x; r.p.y = p.y; r.hz = 4 * 420 * k * (1 - k);
      } else {
        r.hz = 0;
        if (!r.struck) {
          r.struck = true; ev(w, 'shockwave', { p: r.p, r: 1500 }); ev(w, 'shake', { k: 1.6 }); ev(w, 'debris', { p: r.p, n: 30 }); hitstop(w, 10);
          for (const c of w.cars) if ((c.state === 'park' || c.state === 'rest') && d2(c.p, r.p) < 1500) launchCar(w, c, add(mul(flat(sub(c.p, r.p)), 700), V(0, 0, 1300)), 0, 300);
          const ds = d2(s.p, r.p);
          if (ds < 1500 && s.p.z < 80 && s.invuln <= 0 && s.mode !== 'down') { hitSpidey(w, 30 * (1 - 0.5 * ds / 1500), add(mul(flat(sub(s.p, r.p)), 1100), V(0, 0, 800)), 'quake'); inc(w, 'rHitsQuake'); }
          else inc(w, 'quakesAvoided');
        }
        if (r.t >= r.dur) { r.cd.leap = 9; enterR(w, 'Chase'); }
      }
      break;
    }
    case 'Roar': faceR(w, s.p, 180, dt); if (r.t >= r.dur) { if (r.fromDaze) { r.guardT = r.phase > 1 ? 4 : 3; r.fromDaze = false; } enterR(w, 'Chase'); } break;
    case 'Defeated': break;
  }
  if (!moving && r.state !== 'Charge') { const a = Math.min(1, 10 * dt); r.v.x -= r.v.x * a; r.v.y -= r.v.y * a; }
  r.p = add(r.p, mul(V(r.v.x, r.v.y, 0), dt)); r.p.z = 0;
  // ordinary walking shoves parked cars aside; running at them sends them flying
  if (r.state !== 'Charge') for (const c of w.cars) if ((c.state === 'park' || c.state === 'rest') && d2(c.p, r.p) < K.CAR_R + K.R_RAD) {
    const n = flat(sub(c.p, r.p));
    if (len2(r.v) > 700) { launchCar(w, c, add(mul(n, 900), V(0, 0, 600)), 0, 200); inc(w, 'carsTrampled'); }
    else { const m = K.CAR_R + K.R_RAD; c.p.x = r.p.x + n.x * m; c.p.y = r.p.y + n.y * m; }
  }
  pushOutOfPillars(w, r.p, K.R_RAD); keepInRoom(r.p, K.R_RAD);
  if (r.held) {   // carried overhead
    const over = V(r.p.x + Math.cos(r.yaw) * 30, r.p.y + Math.sin(r.yaw) * 30, K.R_H + 50);   // low enough that his hands reach the underside
    const k = r.state === 'Lift' ? smooth(r.t / 0.9) : 1;
    r.held.p = lerpV(r.liftFrom || r.held.p, over, k); r.held.yaw = r.yaw + Math.PI / 2; r.held.v = V();
  }
  // stuck check: chasing, far away, not getting anywhere
  if (r.state === 'Chase' && d > 700) {
    if (d2(r.p, r.lastP) < 40) r.stuckT += dt; else { r.stuckT = 0; r.lastP = { ...r.p }; }
    if (r.stuckT > 2.5) { issue(w, 'rhinoStuck', `at ${r.p.x.toFixed(0)},${r.p.y.toFixed(0)}`); r.stuckT = 0; r.lastP = { ...r.p }; }
  } else { r.stuckT = 0; r.lastP = { ...r.p }; }
}
const smooth = x => { x = clamp(x, 0, 1); return x * x * (3 - 2 * x); };

function damageRhino(w, dmg, heavy, stun) {
  const r = w.r, s = w.s;
  if (r.state === 'Defeated') return;
  const k = (r.state === 'Cocooned' ? 1.8 : VULN.has(r.state) ? 1.6 : rhinoRecovering(r) && r.state !== 'Taunt' ? 1.2 : heavy ? 1 : 0.6) * (s.focusT > 0 ? 1.5 : 1);
  const D = dmg * k * (r.phase > 1 ? 0.8 : 1);
  if (rhinoRecovering(r)) inc(w, 'punishes');
  r.hp = Math.max(0, r.hp - D); inc(w, 'damageToRhino', D); hitstop(w, dmg >= 60 ? 12 : heavy ? 7 : 3); r.hitHigh = s.p.z > 120; ev(w, 'rhinoHit', { d: D, from: { ...s.p }, heavy: !!heavy });
  if (r.hp <= 0) { enterR(w, 'Defeated'); w.winner = 'spidey'; ev(w, 'banner', { text: 'RHINO DOWN' }); slowmo(w, 0.2, 2); return; }
  if (r.phase === 1 && r.hp < r.maxHp * 0.5) { r.phase = 2; r.rage = Math.max(0.55, r.rage * 0.8); r.web = Math.max(0, r.web - 40); r.guardT = 5; ev(w, 'banner', { text: 'HE IS NOT DONE' }); ev(w, 'shake', { k: 1.2 }); inc(w, 'phase2'); if (r.state === 'Cocooned') { enterR(w, 'TearFree'); return; } }
  if (r.state === 'Cocooned') return;   // he's wrapped: no stagger, the web keeps him
  if (stun && r.state !== 'Stunned' && r.guardT <= 0) { enterR(w, r.web >= 100 ? 'Cocooned' : 'Stunned'); return; }
  if (stun && r.guardT > 0) inc(w, 'stunsShrugged');
  r.poise += D;
  if (r.poise > 70 && !rhinoVulnerable(r) && !['Charge', 'Roar', 'TearFree'].includes(r.state)) { r.poise = 0; enterR(w, 'Stagger'); inc(w, 'staggers'); }
}
function webRhino(w, amount) {
  const r = w.r;
  if (r.state === 'Defeated' || r.state === 'TearFree') return;
  const k = (r.state === 'Stunned' ? 2.2 : r.state === 'Stagger' ? 1.5 : 1) * (r.guardT > 0 ? 0.3 : 1);
  if (r.state === 'Cocooned') { r.dur = Math.min(r.cocoonMax, r.dur + 0.2); inc(w, 'cocoonExtends'); return; }
  r.web = Math.min(100, r.web + amount * k * 0.6 * (1 - 0.6 * r.stunResist));
  r.slowT = Math.max(r.slowT, 1.2);
  if (r.web >= 100 && r.guardT <= 0 && (r.state === 'Stunned' || r.state === 'Stagger' || r.state === 'Chase' || r.state === 'Skid')) enterR(w, 'Cocooned');
}

// ---------------------------------------------------------------- Spider-Man
function hitSpidey(w, dmg, push, what) {
  const s = w.s;
  s.hp -= dmg; s.lastHitT = w.t; inc(w, 'spideyDamage', dmg); hitstop(w, 4 + dmg / 4);
  ev(w, 'spideyHit', { what, push: { ...push }, heavy: dmg >= 20 }); ev(w, 'shake', { k: 0.9 });
  releaseCarry(w, false);
  s.anchor = null; s.perch = null; s.zipTo = null;
  s.mode = 'knock'; s.modeT = 0; s.v = push; s.act = 'knocked'; s.actT = 0; s.actDur = 0.8;
  if (s.p.z < 5) s.p.z = 5;
  if (s.hp <= 0) { s.hp = 0; s.mode = 'down'; s.downT = 0; s.v = V(); s.p.z = 0; inc(w, 'downs'); s.lives--; if (s.lives <= 0 && !w.winner) { w.winner = 'rhino'; w.endT = w.t + 3; ev(w, 'banner', { text: 'RHINO WINS' }); slowmo(w, 0.2, 2); return; } ev(w, 'banner', { text: 'SPIDER-MAN DOWN' }); slowmo(w, 0.3, 1); }
}
function setAct(s, act, dur) { s.act = act; s.actT = 0; s.actDur = dur; }
function knockOffPerch(w) {
  const s = w.s; s.perch = null; s.mode = 'air'; s.v = V((w.rng() - 0.5) * 600, (w.rng() - 0.5) * 600, 300); setAct(s, 'flail', 0.6);
}
function grounded(s) { return s.mode === 'ground'; }
function busy(s) { return s.mode === 'knock' || s.mode === 'down' || s.mode === 'zip' || s.mode === 'dodge' || (s.actT < s.actDur && ['combo1', 'combo2', 'combo3', 'combo4', 'pull', 'catch', 'throw'].includes(s.act)); }

function doDodge(w, dir, why) {
  const s = w.s;
  if (s.cd.dodge > 0 || !w.allowS.has('dodge')) return false;
  s.cd.dodge = 0.55; s.invuln = 0.45; inc(w, 'dodges');
  releaseCarry(w, false); s.anchor = null; s.perch = null;
  s.mode = 'dodge'; s.modeT = 0;
  s.v = add(mul(flat(dir), 1300), V(0, 0, 380)); if (s.p.z < 1) s.p.z = 1;
  const perfect = s.senseT > 0 && s.senseT < 0.35;
  if (perfect) { w.r.budget = Math.max(0, w.r.budget - 0.6); inc(w, 'perfectDodges'); s.focusT = 3; s.counterT = 1.6; slowmo(w, 0.25, 0.5); ev(w, 'banner', { text: 'PERFECT DODGE' }); setAct(s, 'flip', 0.5); }
  else setAct(s, 'roll', 0.45);
  ev(w, 'dodge', { why, perfect });
  return true;
}
function pickAnchor(w, awayFrom, minD = 600, maxD = 1300) {
  const s = w.s; let best = null, bs = -1e9;
  const away = flat(sub(s.p, awayFrom));
  for (const a of w.anchors) {
    const rel = sub(a, s.p), dd = len2(rel);
    if (dd < minD * 0.3 || dd > maxD) continue;
    const toward = dot2(flat(rel), away);
    const wall = Math.min(K.HALF - Math.abs(a.x), K.HALF - Math.abs(a.y));
    const score = toward * 2 + (wall > 700 ? 0.5 : -1) + w.rng() * 0.5;
    if (score > bs) { bs = score; best = a; }
  }
  return best;
}
function doSwing(w, awayFrom, why) {
  const s = w.s;
  if (s.cd.swing > 0 || !w.allowS.has('swing')) return false;
  const a = pickAnchor(w, awayFrom); if (!a) return false;
  releaseCarry(w, false); s.perch = null;
  if (s.p.z < 5) { s.p.z = 5; s.v.z = 900; }
  s.anchor = a; s.rope = Math.max(400, d3(s.p, a)); s.mode = 'swing'; s.modeT = 0; s.cd.swing = 2.2;
  s.swingDir = flat(sub(s.p, awayFrom));
  // a kick away from him to start the arc
  s.v = add(s.v, mul(s.swingDir, 700));
  setAct(s, 'swing', 0); inc(w, 'swings'); ev(w, 'swing', { why });
  return true;
}
function doPerch(w) {
  const s = w.s, r = w.r;
  if (!w.allowS.has('perch')) return false;
  let best = null, bd = 1600;
  for (const pl of w.pillars) if (pl.alive) { const dd = d2(pl.p, s.p); if (dd < bd && d2(pl.p, r.p) > 600) { bd = dd; best = pl; } }
  if (!best) return false;
  releaseCarry(w, false); s.anchor = null;
  s.zipTo = V(best.p.x, best.p.y, K.PILLAR_H); s.zipFor = best; s.mode = 'zip'; s.modeT = 0;
  setAct(s, 'zip', 0); inc(w, 'perches'); ev(w, 'zip', { to: s.zipTo });
  return true;
}
function doWebShot(w, kind) {
  const s = w.s, r = w.r;
  if (s.cd.web > 0) return false;
  s.cd.web = kind === 'wrap' ? 0.35 : 0.5;
  s.webTarget = add(r.p, V(0, 0, kind === 'legs' ? 40 : 170)); s.webT = 0.22;
  setAct(s, 'webshot', 0.3);
  if (kind === 'legs') {
    inc(w, 'legWebs');
    webRhino(w, 12);
    if (r.state === 'Charge') {
      r.legWebs = r.legWebT > 0 ? r.legWebs + 1 : 1; r.legWebT = 3;
      if (r.legWebs >= 2) { r.stunBonus = 0.8; enterR(w, 'Stunned'); inc(w, 'trips'); ev(w, 'banner', { text: 'TRIPPED HIM' }); ev(w, 'shake', { k: 1 }); ev(w, 'debris', { p: r.p, n: 14 }); }
    }
  } else { inc(w, 'wraps'); webRhino(w, 20); }
  return true;
}
function doPull(w) {
  const s = w.s, r = w.r;
  if (s.cd.pull > 0 || !w.allowS.has('pull')) return false;
  const c = nearestCar(w, s.p, 1800, c => (c.state === 'park' || c.state === 'rest') && d2(c.p, r.p) > 500);
  if (!c) return false;
  c.state = 'held'; c.holder = 's'; c.thrower = 0;
  s.carry = c; s.carryT = 0; s.carryMode = 'pull'; s.cd.pull = 6; s.carryFrom = { ...c.p };
  setAct(s, 'pull', 0.55); inc(w, 'carPulls'); ev(w, 'note', { text: 'web pull: car' });
  return true;
}
function doCatch(w, c) {
  const s = w.s;
  if (s.cd.catch > 0 || !w.allowS.has('catch')) return false;
  c.state = 'held'; c.holder = 's'; c.thrower = 0; c.v = V();
  s.carry = c; s.carryT = 0; s.carryMode = 'catch'; s.cd.catch = 1.5; s.carryFrom = { ...c.p };
  setAct(s, 'catch', 0.6); inc(w, 'catches'); slowmo(w, 0.3, 0.6); ev(w, 'banner', { text: 'CAUGHT IT' });
  return true;
}
function doSteal(w) {
  const s = w.s, r = w.r;
  if (!r.held || s.cd.web > 0 || !w.allowS.has('steal')) return false;
  const c = r.held; r.held = null;
  c.holder = 's'; s.carry = c; s.carryT = 0; s.carryMode = 'catch'; s.carryFrom = { ...c.p }; s.cd.web = 0.6;
  enterR(w, 'Stagger'); setAct(s, 'pull', 0.55); inc(w, 'steals'); ev(w, 'banner', { text: 'YANKED IT AWAY' });
  return true;
}
function releaseCarry(w, thrown) {
  const s = w.s, c = s.carry; if (!c) return;
  s.carry = null;
  if (!thrown) launchCar(w, c, V(0, 0, -100), 0, 40);
}
function throwCarry(w) {
  const s = w.s, r = w.r, c = s.carry; if (!c) return;
  s.carry = null;
  const to = add(r.p, V(0, 0, 150));
  const tf = clamp(d3(c.p, to) / 3200, 0.3, 0.9);
  const v = mul(sub(to, c.p), 1 / tf); v.z += 0.5 * K.PROP_G * tf;
  launchCar(w, c, v, 2, 400); setAct(s, 'throw', 0.35); inc(w, 'carsThrownBySpidey');
}
function setDown(w) {
  const s = w.s, r = w.r, c = s.carry; if (!c) return;
  s.carry = null;
  launchCar(w, c, add(mul(flat(sub(s.p, r.p)), 250), V(0, 0, -150)), 0, 20);
  s.focusT = Math.max(s.focusT, 4); r.slowT = Math.max(r.slowT, 3);
  inc(w, 'rescues'); ev(w, 'banner', { text: 'SET DOWN SAFE' });
}
function doAttack(w) {
  const s = w.s, r = w.r;
  if (s.cd.attack > 0 || !w.allowS.has('combo')) return false;
  const chest = add(r.p, V(0, 0, 170)), d = d3(add(s.p, V(0, 0, 90)), chest);
  if (s.counterT > 0 && d < 2600) { s.counterT = 0; startLunge(w, true); return true; }
  if (d < 450) {
    const dmg = [14, 14, 18, 32];
    s.combo = s.comboT < 0.9 ? (s.combo + 1) % 4 : 0; s.comboT = 0;
    setAct(s, 'combo' + (s.combo + 1), s.combo === 3 ? 0.55 : 0.38);
    if (grounded(s)) { s.v = add(mul(flat(sub(r.p, s.p)), 250), V(0, 0, s.combo >= 2 ? 520 : 180)); s.mode = 'air'; s.p.z = Math.max(s.p.z, 2); }
    damageRhino(w, dmg[s.combo], s.combo === 3, false); inc(w, 'comboHits');
    ev(w, 'shake', { k: s.combo === 3 ? 0.5 : 0.2 });
    if (s.combo === 3) slowmo(w, 0.1, 0.1);
    s.cd.attack = s.combo === 3 ? 0.55 : 0.28;
    return true;
  }
  if (d < 2600) { startLunge(w, false); return true; }
  return false;
}
function startLunge(w, counter) {
  const s = w.s;
  releaseCarry(w, false); s.anchor = null; s.perch = null;
  s.mode = 'zip'; s.modeT = 0; s.zipTo = null; s.zipFor = counter ? 'counter' : 'lunge';
  s.cd.attack = 0.5; setAct(s, 'zip', 0);
  s.webTarget = add(w.r.p, V(0, 0, 170)); s.webT = 0.2;
}

function incomingCar(w) {
  const s = w.s, me = add(s.p, V(0, 0, 90));
  let best = null;
  for (const c of w.cars) {
    if (c.state !== 'fly' || c.thrower !== 1) continue;
    const rel = sub(me, c.p), sp = len(c.v);
    if (sp < 100 || dot3(c.v, rel) <= 0) continue;
    const eta = len(rel) / sp;
    // how close it will pass
    const n = mul(c.v, 1 / sp), along = dot3(rel, n), miss = len(sub(rel, mul(n, along)));
    if (miss < 500 && eta < 1.2 && (!best || eta < best.eta)) best = { c, eta };
  }
  return best;
}

function spideyThink(w) {
  const s = w.s, r = w.r, A = w.allowS, rnd = w.rng;
  const d = d2(s.p, r.p), skill = s.skill;
  const away = flat(sub(s.p, r.p));
  s.move = V();
  if (s.mode === 'down' || s.mode === 'knock') return;
  if (s.carry) return;   // carry logic runs on its own timer
  // 1. a car coming at him
  const inc1 = incomingCar(w);
  const reads = x => x < 0.35 + 0.6 * skill;   // does he read this one in time?
  if (inc1 && reads(inc1.c.read)) {
    if (A.has('catch') && s.cd.catch <= 0 && s.mode !== 'swing' && inc1.eta < 0.7 && rnd() < 0.35 + 0.5 * skill) { if (doCatch(w, inc1.c)) return; }
    if (inc1.eta < 0.45 + 0.2 * skill) { if (doDodge(w, perp(flat(inc1.c.v)), 'car')) return; if (doSwing(w, inc1.c.p, 'car')) return; }
  }
  // 2. the charge
  const charging = r.state === 'Charge' && dot2(r.chargeDir, flat(sub(s.p, r.p))) > 0.6;
  if ((r.state === 'ChargeWind' || charging) && reads(r.read)) {
    const eta = charging ? d / 2000 : (r.dur - r.t) + d / 2000;
    if (charging && A.has('web') && s.cd.web <= 0 && d > 900 && rnd() < 0.15 * skill) { doWebShot(w, 'legs'); return; }
    if (s.mode === 'perch') return;   // let him hit the pillar
    if (r.state === 'ChargeWind' && d > 900 && rnd() < 0.5 && doPerch(w)) return;
    const react = 0.1 + 0.35 * rnd() * (1.2 - skill);
    if (eta < 0.2 + react || d < 500) {
      const side = perp(flat(sub(s.p, r.p))), sg = rnd() < 0.5 ? 1 : -1;
      if (doDodge(w, mul(side, sg), 'charge')) return;
      if (doSwing(w, r.p, 'charge')) return;
    }
    s.move = mul(perp(away), 1); return;
  }
  // 3. a punch or slam coming
  if ((r.state === 'Punch' || r.state === 'Slam') && d < 1000 && r.t < r.hitAt && reads(r.read)) {
    const left = r.hitAt - r.t;
    if (left < 0.3 + 0.15 * (1 - skill) * rnd()) {
      if (r.state === 'Slam' && grounded(s) && rnd() < 0.5) { s.v.z = 1100; s.mode = 'air'; s.p.z = 2; setAct(s, 'jump', 0.5); inc(w, 'slamJumps'); return; }
      if (doDodge(w, rnd() < 0.5 ? away : perp(away), r.state)) return;
    }
  }
  // 4. he's holding a car: yank it off him
  if (r.state === 'Hold' && A.has('steal') && d < 2500 && rnd() < 0.2 * skill) { if (doSteal(w)) return; }
  // 5. he's open
  if (rhinoVulnerable(r)) {
    if (s.mode === 'perch') { s.perch = null; s.mode = 'air'; s.v = add(mul(flat(sub(r.p, s.p)), 700), V(0, 0, 300)); return; }
    if (r.state === 'Stunned' && r.web < 100 && A.has('wrap') && d < 2500 && (r.t > 0.4 || d > 600) && rnd() < 0.7) { if (doWebShot(w, 'wrap')) return; }
    if (r.state === 'Cocooned' && r.dur - r.t < 0.9 && rnd() < 0.3 + 0.65 * skill) {   // he's straining at it: back off
      if (d < 750) { if (!doDodge(w, away, 'tear')) s.move = away; return; }
      if (A.has('wrap') && rnd() < 0.5 && doWebShot(w, 'wrap')) return;
      s.move = V(); return;
    }
    if (A.has('combo') && doAttack(w)) return;
    s.move = flat(sub(r.p, s.p)); return;
  }
  if (s.counterT > 0 && A.has('combo') && doAttack(w)) return;
  // 6. too close to an angry Rhino: get out
  if (d < 700 && r.state !== 'TearFree') {
    if (r.state === 'Skid' || r.state === 'Roar') { if (A.has('combo') && rnd() < 0.5 && doAttack(w)) return; }
    if (rnd() < 0.6 && doSwing(w, r.p, 'close')) return;
    s.move = away; return;
  }
  if (s.mode === 'perch') {   // up on a pillar: web him from there, drop down when he's open
    if (A.has('web') && s.cd.web <= 0 && rnd() < 0.3) doWebShot(w, 'legs');
    return;
  }
  // 7. middle distance: web his legs, or rip a car up and throw it
  if (d > 800 && d < 2600) {
    const roll = rnd();
    if (roll < 0.35 && A.has('pull') && doPull(w)) return;
    if (roll < 0.7 && A.has('web') && doWebShot(w, 'legs')) return;
    s.move = add(mul(perp(away), 1), mul(away, d < 1100 ? 0.5 : -0.3)); return;
  }
  if (d >= 2600) {   // too far: back in
    if (rnd() < 0.3 && A.has('swing') && s.cd.swing <= 0 && doSwing(w, add(s.p, mul(sub(s.p, r.p), 1)), 'approach')) return;
    s.move = flat(sub(r.p, s.p)); return;
  }
  s.move = perp(away);
}

function stepSpidey(w, dt) {
  const s = w.s, r = w.r;
  for (const k in s.cd) s.cd[k] -= dt;
  s.invuln -= dt; s.senseT -= dt; s.focusT -= dt; s.counterT -= dt; s.webT -= dt; s.comboT += dt; s.actT += dt; s.modeT += dt;
  if (s.mode !== 'down' && w.t - s.lastHitT > 7 && s.hp < 100) s.hp = Math.min(100, s.hp + 2.5 * dt);
  if ((s.think -= dt) <= 0) { s.think = 0.08 + 0.1 * (1 - s.skill) * w.rng(); if (!busy(s)) spideyThink(w); }
  // a car on the web
  if (s.carry) {
    const c = s.carry; s.carryT += dt;
    const hold = add(s.p, V(Math.cos(s.yaw) * 250, Math.sin(s.yaw) * 250, 260));
    const k = smooth(s.carryT / (s.carryMode === 'pull' ? 0.55 : 0.3));
    c.p = lerpV(s.carryFrom, hold, k); c.v = V(); c.yaw += dt * 2;
    const hold2 = s.carryMode === 'pull' ? 0.7 : 0.6;
    if (s.carryT > hold2) {
      if (s.carryMode === 'catch' && w.allowS.has('combo') && w.rng() < 0.25) setDown(w);
      else throwCarry(w);
    }
  }
  if (s.carry || s.act === 'webshot' || s.act === 'throw' || s.mode === 'perch' || rhinoVulnerable(r) || s.mode === 'ground') {
    const want = yawOf(sub(r.p, s.p)); s.yaw = want;
  }
  switch (s.mode) {
    case 'ground': {
      const want = mul(s.move, 900), a = Math.min(1, 7 * dt);
      s.v.x += (want.x - s.v.x) * a; s.v.y += (want.y - s.v.y) * a; s.v.z = 0;
      s.p = add(s.p, mul(s.v, dt)); s.p.z = 0;
      if (len2(s.move) > 0.1 && !s.carry) s.yaw = yawOf(s.move);
      break;
    }
    case 'air': case 'dodge': case 'knock': {
      s.v.z -= K.G * dt;
      if (s.mode === 'air') { s.v.x += s.move.x * 600 * dt; s.v.y += s.move.y * 600 * dt; }
      s.p = add(s.p, mul(s.v, dt));
      if (s.mode === 'dodge' && s.modeT > 0.45) s.mode = 'air';
      if (s.p.z <= 0 && s.v.z <= 0) {
        s.p.z = 0; s.v.z = 0; s.v.x *= 0.4; s.v.y *= 0.4;
        if (s.mode === 'knock') setAct(s, 'getup', 0.5);
        else if (s.act !== 'combo1' && s.act !== 'combo2' && s.act !== 'combo3' && s.act !== 'combo4') setAct(s, 'land', 0.25);
        s.mode = 'ground'; s.modeT = 0;
      }
      if (s.p.z > K.CEIL - 100) { s.p.z = K.CEIL - 100; s.v.z = Math.min(0, s.v.z); }
      break;
    }
    case 'swing': {
      const a = s.anchor;
      s.v.z -= K.G * dt;
      s.v = add(s.v, mul(s.swingDir, 1100 * dt));    // pumping the swing
      s.p = add(s.p, mul(s.v, dt));
      const rel = sub(s.p, a), L = len(rel);
      if (L > s.rope) { const n = mul(rel, 1 / L); s.p = add(a, mul(n, s.rope)); const out = dot3(s.v, n); if (out > 0) s.v = sub(s.v, mul(n, out)); }
      if (s.p.z < 40) { s.p.z = 40; if (s.v.z < 0) s.v.z = 0; }
      const pastBottom = dot2(sub(s.p, a), s.swingDir) > 0;
      if ((s.modeT > 0.5 && pastBottom && s.v.z > 0 && s.p.z > 350) || s.modeT > 1.8) {
        s.anchor = null; s.mode = 'air'; s.modeT = 0; s.v = add(mul(s.v, 1.05), V(0, 0, 350)); setAct(s, 'flip', 0.5);
      }
      if (len2(s.v) > 50) s.yaw = yawOf(s.v);
      break;
    }
    case 'zip': {
      let to = s.zipTo;
      const lunge = s.zipFor === 'lunge' || s.zipFor === 'counter';
      if (lunge) to = add(r.p, V(0, 0, 170));
      const rel = sub(to, add(s.p, V(0, 0, lunge ? 90 : 0))), L = len(rel);
      s.v = mul(rel, 1 / Math.max(L, 1) * (lunge ? 3000 : 2600));
      s.p = add(s.p, mul(s.v, dt));
      if (lunge) { s.webTarget = to; s.webT = 0.05; }
      if (lunge && L < 330) {
        const counter = s.zipFor === 'counter';
        damageRhino(w, counter ? 40 : 16, counter, false); inc(w, counter ? 'counters' : 'lungeHits');
        if (counter) { ev(w, 'banner', { text: 'COUNTER' }); slowmo(w, 0.12, 0.15); }
        s.mode = 'air'; s.modeT = 0; s.v = add(mul(flat(rel), -500), V(0, 0, 480)); s.comboT = 0; s.combo = 0;
        setAct(s, 'kick', 0.4);
      } else if (!lunge && L < 60) {
        s.p = { ...to }; s.v = V(); s.mode = 'perch'; s.perch = s.zipFor; s.modeT = 0; setAct(s, 'perch', 0);
        if (!s.perch || !s.perch.alive) knockOffPerch(w);
      } else if (s.modeT > 1.5) { s.mode = 'air'; s.modeT = 0; issue(w, 'zipTimeout', `${s.zipFor === 'lunge' ? 'lunge' : 'perch'} L=${L.toFixed(0)}`); }
      if (len2(s.v) > 50) s.yaw = yawOf(s.v);
      break;
    }
    case 'perch':
      s.v = V();
      if (!s.perch || !s.perch.alive) knockOffPerch(w);
      else if (s.modeT > 7) { s.perch = null; s.mode = 'air'; s.v = add(mul(flat(sub(r.p, s.p)), 500), V(0, 0, 200)); }
      break;
    case 'down':
      s.downT += dt; s.v = V();
      if (s.downT > 2.5 && s.lives > 0) { s.hp = 70; s.mode = 'ground'; s.modeT = 0; s.invuln = 1.5; setAct(s, 'getup', 0.6); }
      break;
  }
  if (s.mode !== 'perch' && s.mode !== 'zip') {
    pushOutOfPillars(w, s.p, K.S_RAD);
    if (s.mode === 'ground' || s.p.z < 150) for (const c of w.cars) if ((c.state === 'park' || c.state === 'rest') && d2(c.p, s.p) < K.CAR_R * 0.8) {
      if (s.mode === 'ground') { s.p.z = 0; const n = flat(sub(s.p, c.p)); s.p.x = c.p.x + n.x * K.CAR_R * 0.8; s.p.y = c.p.y + n.y * K.CAR_R * 0.8; }
    }
    // he can't stand inside Rhino
    if (s.p.z < K.R_H && d2(s.p, r.p) < K.R_RAD + K.S_RAD && r.state !== 'Defeated') {
      const n = flat(sub(s.p, r.p)); const m = K.R_RAD + K.S_RAD; s.p.x = r.p.x + n.x * m; s.p.y = r.p.y + n.y * m;
    }
  }
  if (keepInRoom(s.p, K.S_RAD) && s.mode === 'swing') { s.anchor = null; s.mode = 'air'; }
}

// ---------------------------------------------------------------- the frame
export function step(w, dt = K.DT) {
  if (w.over) return;
  if (w.freezeT > 0) { w.freezeT -= dt; inc(w, 'frozen', dt); return; }   // hitstop
  w.t += dt; inc(w, 'st_' + w.r.state, dt); w.slowT -= dt; if (w.slowT <= 0) w.slow = 1;
  stepRhino(w, dt);
  stepSpidey(w, dt);
  stepCars(w, dt);
  // invariants: anything here is a bug in the rules, not a choice
  const s = w.s, r = w.r;
  if (!finite(s.p) || !finite(r.p) || !finite(s.v)) { issue(w, 'NaN', JSON.stringify({ s: s.p, r: r.p })); w.over = true; }
  if (s.p.z < -1) issue(w, 'spideyUnderFloor', s.p.z.toFixed(1));
  if (Math.abs(s.p.x) > K.HALF || Math.abs(s.p.y) > K.HALF) issue(w, 'spideyOutOfRoom', `${s.p.x.toFixed(0)},${s.p.y.toFixed(0)}`);
  for (const pl of w.pillars) if (pl.alive && d2(r.p, pl.p) < K.PILLAR_R + K.R_RAD - 20) issue(w, 'rhinoInPillar', '');
  for (const c of w.cars) if (c.state === 'held' && ((c.holder === 'r' && r.held !== c) || (c.holder === 's' && s.carry !== c))) { issue(w, 'orphanHeldCar', `car ${c.id}`); launchCar(w, c, V(), 0, 0); }
  if (s.mode === 'swing' && s.modeT > 2.2) issue(w, 'swingNeverReleased', '');
  if (s.mode === 'perch' && s.modeT > 9) issue(w, 'perchedForever', '');
  if (r.state === 'Cocooned' && r.t > 12) issue(w, 'cocoonNeverTorn', '');
  if (r.state === 'Defeated' && !w.endT) w.endT = w.t + 3;
  if (w.endT && w.t > w.endT) w.over = true;
  if (w.t > w.limit) { w.over = true; w.winner = w.winner || 'time'; }
}
