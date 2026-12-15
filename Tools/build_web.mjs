// Lean web copy of the ChoreoRoom for hosting (Vercel): only the files the page loads.
// Spider-Man clips are cut to the ones his pools use. Usage: node Tools/build_web.mjs  ->  ChoreoRoom/dist
import fs from 'fs'; import path from 'path'; import { fileURLToPath } from 'url';
const SRC = path.join(path.dirname(fileURLToPath(import.meta.url)), '..', 'ChoreoRoom'), OUT = path.join(SRC, 'dist');
fs.mkdirSync(OUT, { recursive: true });
for (const e of fs.readdirSync(OUT)) if (e !== '.vercel') fs.rmSync(path.join(OUT, e), { recursive: true, force: true });   // keep the Vercel project link
const copy = rel => { const to = path.join(OUT, rel); fs.mkdirSync(path.dirname(to), { recursive: true }); fs.cpSync(path.join(SRC, rel), to, { recursive: true }); };
// the pools, read straight out of models.js (the constant prefixes, then the object literal)
const src = fs.readFileSync(path.join(SRC, 'models.js'), 'utf8');
const consts = src.match(/^const SW = .*$/m)[0], pools = src.slice(src.indexOf('export const SPIDEY_POOLS = {') + 'export const SPIDEY_POOLS = '.length);
const lit = pools.slice(0, pools.indexOf('\n};') + 3);
const used = new Set(Object.values(new Function(consts + '\nreturn ' + lit)()).flat());
for (const f of ['index.html', 'manifest.webmanifest', 'icon.svg', 'viewer.js', 'models.js', 'mobile.js', 'sim.js', 'moves.js', 'arena.js', 'lib', 'models/rhino', 'models/cars',
                 'models/spidey/spidey.glb', 'models/spidey/tex', 'models/spidey/clips/clips.json']) copy(f);
let n = 0, miss = [];
for (const k of used) { const f = `models/spidey/clips/${k}.glb`; if (fs.existsSync(path.join(SRC, f))) { copy(f); n++; } else miss.push(k); }
fs.writeFileSync(path.join(OUT, 'vercel.json'), JSON.stringify({ headers: [
  { source: '/models/(.*)', headers: [{ key: 'Cache-Control', value: 'public, max-age=604800, immutable' }] },
  { source: '/lib/(.*)', headers: [{ key: 'Cache-Control', value: 'public, max-age=604800, immutable' }] }] }, null, 1));
fs.writeFileSync(path.join(OUT, '.vercelignore'), ['.env*', '.gitignore'].join(String.fromCharCode(10)));
const size = d => fs.readdirSync(d, { withFileTypes: true }).reduce((s, e) => s + (e.isDirectory() ? size(path.join(d, e.name)) : fs.statSync(path.join(d, e.name)).size), 0);
console.log(`web build: ${n} Spider-Man clips of ${used.size} pooled, ${(size(OUT) / 1048576).toFixed(0)} MB`, miss.length ? 'missing: ' + miss.join(', ') : '');
