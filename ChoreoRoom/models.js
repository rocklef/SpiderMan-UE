// The game's own Rhino and Spider-Man (exported from the UE project by Tools/export_room_models.py) for the room.
// Clips are played rotation-only plus a hip-height track scaled to each model, so clips made on another body
// (and Rhino's clips, which key the root scale as 1 instead of 100) still sit right on these meshes.
import * as THREE from 'three';
import { GLTFLoader } from './lib/addons/loaders/GLTFLoader.js';
import { clone as cloneSkinned } from './lib/addons/utils/SkeletonUtils.js';

// Every move draws from a pool of the game's clips; the view picks one per performance so repeats vary.
// Spider-Man's come from the whole /Game/Character/Animation library (Tools/export_room_assets.py),
// Rhino's from the retargeted RA_ set plus his own takes from the source FBX (Tools/import_rhino_takes.py).
const SW = 'WebSwinging__Swings__', TR = 'WebSwinging__Transition__FromSwing__', U = 'Unsorted__';
export const SPIDEY_POOLS = {
  idle: ['Locomotion__Idle__Ground_Idle', 'Locomotion__Idle__Old__Idle', 'Locomotion__Idle__Old__Idle1', 'Locomotion__Idle__Old__Idle2', 'Locomotion__Idle__Old__Idle3', 'Locomotion__Idle__Old__Idle5'],
  ready: [U + 'Male_Dynamic_Pose', U + 'Male_Dynamic_Pose__1_', U + 'DynamicJumpPose'],
  run: ['Locomotion__Running', U + 'Running1'], jog: ['Locomotion__Jog_Forward1', U + 'Jog_Forward2'],
  loco: ['Locomotion__Jog_Forward1', U + 'Jog_Forward2', 'Locomotion__Running', U + 'Running1'],
  air: [U + 'Falling_Idle', 'AirTime__AirPose_High', 'AirTime__AirPose_Low', 'AirTime__AirPose_Low_F', 'AirTime__AirPose_Low_F2', 'AirTime__SkyDivePose', 'AirTime__SkyDivePose_F', U + 'Floating'],
  dive: ['AirTime__StraightDive', 'AirTime__StraightDive1', 'AirTime__ShallowDive', 'AirTime__SkyDivePose_F1'],
  apex: ['AirTime__Apex_F', 'AirTime__Apex_F2', 'AirTime__Apex_M', 'WebSwinging__ApexTwist_L', 'WebSwinging__ApexTwist_R'],
  swing: [SW + 'Straight__2_2', SW + 'Straight__3_2', SW + 'Straight__4_2', SW + 'Straight__4_3', SW + 'Straight__5_2', SW + 'Straight__6_2', SW + 'Straight__7_2',
    SW + 'LeftHandSpin__3_1_L', SW + 'LeftHandSpin__3_3_L', SW + 'LeftHandSpin__3_5_L', SW + 'RightHandSpin__3_1_R', SW + 'RightHandSpin__3_3_R', SW + 'RightHandSpin__3_5_R',
    SW + 'LeftHandSpin__3_7_L', SW + 'RightHandSpin__3_7_R', SW + 'LeftFoot__3_2_L', SW + 'RightFoot__3_2_R'],
  swingIn: ['WebSwinging__Transition__ToSwing__LeftHand_Transition', 'WebSwinging__Transition__ToSwing__RightHand_Transition'],
  release: [TR + 'ApexTwist__Final__ApexTwist_L_F', TR + 'ApexTwist__Final__ApexTwist_R_F', TR + 'ApexTwist__ApexTwist_Full', TR + 'ApexTwist__ApexTwist_Full_LeftShoulder',
    TR + 'ApexTwist__ApexTwist_Full_RightShoulder', TR + 'FlipToApex__BackflipToApex', TR + 'FlipToApex__FlipToApex_01', TR + 'FlipToApex__FlipToApex_03',
    TR + 'ForwardRollFlip__Final__CrazyFlip_F_L', TR + 'ForwardRollFlip__Final__CrazyFlip_F_R', TR + 'ForwardRollFlip__CrazyFlip_Left', TR + 'ForwardRollFlip__CrazyFlip_Right',
    TR + 'ForwardRollFlip__ApexTwist_4', TR + 'ForwardRollFlip__ApexTwist_8', TR + 'CristoElRedentor__CristoElRedentor', TR + 'Dynamic__DynamicLeap', SW + 'Straight__EndSwing'],
  zip: ['Zip_To__FlyPose_Straight', 'Zip_To__FlyPose_Straight1'],
  zipFar: ['Zip_To__FlyPose_Twirl', 'Zip_To__HorizontalSwirl', 'Zip_To__HorizontalSwirl1', 'Zip_To__HorizontalSwirl2', U + 'VerticalSwirl', U + 'VerticalSwirl1', U + 'FlyPoseTwirl'],
  zipHop: [U + 'Running_Jump', U + 'StartJump_F', U + 'Jump__3_'],
  zipStart: ['Zip_To__ZipStart', 'Zip_To__ZipStart1', U + 'PerchZipBegin', 'Zip_To__ZipStartFromPerch_F', 'Zip_To__RolltoZipJump'],
  perch: ['Locomotion__Idle__Perch_F', 'Zip_To__Perch2', 'Zip_To__NewCrouch_Idle', 'Zip_To__NewCrouch_Idle1', U + 'Crouching_Idle'],
  perchLand: ['Zip_To__LandInPerch', U + 'LandingInPerch', U + 'RealLandInPerch', U + 'LandInperch', 'Zip_To__LandInCrouch'],
  roll: [U + 'SmallRoll', U + 'RollForward1', U + 'RollForward2'],
  flip: [U + 'FrontRollFlip1', U + 'NewCrazyFlip', U + 'NewCrazyFlip1', U + 'Running_Forward_Flip__1_', U + 'Flair', U + 'VerticalSwirl26'],
  combo1: [SW + 'RightFoot__3_2_R', SW + 'RightFoot__5_2_R'], combo2: [SW + 'LeftFoot__3_2_L', SW + 'LeftFoot__5_2_L'],
  combo3: [U + 'Running_Forward_Flip__1_', U + 'Flair'], combo4: [U + 'NewCrazyFlip', U + 'NewCrazyFlip1', TR + 'ForwardRollFlip__FirstCrazyFlipAttempt1'],
  kick: [SW + 'RightFoot__4_3_R', SW + 'LeftFoot__4_3_L'],
  land: ['Land__LAnd_F1', 'Land__LAnd_F2', 'Land__Land', 'Land__New_land', 'Land__Falling_To_Landing1', 'Land__Jumping__4_'],
  flail: [U + 'MyFlail1'],
  jump: [U + 'Jump__3_', U + 'Running_Jump', U + 'Jumping__5_1', U + 'Jumping__5_2', U + 'StartJump_F', U + 'HighJumpPose'],
  getup: [U + 'Crouched_To_Standing', U + 'Crouch_Turn_To_Stand', 'Zip_To__StraightenUp'],
  down: [U + 'Crouching', U + 'Standing_To_Crouched'],
  pull: ['Zip_To__ZipPull', 'Zip_To__ZipPull2', 'Zip_To__ZipPull3', 'Zip_To__ZipPull4', 'Zip_To__ZipPull5', 'Zip_To__ZipPull6', SW + 'WebPullSwing__WebPullSwing_L_1', SW + 'WebPullSwing__WebPullSwing_R'],
  webshot: [SW + 'WebPullSwing__WebShotSwing_L', SW + 'WebPullSwing__WebShotSwing_R', 'WebSwinging__WebShotSwing_R', 'WebSwinging__WebShotSwing_R1', 'WebSwinging__WebSwingShot_VideoPose'],
  throw: [SW + 'WebPullSwing__WebPullSwing_L_2', 'Zip_To__ZipPull3', U + 'R_Ability_Loop'],
  catch: [U + 'R_Ability_Loop', U + 'LandingThing'],
  wallL: ['WallRunning__WallRun_Left', 'WallRunning__WR_USD_L'], wallR: ['WallRunning__WallRun_Right', 'WallRunning__WR_USD_R'],
  wallJump: ['WallRunning__Jumps__JumpFromRun_L', 'WallRunning__Jumps__JumpFromRun_R', 'WallRunning__Jumps__JumpFromRun1', 'WallRunning__Jumps__JumpFromCrawl'],
  crawl: ['WallRunning__LowCrawl_F', 'WallRunning__LowCrawl_FL', 'WallRunning__LowCrawl_FR', 'WallRunning__Idles__CrawlIdle_L', 'WallRunning__Idles__CrawlIdle_R'],
};
const RHINO_RA = ['Idle_Loop', 'Walk_Loop', 'Jog_Fwd_Loop', 'Sprint_Loop', 'Punch_Jab', 'Punch_Cross', 'Punch_Enter', 'Sword_Attack', 'PickUp_Table',
  'Push_Loop', 'Hit_Chest', 'Hit_Head', 'Death01', 'Fixing_Kneeling', 'Jump_Start', 'Jump_Loop', 'Jump_Land', 'Crouch_Idle_Loop', 'Roll', 'Spell_Simple_Shoot'];
export const RHINO_NATIVE = ['Entry', 'Passive_OnStart', 'Shell', 'Shell_Fidget', 'Ultimate_Start'];   // matched by suffix to the exported take names
const loader = new GLTFLoader();
const texLoader = new THREE.TextureLoader();
const load = url => new Promise((res, rej) => loader.load(url, res, undefined, rej));
const tex = (url, srgb) => { const t = texLoader.load(url); t.flipY = false; t.wrapS = t.wrapT = THREE.RepeatWrapping; if (srgb) t.colorSpace = THREE.SRGBColorSpace; t.anisotropy = 4; return t; };

function restOf(scene, name) { let n = null; scene.traverse(o => { if (!n && o.name === name) n = o; }); return n; }

// keep bone rotations; keep only the vertical part of the hip track, scaled from the clip's body to this one
function adapt(clip, animScene, meshScene, rootName, hipName) {
  const meshHip = restOf(meshScene, hipName), animHip = restOf(animScene, hipName);
  const mr = meshHip.position.clone(), ar = animHip.position.clone();
  const axis = ['x', 'y', 'z'].reduce((a, k) => Math.abs(ar[k]) > Math.abs(ar[a]) ? k : a, 'x');
  const ai = { x: 0, y: 1, z: 2 }[axis];
  let k = mr[axis] / (ar[axis] || 1);
  const tracks = [];
  for (const t of clip.tracks) {
    const [node, prop] = t.name.split('.');
    if (node === rootName) continue;
    if (prop === 'quaternion') { tracks.push(t); continue; }
    if (node === hipName && prop === 'position') {
      const v = t.values.slice();
      if (Math.abs(v[ai] * k) > 20 * Math.abs(mr[axis])) k /= 100;    // keyed in cm against a metre rig
      for (let i = 0; i < v.length; i += 3) for (let c = 0; c < 3; c++) v[i + c] = c === ai ? v[i + c] * k : mr.getComponent(c);
      tracks.push(new THREE.VectorKeyframeTrack(t.name, t.times, v));
    }
  }
  return new THREE.AnimationClip(clip.name, clip.duration, tracks);
}

async function loadChar(urlOf, eager, all, rootName, hipName, meshUrl, mats, height) {
  const g = await load(meshUrl);
  g.scene.traverse(o => { if (o.isSkinnedMesh || o.isMesh) { o.castShadow = true; o.receiveShadow = true; o.frustumCulled = false; o.material = mats; } });
  const clips = new Map(), pending = new Map();
  const request = n => {
    if (clips.has(n) || !all.has(n)) return Promise.resolve(clips.get(n));
    if (!pending.has(n)) pending.set(n, load(urlOf(n)).then(a => { if (a.animations[0]) clips.set(n, adapt(a.animations[0], a.scene, g.scene, rootName, hipName)); return clips.get(n); })
      .catch(e => { console.warn('clip', n, e.message || e); all.delete(n); }));
    return pending.get(n);
  };
  await Promise.all(eager.map(request));
  g.scene.updateMatrixWorld(true);
  const box = new THREE.Box3().setFromObject(g.scene);
  const h = box.max.y - box.min.y;
  return { scene: g.scene, clips, request, all, scale: height / (h || 1), floor: -box.min.y };
}

const json = url => fetch(url).then(r => r.ok ? r.json() : null).catch(() => null);
export async function loadModels() {
  const rhinoMat = new THREE.MeshStandardMaterial({
    map: tex('./models/rhino/tex/Char_Rhino_D.png', true), normalMap: tex('./models/rhino/tex/Char_Rhino_N.png'),
    roughnessMap: tex('./models/rhino/tex/Char_Rhino_R.png'), metalness: 0.15,
    aoMap: tex('./models/rhino/tex/Char_Rhino_AO.png'), emissiveMap: tex('./models/rhino/tex/Char_Rhino_E.png', true), emissive: 0xffffff,
  });
  const spideyMat = new THREE.MeshStandardMaterial({ map: tex('./models/spidey/tex/RED_CLASSIC.png', true), roughness: 0.55 });
  // Spider-Man: whatever the export produced; the first clip of each pool loads up front, the rest on first use
  const spList = await json('./models/spidey/clips/clips.json');
  const spAll = new Set((spList || []).map(c => c.key));
  for (const k in SPIDEY_POOLS) SPIDEY_POOLS[k] = SPIDEY_POOLS[k].filter(n => spAll.has(n));
  // Rhino: the RA set plus his native takes (named like rhino_Anim_Rhino_Shell; keyed here by their suffix)
  const native = (await json('./models/rhino/native/takes.json')) || [];
  const rhNative = new Map(RHINO_NATIVE.map(k => [k, native.find(n => n.includes('_' + k + '_Base_Layer'))]).filter(([, v]) => v));
  const rhAll = new Set([...RHINO_RA, ...rhNative.keys()]);
  const [rhino, spidey] = await Promise.all([
    loadChar(n => rhNative.has(n) ? `./models/rhino/native/${rhNative.get(n)}.glb` : `./models/rhino/${n}.glb`, [...RHINO_RA, ...rhNative.keys()], rhAll,
      'ST_Ent_Rhino', 'Hips', './models/rhino/rhino.glb', rhinoMat, 2.9),
    loadChar(n => `./models/spidey/clips/${n}.glb`, [...new Set(Object.values(SPIDEY_POOLS).map(p => p[0]).filter(Boolean))], spAll,
      'root', 'pelvis', './models/spidey/spidey.glb', spideyMat, 1.8),
  ]);
  return { rhino, spidey };
}

// one instance per view: its own skeleton and mixer
export function instance(def, yawFix = 0) {
  const outer = new THREE.Group(), inner = new THREE.Group();
  const body = cloneSkinned(def.scene);
  body.traverse(o => { if (o.isMesh) o.material = o.material.clone(); });   // its own material, so one fighter's flush doesn't tint the others
  inner.add(body); inner.scale.setScalar(def.scale); inner.position.y = def.floor * def.scale; inner.rotation.y = yawFix;
  outer.add(inner);
  const mixer = new THREE.AnimationMixer(body);
  const bones = {}; body.traverse(o => { if (o.isBone) bones[o.name] = o; });
  outer.userData = { model: true, mixer, bones, def, cur: null, actions: new Map(), inner };
  return outer;
}

// play a clip, cross-fading from whatever is on; once-clips hold their last frame
export function play(rig, name, { loop = true, rate = 1, fade = 0.18, restart = false } = {}) {
  const u = rig.userData;
  const clip = u.def.clips.get(name);
  if (!clip) { u.def.request(name); return false; }
  let a = u.actions.get(name);
  if (!a) { a = u.mixer.clipAction(clip); u.actions.set(name, a); }
  a.timeScale = rate;
  if (u.cur === name && !restart) return true;
  a.reset(); a.setLoop(loop ? THREE.LoopRepeat : THREE.LoopOnce, Infinity); a.clampWhenFinished = !loop; a.enabled = true; a.setEffectiveWeight(1);
  a.play();
  const prev = u.cur && u.actions.get(u.cur);
  if (prev && prev !== a) prev.crossFadeTo(a, fade, false);
  u.cur = name;
  return true;
}

// point an arm bone chain at a world target after the clip has posed it (web shots, pulls, catches)
const _q = new THREE.Quaternion(), _p = new THREE.Vector3(), _c = new THREE.Vector3(), _w = new THREE.Quaternion();
export function aimBone(bone, child, target, weight = 1) {
  if (!bone || !child) return;
  bone.updateWorldMatrix(true, true);
  bone.getWorldPosition(_p); child.getWorldPosition(_c);
  const have = _c.sub(_p).normalize(), want = target.clone().sub(_p).normalize();
  _q.setFromUnitVectors(have, want);
  if (weight < 1) _q.slerp(new THREE.Quaternion(), 1 - weight);
  bone.getWorldQuaternion(_w);
  const world = _q.multiply(_w);
  const parentQ = new THREE.Quaternion(); bone.parent.getWorldQuaternion(parentQ);
  bone.quaternion.copy(parentQ.invert().multiply(world));
}

// the City Sample cars the game's traffic drives: body, glass and four wheels per model, all in car space (+X forward)
export async function loadCars() {
  const list = await json('./models/cars/cars.json');
  if (!list) return [];
  const out = [];
  await Promise.all(list.map(async (car, i) => {
    const g = new THREE.Group();
    const parts = await Promise.all(Object.values(car.parts).map(f => load(`./models/cars/${car.folder}/${f}`).catch(() => null)));
    for (const p of parts) if (p) g.add(p.scene);
    const paints = [];
    g.traverse(o => {
      if (!o.isMesh) return;
      o.castShadow = true; o.receiveShadow = true;
      for (const m of [].concat(o.material)) {
        if (m.envMapIntensity !== undefined) m.envMapIntensity = 1;
        // the paint: an untextured, light body colour (the City Sample paint is tinted per car at runtime)
        if (!m.map && !m.transparent && m.color && m.color.r > 0.6 && m.color.g > 0.6) { m.userData.paint = true; m.metalness = 0.35; m.roughness = 0.32; paints.push(m.name); }
      }
    });
    g.rotation.y = -Math.PI / 2;      // +X forward -> +Z forward, the way the room's cars face
    const outer = new THREE.Group(); outer.add(g); outer.updateMatrixWorld(true);
    const box = new THREE.Box3().setFromObject(outer), c = box.getCenter(new THREE.Vector3());
    g.position.set(-c.x, -box.min.y, -c.z);
    out[i] = { name: car.folder, van: car.van, group: outer, size: box.getSize(new THREE.Vector3()), paints: paints.length };
  }));
  return out.filter(Boolean);
}
// one car for the scene: shared meshes, its own paint
export function carInstance(tpl, color) {
  const g = tpl.group.clone(true);
  g.traverse(o => {
    if (!o.isMesh) return;
    o.material = Array.isArray(o.material) ? o.material.map(m => paintOf(m, color)) : paintOf(o.material, color);
  });
  return g;
}
function paintOf(m, color) { if (!m.userData.paint || color == null) return m; const p = m.clone(); p.color.set(color); return p; }

// Analytic two-bone IK (law of cosines), after Daniel Holden's two-joint solver: A = upper arm, B = forearm, C = hand.
// Keeps the bend plane the clip already has (falls back to an elbow-down pole when the arm is straight).
const V3 = THREE.Vector3;
const ang = (u, v) => Math.acos(THREE.MathUtils.clamp(u.clone().normalize().dot(v.clone().normalize()), -1, 1));
export function twoBoneIK(A, B, C, target, weight = 1) {
  if (!A || !B || !C || weight < 0.001) return;
  A.updateWorldMatrix(true, true);
  const a = A.getWorldPosition(new V3()), b = B.getWorldPosition(new V3()), c = C.getWorldPosition(new V3());
  const lab = a.distanceTo(b), lcb = b.distanceTo(c), lat = THREE.MathUtils.clamp(a.distanceTo(target), 0.01, lab + lcb - 0.001);
  const ca = c.clone().sub(a), ba = b.clone().sub(a), ta = target.clone().sub(a);
  const ac_ab_0 = ang(ca, ba), ba_bc_0 = ang(a.clone().sub(b), c.clone().sub(b)), ac_at_0 = ang(ca, ta);
  const ac_ab_1 = Math.acos(THREE.MathUtils.clamp((lcb * lcb - lab * lab - lat * lat) / (-2 * lab * lat), -1, 1));
  const ba_bc_1 = Math.acos(THREE.MathUtils.clamp((lat * lat - lab * lab - lcb * lcb) / (-2 * lab * lcb), -1, 1));
  let axis0 = new V3().crossVectors(ca, ba);
  if (axis0.lengthSq() < 1e-8) axis0.crossVectors(ca, new V3(0, -1, 0.3));
  axis0.normalize();
  const qa0 = A.quaternion.clone(), qb0 = B.quaternion.clone();
  // 1. bend: set the triangle so the hand sits at the target's distance
  const agi = A.getWorldQuaternion(new THREE.Quaternion()).invert(), bgi = B.getWorldQuaternion(new THREE.Quaternion()).invert();
  A.quaternion.multiply(new THREE.Quaternion().setFromAxisAngle(axis0.clone().applyQuaternion(agi), ac_ab_1 - ac_ab_0));
  B.quaternion.multiply(new THREE.Quaternion().setFromAxisAngle(axis0.clone().applyQuaternion(bgi), ba_bc_1 - ba_bc_0));
  // 2. aim: swing the whole chain so the hand lands on the target
  A.updateWorldMatrix(false, true);
  const c1 = C.getWorldPosition(new V3()).sub(a).normalize(), want = ta.clone().normalize();
  const rw = new THREE.Quaternion().setFromUnitVectors(c1, want);
  const aw = A.getWorldQuaternion(new THREE.Quaternion()), pw = A.parent.getWorldQuaternion(new THREE.Quaternion()).invert();
  A.quaternion.copy(pw.multiply(rw.multiply(aw)));
  if (weight < 1) { A.quaternion.copy(qa0.slerp(A.quaternion, weight)); B.quaternion.copy(qb0.slerp(B.quaternion, weight)); }
}

// How fast a locomotion clip carries the body over the ground (m/s), read off the planted foot, so play rate can
// match the sim's real speed and the feet stop sliding. Measured once per clip on a scratch copy.
export function strideSpeed(def, name, feet) {
  def.speeds = def.speeds || new Map();
  if (def.speeds.has(name)) return def.speeds.get(name);
  const clip = def.clips.get(name); if (!clip) return 0;
  const rig = instance(def), u = rig.userData, act = u.mixer.clipAction(clip); act.play();
  const N = 48, pos = [];
  for (let i = 0; i <= N; i++) {
    u.mixer.setTime(clip.duration * i / N); rig.updateMatrixWorld(true);
    pos.push(feet.map(f => u.bones[f] ? u.bones[f].getWorldPosition(new V3()) : null));
  }
  // a planted foot slides backward under the body at ground speed: take frames where the foot is near its lowest
  // and moving backward (-Z, the model's facing is +Z), and use the median so swing-phase frames can't skew it
  const samples = [];
  for (let k = 0; k < feet.length; k++) {
    const ys = pos.map(p => p[k] ? p[k].y : 0), lo = Math.min(...ys), hi = Math.max(...ys);
    for (let i = 1; i <= N; i++) {
      const p0 = pos[i - 1][k], p1 = pos[i][k]; if (!p0 || !p1) continue;
      const dz = p1.z - p0.z;
      if (p1.y - lo > 0.25 * (hi - lo) + 0.01 || dz >= 0) continue;
      samples.push(-dz / (clip.duration / N));
    }
  }
  samples.sort((x, y) => x - y);
  const n = samples.length, sum = 0;
  const v = n ? samples[n >> 1] : 0;
  def.speeds.set(name, v);
  return v;
}

// Rotate a bone chain by a world-space rotation, shared out along the chain (shares add up to the whole).
// Used for look-at (head and spine turn toward a target) and for procedural hit kicks (the spine snaps away from a blow).
const _q1 = new THREE.Quaternion(), _q2 = new THREE.Quaternion(), _id = new THREE.Quaternion();
export function rotateChain(bones, shares, rotWorld, weight = 1) {
  bones.forEach((b, i) => {
    if (!b || !b.parent) return;
    const part = _q1.copy(_id).slerp(rotWorld, shares[i] * weight);
    const bw = b.getWorldQuaternion(_q2);
    const pw = b.parent.getWorldQuaternion(new THREE.Quaternion()).invert();
    b.quaternion.copy(pw.multiply(part.multiply(bw)));
  });
}
// head and spine turn toward a target, within a cone around the body's facing
export function lookAtChain(rig, bones, shares, target, maxDeg, weight) {
  const head = bones[bones.length - 1]; if (!head || weight < 0.01) return;
  const h = head.getWorldPosition(new V3());
  const fwd = new V3(0, 0, 1).applyQuaternion(rig.getWorldQuaternion(new THREE.Quaternion()));
  const want = target.clone().sub(h).normalize();
  const R = new THREE.Quaternion().setFromUnitVectors(fwd, want);
  const ang = 2 * Math.acos(Math.min(1, Math.abs(R.w))), max = maxDeg * Math.PI / 180;
  if (ang > max) R.slerp(_id, 1 - max / ang);
  rotateChain(bones, shares, R, weight);
}
// a foot pinned to a world point while it's planted (two-bone leg IK); re-plants when the body has moved too far
export function footLock(st, rig, legs, planted, dt) {
  st.w = THREE.MathUtils.clamp((st.w || 0) + (planted ? dt / 0.1 : -dt / 0.12), 0, 1);
  legs.forEach((leg, i) => {
    const [up, low, foot] = leg; if (!up || !low || !foot) return;
    const now = foot.getWorldPosition(new V3());
    if (!planted || !st.pins) st.pins = st.pins || [];
    if (!planted) { st.pins[i] = null; return; }
    const reach = up.getWorldPosition(new V3()).distanceTo(low.getWorldPosition(new V3())) + low.getWorldPosition(new V3()).distanceTo(now);
    if (!st.pins[i] || st.pins[i].distanceTo(now) > 0.35 * reach || up.getWorldPosition(new V3()).distanceTo(st.pins[i]) > 0.98 * reach) st.pins[i] = now.clone();
    if (st.w > 0) twoBoneIK(up, low, foot, st.pins[i], st.w);
  });
}
