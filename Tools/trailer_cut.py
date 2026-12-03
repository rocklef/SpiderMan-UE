"""Cut the -Trailer capture into a trailer: Saved/Screenshots/WindowsEditor/trailer/F*.png + the SB_SHOT cuts in
Saved/Logs/<log>  ->  Renders/spiderbench_trailer.mp4

  title open -> the footage (graded teal/orange, 2.39:1 letterbox) with a white flash hit into every slow-motion stunt,
  a tagline over the first street shot -> fade to the end card. Sound is synthesized (sub drone, impacts on the stunt
  hits and the title, a riser into the end card): a placeholder bed until real music is dropped in.

  python Tools/trailer_cut.py [trailer_full.log]
"""
import os
import re
import subprocess
import sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
FR = 30
LOG = os.path.join(ROOT, 'Saved', 'Logs', sys.argv[1] if len(sys.argv) > 1 else 'trailer_full.log')
FRAMES = os.path.join(ROOT, 'Saved', 'Screenshots', 'WindowsEditor', 'trailer')
OUT = os.path.join(ROOT, 'Renders', 'spiderbench_trailer.mp4')
FONT = 'C\\:/Windows/Fonts/bahnschrift.ttf'
FONTB = 'C\\:/Windows/Fonts/impact.ttf'

shots = []
for line in open(LOG, encoding='utf-8', errors='ignore'):
    m = re.search(r'SB_SHOT frame=(\d+) t=[\d.]+ type=(\w+)', line)
    if m:
        f, t = int(m.group(1)), m.group(2)
        if shots and shots[-1][0] == f:
            shots[-1] = (f, t)   # the warmup establish gets replaced at frame 0
        else:
            shots.append((f, t))
n = len([x for x in os.listdir(FRAMES) if x.endswith('.png')])

# ---------------------------------------------------------------- edit decision list
# drop the frames where the camera is pressed against him (framing log: dist < 2.6 m outside the slow-motion orbit,
# sampled every 10 frames, so the bad stretch is padded by 10 either side), then every shot left shorter than 0.6 s
# (a camera blocked at its first frame and cut away at once reads as a flash glitch)
bad = set()
for line in open(LOG, encoding='utf-8', errors='ignore'):
    m = re.search(r'SB_FRAME f=(\d+) (\w+) dist=([\d.]+)m', line)
    if m and m.group(2) != 'stunt' and float(m.group(3)) < 2.6:
        f = int(m.group(1))
        bad.update(range(max(0, f - 10), f + 11))
# and frames lost in deep shade (mean luma < 70 of 255: a backlit silhouette against a facade in shadow reads as murk)
_st = subprocess.run(['ffmpeg', '-hide_banner', '-framerate', str(FR), '-i', os.path.join(FRAMES, 'F%05d.png'),
                      '-vf', 'scale=160:-1,signalstats,metadata=print:key=lavfi.signalstats.YAVG:file=-', '-f', 'null', '-'],
                     capture_output=True, text=True).stdout
_dark = [i for i, v in enumerate(float(l.split('=')[1]) for l in _st.splitlines() if 'YAVG' in l) if v < 70.0]
bad.update(_dark)
print('dark frames dropped: %d' % len(_dark))
bounds = [f for f, _ in shots] + [n]
keep = []   # (first frame, last frame, type)
for i, (f0, t) in enumerate(shots):
    span = [f for f in range(f0, bounds[i + 1]) if f not in bad]
    runs, start = [], None
    for k, f in enumerate(span):
        if start is None: start = f
        if k + 1 == len(span) or span[k + 1] != f + 1:
            runs.append((start, f)); start = None
    for a, b in runs:
        if b - a + 1 >= int(0.6 * FR):
            keep.append((a, b, t))
newpos, acc = {}, 0
for a, b, t in keep:
    newpos[(a, t)] = acc; acc += b - a + 1
n_out = acc
sel = '+'.join('between(n,%d,%d)' % (a, b) for a, b, _ in keep)
print('edit: kept %d of %d frames in %d pieces (dropped %d close-camera frames)' % (n_out, n, len(keep), len(bad & set(range(n)))))
foot = n_out / FR
TITLE, END = 2.6, 3.4                      # seconds
total = TITLE + foot + END
stunts = [newpos[(a, t)] / FR for a, b, t in keep if t == 'stunt' and (a, t) in newpos and any(f0 == a for f0, tt in shots if tt == 'stunt')]
street = next((newpos[(a, t)] / FR for a, b, t in keep if t == 'street'), None)
print('frames %d (%.1f s), pieces %d, stunts at %s, street at %s' % (n_out, foot, len(keep), ['%.1f' % x for x in stunts], street))

# ---------------------------------------------------------------- picture
flash = '+'.join("between(t,%.3f,%.3f)*(1-(t-%.3f)/0.18)" % (TITLE + s, TITLE + s + 0.18, TITLE + s) for s in stunts) or '0'
tag = ''
if street is not None:
    a = TITLE + street + 0.3
    tag = (",drawtext=fontfile='%s':text='THE CITY NEVER STOPS':fontsize=34:fontcolor=white:x=(w-tw)/2:y=h-170:"
           "alpha='if(lt(t,%.2f),0,if(lt(t,%.2f),(t-%.2f)/0.4,if(lt(t,%.2f),1,max(0,1-(t-%.2f)/0.4))))'" % (FONT, a, a + 0.4, a, a + 1.8, a + 1.8))
vf = (
    "[0:v]select='%s',setpts=N/%d/TB,scale=1920:1080,"
    "eq=contrast=1.08:saturation=1.12:gamma=0.97,"
    "colorbalance=rs=-0.04:bs=0.06:rh=0.05:bh=-0.05,"
    "crop=1920:804,pad=1920:1080:0:138:black,"
    "tpad=start_duration=%.2f:stop_duration=%.2f:color=black,"
    "fade=t=in:st=%.2f:d=0.25,fade=t=out:st=%.2f:d=0.6,"
    "eq=brightness='0.9*(%s)':eval=frame"
    "%s,"
    "drawtext=fontfile='%s':text='SPIDERBENCH':fontsize=120:fontcolor=white:x=(w-tw)/2:y=(h-th)/2:"
    "alpha='if(lt(t,0.3),0,if(lt(t,0.9),(t-0.3)/0.6,if(lt(t,2.0),1,max(0,1-(t-2.0)/0.5))))',"
    "drawtext=fontfile='%s':text='SPIDERBENCH':fontsize=110:fontcolor=white:x=(w-tw)/2:y=(h-th)/2-30:"
    "alpha='if(lt(t,%.2f),0,min(1,(t-%.2f)/0.6))',"
    "drawtext=fontfile='%s':text='MADE IN UNREAL ENGINE 5':fontsize=30:fontcolor=0xCCCCCC:x=(w-tw)/2:y=(h/2)+60:"
    "alpha='if(lt(t,%.2f),0,min(1,(t-%.2f)/0.6))'[v]"
) % (sel, FR, TITLE, END, TITLE, TITLE + foot - 0.6, flash, tag,
     FONTB, FONTB, TITLE + foot + 0.4, TITLE + foot + 0.4, FONT, TITLE + foot + 0.9, TITLE + foot + 0.9)

# ---------------------------------------------------------------- sound (synthesized bed)
hits = [0.3] + [TITLE + s for s in stunts] + [TITLE + foot + 0.4]
# every decay uses max(t-h,0): before the hit exp() would overflow to inf and inf*0 = NaN (full-scale noise)
impact = '+'.join("(gte(t,%.3f)*exp(-max(t-%.3f,0)*5)*(0.9*sin(2*PI*(48+40*exp(-max(t-%.3f,0)*9))*max(t-%.3f,0))+0.25*(random(0)-0.5)*exp(-max(t-%.3f,0)*25)))"
                  % (h, h, h, h, h) for h in hits)
drone = "0.22*sin(2*PI*41*t)*(0.6+0.4*sin(2*PI*0.25*t))+0.08*sin(2*PI*61.7*t)"
riser = "gte(t,%.2f)*lt(t,%.2f)*0.35*((t-%.2f)/1.6)*sin(2*PI*(200+900*((t-%.2f)/1.6))*t)" % (
    TITLE + foot - 1.2, TITLE + foot + 0.4, TITLE + foot - 1.2, TITLE + foot - 1.2)
af = ("aevalsrc='0.7*(%s)+%s+%s':s=48000:d=%.2f,afade=t=in:d=0.5,afade=t=out:st=%.2f:d=1.2,"
      "lowpass=f=9000,alimiter=limit=0.9[a]") % (impact, drone, riser, total, total - 1.2)

cmd = ['ffmpeg', '-y', '-loglevel', 'error', '-framerate', str(FR), '-i', os.path.join(FRAMES, 'F%05d.png'),
       '-filter_complex', vf + ';' + af, '-map', '[v]', '-map', '[a]',
       '-c:v', 'libx264', '-preset', 'slow', '-crf', '17', '-pix_fmt', 'yuv420p', '-c:a', 'aac', '-b:a', '256k',
       '-movflags', '+faststart', OUT]
os.makedirs(os.path.dirname(OUT), exist_ok=True)
subprocess.run(cmd, check=True)
print('wrote', OUT, '%.1f s' % total)
