// Parallel batch test: many fights per scenario and skill level across worker threads, no rendering.
//   node batch.mjs [fightsPerCell=24] [seconds=180]
// Prints how each stunt plays out and every rule bug it caught (with the seed to replay it in the viewer).
import { Worker, isMainThread, parentPort, workerData } from 'node:worker_threads';
import { cpus } from 'node:os';
import { writeFileSync } from 'node:fs';
import { createWorld, step, SCENARIOS, K } from './sim.js';

function runFight(job) {
  const w = createWorld(job);
  let n = 0;
  while (!w.over && n < 1e6) { step(w, K.DT); n++; }
  return { ...job, t: +w.t.toFixed(1), winner: w.winner || 'none', rhinoHp: Math.round(w.r.hp), spideyHp: Math.round(w.s.hp), stats: w.stats, issues: w.issues, issueCount: w.issueCount };
}

if (!isMainThread) {
  parentPort.postMessage(workerData.jobs.map(runFight));
} else {
  const per = +(process.argv[2] || 24), secs = +(process.argv[3] || 180);
  const jobs = [];
  let seed = 1;
  for (const scenario of Object.keys(SCENARIOS)) for (const skill of [0.4, 0.75, 0.95]) for (let i = 0; i < per; i++) jobs.push({ seed: seed++, scenario, skill, limit: secs });
  const nW = Math.max(1, Math.min(cpus().length - 2, 16));
  const chunks = Array.from({ length: nW }, (_, i) => jobs.filter((_, j) => j % nW === i));
  const t0 = Date.now();
  const results = (await Promise.all(chunks.map(c => new Promise((res, rej) => {
    const wk = new Worker(new URL(import.meta.url), { workerData: { jobs: c } });
    wk.on('message', res); wk.on('error', rej);
  })))).flat();
  console.log(`${results.length} fights on ${nW} threads in ${((Date.now() - t0) / 1000).toFixed(1)}s\n`);

  const keys = ['charges', 'carsRammed', 'pillarCrashes', 'wallCrashes', 'carsThrown', 'catches', 'steals', 'carsThrownBySpidey', 'carHitsOnRhino', 'rescues',
    'dodges', 'perfectDodges', 'counters', 'swings', 'perches', 'perchShaken', 'legWebs', 'trips', 'wraps', 'cocoons', 'tearFrees', 'comboHits', 'lungeHits',
    'stunsShrugged', 'rHitsPunch', 'rHitsSlam', 'rHitsCharge', 'rHitsCar', 'rHitsTear', 'downs', 'pillarsBroken', 'phase2', 'punches', 'slams', 'punishes', 'leaps', 'taunts', 'rHitsQuake'];
  const report = {};
  for (const scenario of Object.keys(SCENARIOS)) for (const skill of [0.4, 0.75, 0.95]) {
    const rs = results.filter(r => r.scenario === scenario && r.skill === skill);
    const avg = k => rs.reduce((a, r) => a + (r.stats[k] || 0), 0) / rs.length;
    const cell = {
      fights: rs.length,
      spideyWins: rs.filter(r => r.winner === 'spidey').length, rhinoWins: rs.filter(r => r.winner === 'rhino').length,
      avgTime: +(rs.reduce((a, r) => a + r.t, 0) / rs.length).toFixed(0),
      avgRhinoHpLeft: Math.round(rs.reduce((a, r) => a + r.rhinoHp, 0) / rs.length),
      perMinute: {},
    };
    const mins = rs.reduce((a, r) => a + r.t, 0) / 60 / rs.length;
    for (const k of keys) { const v = avg(k); if (v) cell.perMinute[k] = +(v / mins).toFixed(2); }
    // design health: how much of the fight Rhino spends helpless, and how often he swings at Spider-Man
    const tot = rs.reduce((a, r) => a + Object.entries(r.stats).filter(([k]) => k.startsWith('st_')).reduce((b, [, v]) => b + v, 0), 0);
    const helpless = ['Stunned', 'Cocooned', 'Roar', 'TearFree', 'Stagger'].reduce((a, st) => a + rs.reduce((b, r) => b + (r.stats['st_' + st] || 0), 0), 0);
    cell.helplessPct = +(100 * helpless / tot).toFixed(1);
    cell.rhinoAttacksPerMin = +(['punches', 'slams', 'charges', 'carsThrown', 'leaps'].reduce((a, k) => a + avg(k), 0) / mins).toFixed(1);
    report[`${scenario}@${skill}`] = cell;
  }
  for (const [k, c] of Object.entries(report)) {
    const bad = (c.helplessPct > 30 ? ' HELPLESS>30%' : '') + (c.rhinoAttacksPerMin < 6 && k.startsWith('brawl') ? ' PASSIVE<6/min' : '');
    console.log(`== ${k.padEnd(14)} spidey ${c.spideyWins} rhino ${c.rhinoWins} /${c.fights}  avg ${c.avgTime}s  rhino hp left ${c.avgRhinoHpLeft}  helpless ${c.helplessPct}%  rhino attacks ${c.rhinoAttacksPerMin}/min${bad}`);
    console.log('   per min: ' + Object.entries(c.perMinute).map(([a, b]) => `${a} ${b}`).join(' | '));
  }
  // bugs: how many fights each one showed up in, and a seed to replay it
  const bugs = {};
  for (const r of results) for (const i of r.issues) {
    const b = bugs[i.type] || (bugs[i.type] = { fights: 0, total: 0, example: null });
    b.fights++; b.total += r.issueCount[i.type];
    if (!b.example) b.example = `?scenario=${r.scenario}&seed=${r.seed}&skill=${r.skill}  t=${i.t}s  ${i.detail}`;
  }
  console.log('\n== rule bugs caught');
  if (!Object.keys(bugs).length) console.log('   none');
  for (const [k, b] of Object.entries(bugs)) console.log(`   ${k.padEnd(20)} in ${b.fights} fights (${b.total}x)  replay: ${b.example}`);
  writeFileSync(new URL('./report.json', import.meta.url), JSON.stringify({ when: new Date().toISOString(), report, bugs }, null, 1));
}
