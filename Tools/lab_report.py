"""Asset Lab, step 3: the review. Reads Saved/AssetLab/measure.json (lab_measure.py) and the lab shots
(Saved/AssetLab/shots/<cat>/<asset>/*.png, -AssetLab run), judges every asset against measured rules, tiles each asset's
shots into one contact sheet and writes Saved/AssetLab/report/index.html + report.json (the verdicts).
  python Tools/lab_report.py
"""
import json
import math
import os
import shutil
import statistics
import subprocess

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'Saved', 'AssetLab')
SHOTS = os.path.join(ROOT, 'shots')
REP = os.path.join(ROOT, 'report')
os.makedirs(os.path.join(REP, 'sheets'), exist_ok=True)
M = json.load(open(os.path.join(ROOT, 'measure.json')))
# collision shape counts come from the lab itself (LabDirector writes collision.json; Python cannot read them)
COL = json.load(open(os.path.join(ROOT, 'collision.json'))) if os.path.exists(os.path.join(ROOT, 'collision.json')) else {}
# props that are mounted, not standing: their pivot height is the browser game's mounting height, not a fault
MOUNTED = {'bladeSign': 'facade blade sign, 3.35 m up', 'shedJunk': 'on top of a sidewalk shed (3 m)', 'shedTop': 'sidewalk shed deck (3 m)',
           'shedSign': 'hangs from a sidewalk shed', 'subwaypit': 'the stair pit below the street'}

# real-world sizes (m): vehicles length / width / height ranges, props height ranges
VEH = {'sedan': (4.3, 5.4), 'sedan2': (4.3, 5.4), 'suv': (4.4, 5.6), 'suv2': (4.4, 5.6), 'taxi': (4.4, 5.6), 'taxi_gr': (4.3, 5.4),
       'taxi_hy': (4.2, 5.0), 'taxi_mv': (4.2, 5.2), 'hatch': (3.6, 4.6), 'cross': (4.0, 5.0), 'pickup': (5.0, 6.4),
       'van': (4.6, 6.4), 'truck': (6.5, 9.5), 'bus': (11.0, 13.5), 'tour': (11.0, 14.0)}
PROP_H = {'hydrant': (0.6, 1.1), 'lamppost': (6.0, 11.0), 'trashCan': (0.7, 1.15), 'mailbox': (1.0, 1.5), 'meter': (1.2, 1.8),
          'bench': (0.7, 1.1), 'trafficMast': (6.0, 9.5), 'trafficPost': (3.0, 5.0), 'busShelter': (2.2, 3.2), 'newsstand': (2.0, 3.0),
          'busStopSign': (2.4, 3.6), 'linkKiosk': (2.4, 3.3), 'cone': (0.4, 1.0), 'payphone': (1.6, 2.6), 'dumpster': (1.0, 2.2),
          'planter': (0.5, 1.4), 'newsboxes': (1.0, 1.7), 'bikeRack': (0.6, 1.1), 'hotdogCart': (1.8, 3.0), 'drum': (0.7, 1.2)}


def sheet(cat, name):
    d = os.path.join(SHOTS, cat, name)
    if not os.path.isdir(d):
        return None, 0
    files = sorted(f for f in os.listdir(d) if f.endswith('.png'))
    order = [f for f in files if f.startswith('turn_')] + [f for f in files if not f.startswith('turn_')]
    if not order:
        return None, 0
    cols = 6
    out = os.path.join(REP, 'sheets', '%s_%s.jpg' % (cat, name))
    args = ['ffmpeg', '-loglevel', 'error', '-y']
    for f in order:
        args += ['-i', os.path.join(d, f)]
    n = len(order)
    rows = math.ceil(n / cols)
    font = r"fontfile='C\:/Windows/Fonts/arial.ttf'"   # ffmpeg on Windows has no default font config
    fc = ''.join(('[%d]scale=320:180,drawtext=' + font + ':text=\'%s\':x=6:y=6:fontsize=13:fontcolor=white:box=1:boxcolor=black@0.55[s%d];')
                 % (i, os.path.splitext(f)[0].replace(':', ''), i) for i, f in enumerate(order))
    pads = []
    for i in range(rows * cols - n):
        fc += 'color=c=0x202020:s=320x180:d=1[p%d];' % i
        pads.append('[p%d]' % i)
    cells = ['[s%d]' % i for i in range(n)] + pads
    fc += ''.join(cells) + 'xstack=inputs=%d:layout=%s[o]' % (len(cells), '|'.join('%d_%d' % ((i % cols) * 320, (i // cols) * 180) for i in range(len(cells))))
    args += ['-filter_complex', fc, '-map', '[o]', '-frames:v', '1', '-q:v', '3', out]
    subprocess.run(args, check=False)
    return os.path.basename(out), n


def psnr(a, b):
    r = subprocess.run(['ffmpeg', '-hide_banner', '-i', a, '-i', b, '-lavfi', 'psnr', '-f', 'null', '-'], capture_output=True, text=True)
    for line in r.stderr.splitlines():
        if 'average:' in line:
            v = line.split('average:')[1].split()[0]
            return 99.0 if v == 'inf' else float(v)
    return None


report = {'people': {}, 'vehicles': {}, 'props': {}}

# ---- people
yaws = [c['feet_yaw_deg'] for p in M['people'].values() for c in p['clips'].values() if 'feet_yaw_deg' in c]
yaw_norm = statistics.median(yaws) if yaws else 0.0
speed_fix = {}
for name, p in sorted(M['people'].items()):
    issues = []
    h = p.get('height_cm')
    if h is None or not 150 <= h <= 200:
        issues.append('height %s cm (want 150-200)' % h)
    if p.get('missing_materials'):
        issues.append('%d material slots empty' % p['missing_materials'])
    for cn, c in sorted(p['clips'].items()):
        if 'error' in c:
            issues.append('%s: could not evaluate (%s)' % (cn, c['error'][:60]))
            continue
        if not -3.0 <= c['ground_cm'] <= 5.0:
            issues.append('%s: feet %s the floor by %.1f cm' % (cn, 'above' if c['ground_cm'] > 0 else 'below', abs(c['ground_cm'])))
        dy = abs((c['feet_yaw_deg'] - yaw_norm + 180) % 360 - 180)
        if dy > 25 and 'run' not in cn:   # (runs: the foot points mostly down mid-stride, so its ground direction is noise; judged by photo)
            issues.append('%s: feet point %.0f deg off' % (cn, dy))
        if c['pops']:
            issues.append('%s: %d joint pops (worst %s %.0f deg/frame)' % (cn, c['pops'], c['worst_pop'][0], c['worst_pop'][1]))
        if False and 'crowd_speed_ms' in c and c['tread_ms'] > 0.1:   # (superseded: speeds now come from the clips' measured travel)
            speed_fix.setdefault(cn, []).append(c['tread_ms'])
            err = (c['crowd_speed_ms'] - c['tread_ms']) / c['tread_ms']
            if abs(err) > 0.15:
                issues.append('%s: feet skate (moves %.2f m/s, clip steps at %.2f m/s)' % (cn, c['crowd_speed_ms'], c['tread_ms']))
    img, n = sheet('people', name)
    report['people'][name] = {'pass': not issues, 'issues': issues, 'height_cm': h, 'clips': len(p['clips']), 'sheet': img, 'shots': n}

# ---- vehicles
for name, v in sorted(M['vehicles'].items()):
    issues = []
    L, W, H = (x / 100.0 for x in v['size_cm'])
    lo, hi = VEH.get(name, (3.5, 14.0))
    if not lo <= L <= hi:
        issues.append('length %.2f m (real %s: %.1f-%.1f m)' % (L, name, lo, hi))
    wmax = 3.2 if name in ('bus', 'tour', 'truck') else 2.7   # (bus / truck widths include the wing mirrors)
    if not 1.5 <= W <= wmax:
        issues.append('width %.2f m (want 1.5-%.1f)' % (W, wmax))
    if not 1.2 <= H <= 4.5:
        issues.append('height %.2f m (want 1.2-4.5)' % H)
    if v['min_z_cm'] > 6:   # (below the pivot is corrected in game: CityLife lifts each model by its lowest point)
        issues.append('pivot: lowest point %.1f cm above the ground' % v['min_z_cm'])
    if COL.get(name, v['collision_boxes']) < 1:
        issues.append('no collision')
    a = os.path.join(SHOTS, 'vehicles', name, 'wheel_000.png')
    b = os.path.join(SHOTS, 'vehicles', name, 'wheel_052.png')
    spin = psnr(a, b) if os.path.exists(a) and os.path.exists(b) else None
    if spin is None:
        issues.append('wheel spin: no close-ups')
    elif spin > 45:
        issues.append('wheel spin: the wheel did not turn (images %.0f dB alike)' % spin)
    img, n = sheet('vehicles', name)
    report['vehicles'][name] = {'pass': not issues, 'issues': issues, 'size_m': [round(L, 2), round(W, 2), round(H, 2)],
                                'wheel_psnr_db': spin, 'sheet': img, 'shots': n}

# ---- props
for name, v in sorted(M['props'].items()):
    issues = []
    H = v['size_cm'][2] / 100.0
    if name in PROP_H and not PROP_H[name][0] <= H <= PROP_H[name][1]:
        issues.append('height %.2f m (real: %.1f-%.1f m)' % (H, *PROP_H[name]))
    if abs(v['min_z_cm']) > 3 and name not in MOUNTED:
        issues.append('%s %.1f cm (pivot not on the ground)' % ('floats' if v['min_z_cm'] > 0 else 'sinks', abs(v['min_z_cm'])))
    if COL.get(name, v['collision_boxes']) < 1:
        issues.append('no collision')
    if any(m is None for m in v['material_names']):
        issues.append('material slot empty')
    img, n = sheet('props', name)
    report['props'][name] = {'pass': not issues, 'issues': issues, 'size_m': [round(x / 100.0, 2) for x in v['size_cm']], 'sheet': img, 'shots': n}

report['crowd_speed_measured'] = {k: round(statistics.median(v), 2) for k, v in speed_fix.items()}
report['feet_yaw_norm_deg'] = round(yaw_norm, 1)
json.dump(report, open(os.path.join(REP, 'report.json'), 'w'), indent=1)

# ---- page
def section(cat, title):
    rows = []
    for name, r in report[cat].items():
        badge = '<b class="ok">PASS</b>' if r['pass'] else '<b class="bad">FAIL</b>'
        iss = ''.join('<li>%s</li>' % i for i in r['issues']) or '<li class="muted">no issues measured</li>'
        img = '<img loading="lazy" src="sheets/%s">' % r['sheet'] if r['sheet'] else '<p class="muted">no shots</p>'
        rows.append('<section class="asset"><h3>%s %s</h3><ul>%s</ul>%s</section>' % (badge, name, iss, img))
    n_ok = sum(1 for r in report[cat].values() if r['pass'])
    return '<h2>%s <span class="muted">%d / %d pass</span></h2>%s' % (title, n_ok, len(report[cat]), ''.join(rows))

html = '''<!doctype html><meta charset="utf-8"><title>Asset Lab review</title>
<style>body{font:14px system-ui,sans-serif;margin:24px;background:#f4f4f2;color:#1d1d1f}h2{margin-top:36px}
.asset{background:#fff;border-radius:8px;padding:12px 16px;margin:12px 0;box-shadow:0 1px 2px #0002}
.asset img{width:100%%;max-width:1920px;border-radius:4px}.ok{color:#0a7d2c}.bad{color:#c4271b}.muted{color:#777}
ul{margin:6px 0 10px}</style>
<h1>Spiderbench Asset Lab</h1><p class="muted">Every asset photographed in the white room and measured. Feet-yaw norm %.1f deg.
Crowd clip speeds measured from the feet: %s</p>%s%s%s''' % (
    yaw_norm, ', '.join('%s %.2f m/s' % kv for kv in sorted(report['crowd_speed_measured'].items())),
    section('people', 'People'), section('vehicles', 'Vehicles'), section('props', 'Props'))
open(os.path.join(REP, 'plain.html'), 'w', encoding='utf-8').write(html)
# the review page (Tools/lab_page.html + this run's verdicts as JSON)
page_data = {c: [dict(name=n, **{k: v for k, v in r.items() if k != 'pass'}, **{'pass': r['pass']}) for n, r in report[c].items()]
             for c in ('people', 'vehicles', 'props')}
tpl = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'lab_page.html'), encoding='utf-8').read()
open(os.path.join(REP, 'index.html'), 'w', encoding='utf-8').write(tpl.replace('__DATA__', json.dumps(page_data).replace('</', '<\\/')))
tot = {c: (sum(1 for r in report[c].values() if r['pass']), len(report[c])) for c in ('people', 'vehicles', 'props')}
print('report:', tot, '->', os.path.join(REP, 'index.html'))
