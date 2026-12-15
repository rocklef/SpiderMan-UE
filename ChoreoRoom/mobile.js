// Phone / tablet layer: start screen, full screen + landscape lock, thumb pad, settings sheet.
// Desktop never gets the 'm' class, so none of this shows there.
const $ = id => document.getElementById(id);
const root = document.documentElement;
const mobile = root.classList.contains('m');

// ---- start screen: a loading bar until the models are in, then one tap goes full screen
const load = $('load'), go = $('go');
let fake = 0;
const tick = setInterval(() => { fake = Math.min(90, fake + (90 - fake) * 0.06); load.style.width = fake + '%'; }, 120);
function ready() { clearInterval(tick); load.style.width = '100%'; go.disabled = false; go.textContent = 'Enter the room'; }
if (window.__roomReady) ready(); else addEventListener('room-ready', ready, { once: true });

const canFull = !!(root.requestFullscreen || root.webkitRequestFullscreen);
const isIOS = /iPhone|iPod/.test(navigator.userAgent) || (navigator.platform === 'MacIntel' && navigator.maxTouchPoints > 1 && !canFull);
const standalone = matchMedia('(display-mode: fullscreen), (display-mode: standalone)').matches || navigator.standalone;
if (isIOS && !standalone) $('ios').textContent = 'For full screen on iPhone: Share, then Add to Home Screen.';
if (!canFull) $('mFull').style.display = 'none';

async function fullscreen(on) {
  try {
    if (on && !document.fullscreenElement) await (root.requestFullscreen ? root.requestFullscreen({ navigationUI: 'hide' }) : root.webkitRequestFullscreen());
    else if (!on && document.fullscreenElement) await document.exitFullscreen();
  } catch (e) { /* the browser said no: the room still plays */ }
  if (on) try { await screen.orientation.lock('landscape'); } catch (e) { /* not every browser locks; the portrait card covers the rest */ }
}
go.onclick = () => {
  fullscreen(true);   // not awaited: some browsers never answer the orientation lock
  root.classList.add('started');
  const hint = $('hint'); setTimeout(() => hint.style.opacity = 0, 3500);
  dispatchEvent(new Event('resize'));
};
$('mFull').onclick = () => fullscreen(!document.fullscreenElement);
document.addEventListener('fullscreenchange', () => { $('mFull').classList.toggle('on', !!document.fullscreenElement); dispatchEvent(new Event('resize')); });

// ---- thumb pad: forwards to the same controls the desktop bar uses, and mirrors their state
const proxy = (btn, target) => { $(btn).onclick = () => $(target).click(); };
proxy('mPause', 'pause'); proxy('mRestart', 'restart'); proxy('mSlow', 'slowfx');
const PAUSE = '<svg viewBox="0 0 24 24" fill="currentColor"><rect x="6" y="5" width="4" height="14" rx="1"/><rect x="14" y="5" width="4" height="14" rx="1"/></svg>';
const PLAY = '<svg viewBox="0 0 24 24" fill="currentColor"><path d="M7 4.5v15a1 1 0 0 0 1.5.9l12-7.5a1 1 0 0 0 0-1.8l-12-7.5A1 1 0 0 0 7 4.5z"/></svg>';
const sync = () => {
  const p = $('pause').classList.contains('on');
  $('mPause').innerHTML = p ? PLAY : PAUSE; $('mPause').setAttribute('aria-label', p ? 'Play' : 'Pause');
  $('mSlow').classList.toggle('on', $('slowfx').classList.contains('on'));
};
new MutationObserver(sync).observe($('pause'), { attributes: true }); new MutationObserver(sync).observe($('slowfx'), { attributes: true });

// ---- settings sheet (the desktop bar, slid in from the right)
const bar = $('bar'), shade = $('sheetX');
const sheet = open => { bar.classList.toggle('open', open); shade.classList.toggle('open', open); };
$('mMenu').onclick = () => sheet(!bar.classList.contains('open'));
shade.onclick = () => sheet(false);
if (mobile) {
  // picking a new fight closes the sheet so you see it start
  for (const id of ['scenario', 'skill', 'seed', 'restart', 'grid']) $(id).addEventListener(id === 'restart' || id === 'grid' ? 'click' : 'change', () => setTimeout(() => sheet(false), 150));
  // rotating or leaving full screen changes the size: keep the canvas filling the screen
  addEventListener('orientationchange', () => setTimeout(() => dispatchEvent(new Event('resize')), 250));
}
