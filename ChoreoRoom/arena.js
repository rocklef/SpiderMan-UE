// The stage: a stunt-rehearsal hall in the style of a game studio's test level. A measured prototype-grid floor,
// concrete panel walls with height marks, a lighting truss where the webs anchor, hazard-wrapped columns.
// Everything is drawn into canvases here, so nothing is downloaded.
import * as THREE from 'three';
import { mergeGeometries } from './lib/addons/utils/BufferGeometryUtils.js';

const cache = {};
function canvasTex(key, size, draw, repeat, srgb = true) {
  if (!cache[key]) {
    const c = document.createElement('canvas'); c.width = c.height = size;
    draw(c.getContext('2d'), size);
    const t = new THREE.CanvasTexture(c);
    t.wrapS = t.wrapT = THREE.RepeatWrapping; t.anisotropy = 8;
    if (srgb) t.colorSpace = THREE.SRGBColorSpace;
    cache[key] = t;
  }
  const t = cache[key].clone(); t.needsUpdate = true; t.repeat.set(...repeat); return t;
}
const noise = (g, s, n, a) => { for (let i = 0; i < n; i++) { g.fillStyle = `rgba(${Math.random() < .5 ? '0,0,0' : '255,255,255'},${a * Math.random()})`; g.fillRect(Math.random() * s, Math.random() * s, 2 + Math.random() * 3, 2 + Math.random() * 3); } };

// one tile = 4 m: 1 m lines, 0.5 m ticks, a bolder edge every 4 m
function floorTile(g, s) {
  g.fillStyle = '#b9bec4'; g.fillRect(0, 0, s, s); noise(g, s, 9000, 0.06);
  const m = s / 4;
  g.strokeStyle = 'rgba(60,68,78,.45)'; g.lineWidth = 3;
  for (let i = 1; i < 4; i++) { g.beginPath(); g.moveTo(i * m, 0); g.lineTo(i * m, s); g.moveTo(0, i * m); g.lineTo(s, i * m); g.stroke(); }
  g.strokeStyle = 'rgba(70,78,88,.18)'; g.lineWidth = 1;
  for (let i = 0; i < 8; i++) { const p = (i + 0.5) * m / 2; g.beginPath(); g.moveTo(p, 0); g.lineTo(p, 10); g.moveTo(0, p); g.lineTo(10, p); g.stroke(); }
  g.strokeStyle = 'rgba(55,62,72,.55)'; g.lineWidth = 5; g.strokeRect(0, 0, s, s);
}
function floorRough(g, s) { g.fillStyle = '#9a9a9a'; g.fillRect(0, 0, s, s); for (let i = 0; i < 260; i++) { g.fillStyle = `rgba(${Math.random() < .5 ? 40 : 200},${Math.random() < .5 ? 40 : 200},${Math.random() < .5 ? 40 : 200},.08)`; const r = 20 + Math.random() * 90; g.beginPath(); g.arc(Math.random() * s, Math.random() * s, r, 0, 7); g.fill(); } }
// one tile = 3 x 3 m concrete panel with tie holes
function wallTile(g, s) {
  g.fillStyle = '#e2dfd9'; g.fillRect(0, 0, s, s); noise(g, s, 14000, 0.06);
  for (let i = 0; i < 40; i++) { g.fillStyle = `rgba(120,110,100,${0.03 * Math.random()})`; g.fillRect(0, Math.random() * s, s, 3 + Math.random() * 20); }
  g.strokeStyle = 'rgba(90,85,80,.45)'; g.lineWidth = 3; g.strokeRect(1.5, 1.5, s - 3, s - 3);
  g.fillStyle = 'rgba(80,75,70,.5)';
  for (const x of [0.17, 0.5, 0.83]) for (const y of [0.17, 0.5, 0.83]) { g.beginPath(); g.arc(x * s, y * s, 5, 0, 7); g.fill(); }
}
function hazard(g, s) { g.fillStyle = '#f4f4f2'; g.fillRect(0, 0, s, s); g.fillStyle = '#d01f1f'; for (let i = -s; i < s * 2; i += s / 4) { g.beginPath(); g.moveTo(i, 0); g.lineTo(i + s / 8, 0); g.lineTo(i + s / 8 - s, s); g.lineTo(i - s, s); g.fill(); } }
function ruler(g, s) {   // 0..12 m height scale, drawn on a tall strip
  g.clearRect(0, 0, s, s); g.fillStyle = 'rgba(255,255,255,.9)'; g.fillRect(s * 0.35, 0, s * 0.3, s);
  g.fillStyle = '#1d1f22'; g.font = `bold ${s / 26}px Segoe UI, sans-serif`; g.textAlign = 'left';
  for (let m = 0; m <= 12; m++) {
    const y = s - (m / 12) * s;
    g.fillRect(s * 0.35, y - 3, m % 2 ? s * 0.15 : s * 0.3, 6);
    if (m && m < 12) g.fillText(m + ' m', s * 0.68, y + s / 70);
    for (let k = 1; k < 4 && m < 12; k++) g.fillRect(s * 0.35, y - (k / 48) * s - 1, s * 0.06, 2);
  }
  g.fillStyle = '#d01f1f'; g.fillRect(s * 0.35, 0, 6, s);
}
function label(text, w = 1024, h = 256, color = '#1d1f22') {
  const c = document.createElement('canvas'); c.width = w; c.height = h; const g = c.getContext('2d');
  g.fillStyle = color; g.font = `800 ${h * 0.62}px Segoe UI, sans-serif`; g.textBaseline = 'middle'; g.fillText(text, 0, h / 2);
  const t = new THREE.CanvasTexture(c); t.colorSpace = THREE.SRGBColorSpace; t.anisotropy = 8; return t;
}

// a soft studio environment for reflections (a white box with light panels), made once per renderer
let envTex = null;
export function studioEnv(renderer) {
  if (envTex) return envTex;
  const s = new THREE.Scene();
  const room = new THREE.Mesh(new THREE.BoxGeometry(30, 14, 30), new THREE.MeshStandardMaterial({ color: 0xb9bcc0, side: THREE.BackSide }));
  room.position.y = 6; s.add(room);
  const panel = (w, h, x, y, z, ry, rx, k) => { const m = new THREE.Mesh(new THREE.PlaneGeometry(w, h), new THREE.MeshBasicMaterial({ color: new THREE.Color(k, k, k * 0.97) })); m.position.set(x, y, z); m.rotation.set(rx, ry, 0); s.add(m); };
  for (let i = -2; i <= 2; i++) panel(18, 1.4, 0, 12.9, i * 5, 0, Math.PI / 2, 6);
  panel(10, 6, -14.9, 6, 0, Math.PI / 2, 0, 3); panel(10, 6, 14.9, 6, 0, -Math.PI / 2, 0, 1.6);
  const pm = new THREE.PMREMGenerator(renderer);
  envTex = pm.fromScene(s, 0.035).texture; pm.dispose();
  return envTex;
}

export function buildArena(sc, K, world) {
  const H = K.HALF / 100, CEIL = K.CEIL / 100, WALL = Math.ceil(CEIL) + 1;
  const std = o => new THREE.MeshStandardMaterial(o);
  const add = (m, cast = true, recv = true) => { m.castShadow = cast; m.receiveShadow = recv; sc.add(m); return m; };

  // light: a big soft key from the truss, a cool fill, and the studio environment for the bounce
  sc.add(new THREE.HemisphereLight(0xf4f6f8, 0x8a8580, 0.35));
  const key = new THREE.DirectionalLight(0xfff6ea, 2.1); key.position.set(14, 36, 9); key.castShadow = true;
  key.shadow.mapSize.set(4096, 4096); Object.assign(key.shadow.camera, { left: -H - 2, right: H + 2, top: H + 2, bottom: -H - 2, near: 5, far: 90 });
  key.shadow.bias = -0.0004; key.shadow.normalBias = 0.03; key.shadow.radius = 3;
  sc.add(key);
  const fill = new THREE.DirectionalLight(0xdfe8f5, 0.6); fill.position.set(-20, 14, -16); sc.add(fill);

  // floor: measured grid, 4 m tiles, with a slightly worn finish
  const floor = add(new THREE.Mesh(new THREE.PlaneGeometry(H * 2, H * 2), std({
    map: canvasTex('floor', 1024, floorTile, [H / 2, H / 2]), roughnessMap: canvasTex('floorR', 512, floorRough, [3, 3], false), roughness: 0.85, metalness: 0,
  })), false, true);
  floor.rotation.x = -Math.PI / 2;
  // centre mark, boundary line and the zone where the fight starts
  const flat = (geo, color, y = 0.012, op = 1) => { const m = new THREE.Mesh(geo, new THREE.MeshBasicMaterial({ color, transparent: op < 1, opacity: op, depthWrite: false })); m.rotation.x = -Math.PI / 2; m.position.y = y; m.renderOrder = 1; sc.add(m); return m; };
  flat(new THREE.RingGeometry(3.85, 4, 96), 0xd01f1f);
  flat(new THREE.RingGeometry(0.0, 0.25, 32), 0xd01f1f);
  const edge = new THREE.Shape(); edge.moveTo(-H, -H); edge.lineTo(H, -H); edge.lineTo(H, H); edge.lineTo(-H, H); edge.lineTo(-H, -H);
  const hole = new THREE.Path(); const e = H - 0.6; hole.moveTo(-e, -e); hole.lineTo(-e, e); hole.lineTo(e, e); hole.lineTo(e, -e); hole.lineTo(-e, -e); edge.holes.push(hole);
  const band = flat(new THREE.ShapeGeometry(edge), 0xffffff, 0.011); band.material = std({ map: canvasTex('haz', 256, hazard, [24, 24]), roughness: 0.7, polygonOffset: true, polygonOffsetFactor: -2 });
  band.receiveShadow = true;
  // floor coordinates every 4 m along two edges
  for (let m = -H + 4; m < H; m += 4) for (const [x, z, ry] of [[m, H - 1.6, 0], [-H + 1.6, m, Math.PI / 2]]) {
    const t = new THREE.Mesh(new THREE.PlaneGeometry(1.6, 0.4), new THREE.MeshBasicMaterial({ map: label(`${m > 0 ? '+' : ''}${m}`, 512, 128, '#59616b'), transparent: true, depthWrite: false }));
    t.rotation.set(-Math.PI / 2, 0, ry); t.position.set(x + 0.5, 0.013, z); sc.add(t);
  }

  // walls: cast concrete panels, a red skirting band, a height scale and the stage name
  const wallMat = std({ map: canvasTex('wall', 1024, wallTile, [H * 2 / 3, WALL / 3]), roughness: 0.92 });
  const skirt = std({ map: canvasTex('haz2', 256, hazard, [H * 2 / 0.8, 1]), roughness: 0.6 });
  [[0, -H, 0], [0, H, Math.PI], [-H, 0, Math.PI / 2], [H, 0, -Math.PI / 2]].forEach(([x, z, ry], i) => {
    const wl = add(new THREE.Mesh(new THREE.PlaneGeometry(H * 2, WALL), wallMat), false, true); wl.position.set(x, WALL / 2, z); wl.rotation.y = ry;
    const sk = add(new THREE.Mesh(new THREE.PlaneGeometry(H * 2, 0.8), skirt), false, true); sk.position.set(x, 0.4, z); sk.rotation.y = ry; sk.translateZ(0.02);
    const rl = new THREE.Mesh(new THREE.PlaneGeometry(1.4, WALL * 12 / 12), new THREE.MeshBasicMaterial({ map: canvasTex('ruler', 1024, ruler, [1, 1]), transparent: true }));
    rl.scale.y = 12 / WALL; rl.position.set(x, 6, z); rl.rotation.y = ry; rl.translateX(-H + 3); rl.translateZ(0.03); sc.add(rl);
    const name = new THREE.Mesh(new THREE.PlaneGeometry(9, 2.25), new THREE.MeshBasicMaterial({ map: label(i % 2 ? 'STAGE B' : 'STUNT HALL', 1024, 256, '#c9c4bd'), transparent: true, depthWrite: false }));
    name.position.set(x, 10.5, z); name.rotation.y = ry; name.translateZ(0.03); name.translateX(4); sc.add(name);
  });

  // lighting truss over the floor: every web anchor hangs off one of these
  const steel = std({ color: 0x9aa1a8, roughness: 0.35, metalness: 0.85 });
  const lamp = new THREE.MeshBasicMaterial({ color: 0xfffbf2 });
  const truss = new THREE.Group();
  const chord = new THREE.CylinderGeometry(0.045, 0.045, 1, 6), lace = new THREE.CylinderGeometry(0.02, 0.02, 1, 5);
  const bars = [], lenses = [];
  const bar = (a, b, geo) => { const m = new THREE.Object3D(); const d = b.clone().sub(a); m.scale.y = d.length(); m.position.copy(a).addScaledVector(d, 0.5); m.quaternion.setFromUnitVectors(new THREE.Vector3(0, 1, 0), d.normalize()); m.updateMatrix(); bars.push(geo.clone().applyMatrix4(m.matrix)); };
  const run = (from, to) => {   // a 40 cm box truss between two points on the ceiling
    const dir = to.clone().sub(from).normalize(), side = new THREE.Vector3(-dir.z, 0, dir.x).multiplyScalar(0.2), up = new THREE.Vector3(0, 0.4, 0);
    const corners = [side.clone(), side.clone().negate(), side.clone().add(up), side.clone().negate().add(up)];
    for (const c of corners) bar(from.clone().add(c), to.clone().add(c), chord);
    const L = from.distanceTo(to), n = Math.round(L / 0.8);
    for (let i = 0; i < n; i++) {
      const p0 = from.clone().addScaledVector(dir, i * L / n), p1 = from.clone().addScaledVector(dir, (i + 1) * L / n);
      bar(p0.clone().add(corners[0]), p1.clone().add(corners[2]), lace); bar(p0.clone().add(corners[1]), p1.clone().add(corners[3]), lace);
    }
  };
  const y0 = CEIL - 0.2;
  for (let x = -H + 6; x <= H - 6; x += 6) run(new THREE.Vector3(x, y0, -H), new THREE.Vector3(x, y0, H));
  for (const z of [-12, 0, 12]) run(new THREE.Vector3(-H, y0 + 0.42, z), new THREE.Vector3(H, y0 + 0.42, z));
  for (let x = -H + 6; x <= H - 6; x += 12) for (const z of [-18, -6, 6, 18]) {
    bars.push(new THREE.BoxGeometry(1.2, 0.12, 0.5).toNonIndexed().translate(x, y0 - 0.12, z));
    lenses.push(new THREE.PlaneGeometry(1.1, 0.4).rotateX(Math.PI / 2).translate(x, y0 - 0.185, z));
  }
  truss.add(new THREE.Mesh(mergeGeometries(bars.map(g => g.index ? g.toNonIndexed() : g)), steel), new THREE.Mesh(mergeGeometries(lenses), lamp));
  sc.add(truss);
  // the roof deck above the truss
  const roof = new THREE.Mesh(new THREE.PlaneGeometry(H * 2, H * 2), std({ color: 0xd9d9d6, roughness: 0.95, side: THREE.BackSide }));
  roof.rotation.x = -Math.PI / 2; roof.position.y = WALL; sc.add(roof);

  // columns: board-formed concrete with a hazard wrap at the base; they fade when they block the shot
  const colTex = canvasTex('col', 512, wallTile, [2, 3]), hazTex = canvasTex('haz3', 256, hazard, [6, 1]);
  const pillars = world.pillars.map(pl => {
    const g = new THREE.Group();
    const r = K.PILLAR_R / 100, h = K.PILLAR_H / 100;
    const mat = std({ map: colTex, roughness: 0.9, transparent: true });
    const col = new THREE.Mesh(new THREE.CylinderGeometry(r, r * 1.04, h, 32), mat); col.position.y = h / 2; col.castShadow = col.receiveShadow = true; g.add(col);
    const wrapMat = std({ map: hazTex, roughness: 0.6, transparent: true });
    const wrap = new THREE.Mesh(new THREE.CylinderGeometry(r * 1.06, r * 1.06, 1.2, 32, 1, true), wrapMat); wrap.position.y = 0.6; g.add(wrap);
    const capM = new THREE.Mesh(new THREE.CylinderGeometry(r * 1.25, r * 1.04, 0.5, 32), mat); capM.position.y = h - 0.25; g.add(capM);
    g.position.set(pl.p.x / 100, 0, pl.p.y / 100);
    g.userData = { mats: [mat, wrapMat], r };
    sc.add(g); return g;
  });

  const _a = new THREE.Vector3(), _ab = new THREE.Vector3(), _p = new THREE.Vector3();
  return {
    pillars,
    // fade any column standing between the camera and what it's looking at
    update(cam, target, dt) {
      for (const g of pillars) {
        if (!g.visible) continue;
        _a.copy(cam.position); _ab.copy(target).sub(_a); _ab.y = 0; _a.y = 0;
        _p.copy(g.position).sub(_a); _p.y = 0;
        const t = clamp01(_p.dot(_ab) / Math.max(_ab.lengthSq(), 1e-4));
        const d = _p.distanceTo(_ab.clone().multiplyScalar(t));
        const want = t > 0.05 && t < 0.97 && d < g.userData.r + 1.2 ? 0.18 : 1;
        for (const m of g.userData.mats) { m.opacity += (want - m.opacity) * Math.min(1, dt * 8); m.depthWrite = m.opacity > 0.9; }
      }
    },
  };
}
const clamp01 = x => Math.max(0, Math.min(1, x));
