// The controls. Every input with data-set mirrors one setting in the C++ app
// (see bh_set in src/web.cpp); limits and units live in the HTML.
'use strict';

const $ = (selector) => document.querySelector(selector);
const $$ = (selector) => [...document.querySelectorAll(selector)];
const canvas = $('#canvas');
const message = $('#message');
const panel = $('#panel');
const phone = matchMedia('(max-width: 640px)');
const root = document.documentElement;
const version = new URL(document.currentScript.src).search;  // see build-web.sh

const set = (id, value) => Module.ccall('bh_set', null, ['string', 'number'], [id, value]);
const get = (id) => Module.ccall('bh_get', 'number', ['string'], [id]);

// Shows the app's current settings in every control.
function refresh() {
  for (const input of $$('[data-set]')) {
    const value = get(input.dataset.set);
    if (input.type === 'checkbox') input.checked = value !== 0;
    else if (input.type === 'radio') input.checked = Number(input.value) === value;
    else {
      input.value = value;
      const { min, max } = input;
      input.style.setProperty('--at', `${(100 * (input.value - min)) / (max - min)}%`);
      input.parentElement.querySelector('output').textContent =
        value.toFixed(input.dataset.digits ?? 0) + (input.dataset.unit ?? '');
    }
  }
  for (const button of $$('[data-toggle]')) button.setAttribute('aria-pressed', get(button.dataset.toggle) !== 0);
  for (const part of $$('[data-needs]')) part.hidden = get(part.dataset.needs) === 0;
  for (const part of $$('[data-needs-off]')) part.hidden = get(part.dataset.needsOff) !== 0;
  $('#horizon').textContent = `${get('horizon').toFixed(2)} GM/c²`;
  $('#isco').textContent = `${get('isco').toFixed(2)} GM/c²`;
  $('#legend').hidden = get('lightPaths') === 0 || !card.hidden;
}

function change(id, value) {
  set(id, value);
  refresh();
}
const toggle = (id) => change(id, get(id) === 0 ? 1 : 0);

// Keeps the hole centered in the part of the window the panel leaves free.
function place() {
  const folded = panel.classList.contains('folded');
  const bare = document.body.classList.contains('bare');
  const css = getComputedStyle(root);
  const rail = parseFloat(css.getPropertyValue('--rail'));
  let left = 0, below = 0;
  if (!bare && phone.matches) below = folded ? rail : 0.46 * innerHeight;
  else if (!bare) left = folded ? rail : parseFloat(css.getPropertyValue('--open'));
  root.style.setProperty('--covered', `${left}px`);
  root.style.setProperty('--covered-below', `${below}px`);
  Module.ccall('bh_insets', null, Array(4).fill('number'), [left / innerWidth, 0, 0, below / innerHeight]);
}

function fold(folded) {
  panel.classList.toggle('folded', folded);
  const label = folded ? 'Show controls' : 'Hide controls';
  const button = $('#fold');
  button.setAttribute('aria-expanded', !folded);
  button.setAttribute('aria-label', label);
  button.title = `${label} (C)`;
  place();
}

// Links to a view. The part of the address after # holds the settings that
// differ from the defaults, and where the viewer is. Quality is left out,
// since it suits the device rather than the view.
const sharable = ['spin', 'cinematic', 'bloom', 'exposure', 'stars', 'diskOuter', 'diskKelvin',
  'diskBrightness', 'diskOpacity', 'diskThickness', 'speed', 'lightDelay', 'paused', 'autoOrbit'];
let defaults;
const round = (value) => String(Number(value.toFixed(4)));

function viewLink() {
  const parts = new URLSearchParams();
  const spot = (...ids) => ids.map((id) => round(get(id))).join('_');
  const outside = spot('viewAngle', 'viewDistance', 'viewTurn');
  if (get('lightPaths')) {
    parts.set('view', spot('eyeAngle', 'eyeDistance', 'eyeTurn'));
    parts.set('paths', get('horizontalFan') ? 'side' : 'up');
    if (!get('viewIsAutomatic')) parts.set('from', outside);
  } else parts.set('view', outside);
  parts.set('time', round(get('time')));
  for (const id of sharable) if (get(id) !== defaults[id]) parts.set(id, round(get(id)));
  return `${location.href.split('#')[0]}#${parts}`;
}

function openLink() {
  const parts = new URLSearchParams(location.hash.slice(1));
  // Links can be cut short or edited, so anything odd is ignored.
  const spot = (name) => {
    const numbers = (parts.get(name) ?? '').split('_').map(Number);
    return numbers.length === 3 && numbers.every(Number.isFinite) ? numbers : null;
  };
  const place = (at) => Module.ccall('bh_place', null, Array(3).fill('number'), at);
  const view = spot('view');
  if (!view) return;
  for (const id of sharable) {
    const input = $(`[data-set="${id}"]`);
    const value = parts.has(id) ? Number(parts.get(id)) : NaN;
    if (!Number.isFinite(value)) set(id, defaults[id]);
    else if (input?.type === 'range') set(id, Math.min(input.max, Math.max(input.min, value)));
    else set(id, value ? 1 : 0);
  }
  const time = Number(parts.get('time') ?? NaN);
  if (time >= 0 && time < 1e5) set('time', time);
  set('lightPaths', 0);
  place(view);
  if (parts.has('paths')) {
    set('horizontalFan', parts.get('paths') === 'side' ? 1 : 0);
    set('lightPaths', 1);
    if (spot('from')) place(spot('from'));
  }
  refresh();
}

async function copyLink() {
  const link = viewLink();
  history.replaceState(null, '', link);
  let done = 'Copied';
  try {
    await navigator.clipboard.writeText(link);
  } catch {
    done = 'Link is in the address bar';
  }
  announce($('#copy-link'), done);
}

function saveImage() {
  const button = $('#save-image');
  if (button.disabled) return;
  button.disabled = true;
  button.dataset.label ??= button.textContent;
  button.textContent = 'Saving…';
  Module.ccall('bh_picture', null, [], []);
}

// Called by the app when the picture is ready, with its pixels in memory.
function onPicture(at, width, height) {
  const sheet = document.createElement('canvas');
  sheet.width = width;
  sheet.height = height;
  const pixels = new Uint8ClampedArray(Module.HEAPU8.slice(at, at + width * height * 4).buffer);
  sheet.getContext('2d').putImageData(new ImageData(pixels, width, height), 0, 0);
  sheet.toBlob((blob) => {
    const button = $('#save-image');
    button.disabled = false;
    if (!blob) return announce(button, 'Could not save');
    const link = document.createElement('a');
    link.href = URL.createObjectURL(blob);
    link.download = 'black-hole.png';
    link.click();
    setTimeout(() => URL.revokeObjectURL(link.href), 60000);
    announce(button, 'Saved');
  }, 'image/png');
}

// Shows a result on the button that caused it, for a moment.
function announce(button, text) {
  button.dataset.label ??= button.textContent;
  button.textContent = text;
  clearTimeout(button.timer);
  button.timer = setTimeout(() => { button.textContent = button.dataset.label; }, 2200);
}

// How many people have visited, and messages for the author; see api/. Without a
// database behind them, as when run from a local folder, both stay hidden.
async function countVisit() {
  let known = false;
  try { known = localStorage.getItem('visited') !== null; } catch { /* storage is off */ }
  const reply = await fetch('api/visitors', { method: known ? 'GET' : 'POST' });
  if (!reply.ok) return;
  const { visitors } = await reply.json();
  try { localStorage.setItem('visited', '1'); } catch { /* storage is off */ }
  const box = $('#visitors');
  const short = new Intl.NumberFormat('en', { notation: 'compact', maximumFractionDigits: 1 });
  box.lastElementChild.textContent = visitors < 10000 ? visitors : short.format(visitors);
  box.title = `Visitor count: ${visitors.toLocaleString('en')}`;
  box.hidden = $('#love-toggle').hidden = false;
}

const love = $('#love');
const loveHint = $('#love-note').textContent;
function showLove(on) {
  love.hidden = !on;
  $('#love-toggle').setAttribute('aria-expanded', on);
  if (!on) return $('#love-toggle').focus();
  $('#love-note').textContent = loveHint;
  love.message.focus();
}

async function sendLove(e) {
  e.preventDefault();
  const button = love.querySelector('[type="submit"]');
  if (button.disabled || !love.message.value.trim()) return;
  button.disabled = true;
  $('#love-note').textContent = 'Sending…';
  let status = 0;
  try {
    const reply = await fetch('api/love', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ message: love.message.value, website: love.website.value }),
    });
    status = reply.status;
  } catch { /* offline */ }
  button.disabled = false;
  if (status === 200) love.reset();
  $('#love-note').textContent = status === 200 ? 'Sent. Thank you, it means a lot!'
    : status === 429 ? 'That is a lot of love! Please try again in an hour.'
    : 'That did not go through. Please try again in a moment.';
}

const fall = (on) => Module.ccall('bh_fall', null, ['number'], [on ? 1 : 0]);
const falling = () => !$('#fall').hidden;

const closePick = () => Module.ccall('bh_pick_close', null, [], []);

function start() {
  defaults = Object.fromEntries(sharable.map((id) => [id, get(id)]));
  for (const input of $$('[data-set]')) {
    input.addEventListener('input', () =>
      change(input.dataset.set, input.type === 'checkbox' ? Number(input.checked) : Number(input.value)));
  }
  for (const button of $$('[data-toggle]')) button.addEventListener('click', () => toggle(button.dataset.toggle));
  for (const button of $$('[data-view]')) {
    button.addEventListener('click', () => {
      Module.ccall('bh_view', null, ['number', 'number'], button.dataset.view.split(' ').map(Number));
      refresh();
    });
  }
  for (const button of $$('[data-look]')) {
    button.addEventListener('click', () => {
      Module.ccall('bh_look', null, ['number'], [Number(button.dataset.look)]);
      refresh();
    });
  }
  $('#pick-more').addEventListener('click', () => expandPick(!card.classList.contains('open')));
  $('#pick-show').addEventListener('click', () => Module.ccall('bh_pick_show', null, [], []));
  $('#pick-close').addEventListener('click', closePick);
  $('#fall-toggle').addEventListener('click', () => fall(!falling()));
  $('#fall-stop').addEventListener('click', () => fall(false));
  $('#copy-link').addEventListener('click', copyLink);
  $('#save-image').addEventListener('click', saveImage);
  $('#love-toggle').addEventListener('click', () => showLove(love.hidden));
  $('#love-close').addEventListener('click', () => showLove(false));
  love.addEventListener('submit', sendLove);
  $('#fold').addEventListener('click', () => fold(!panel.classList.contains('folded')));

  // The app's window layer listens on the document and swallows keys, which
  // would break sliders and buttons, so keys pressed in the panel stop here.
  for (const type of ['keydown', 'keyup']) {
    for (const box of [panel, card, love]) box.addEventListener(type, (e) => e.stopPropagation());
  }
  window.addEventListener('keydown', (e) => {
    if (e.repeat || e.ctrlKey || e.metaKey || e.altKey) return;
    const key = e.key.toLowerCase();
    if (key === 'escape' && !love.hidden) return showLove(false);
    if (love.contains(e.target)) return;  // typing
    if (key === 'h') {
      document.body.classList.toggle('bare');
      place();
    } else if (key === 'escape') falling() ? fall(false) : closePick();
    else if (key === 'f') fall(!falling());
    else if (key === 'c') fold(!panel.classList.contains('folded'));
    else if (key === 's') saveImage();
    else if (key === 'l') toggle('lightPaths');
    else if (key === ' ' && !e.target.closest('button, input, summary')) {
      e.preventDefault();
      toggle('paused');
    }
  }, true);

  addEventListener('resize', place);
  addEventListener('hashchange', openLink);
  phone.addEventListener('change', place);
  refresh();
  panel.hidden = false;
  fold(phone.matches);
  openLink();
  message.hidden = true;
  countVisit().catch(() => {});
}

// The card about a place the user clicked. It sits next to the place, or below
// the view once the camera has stepped aside to show the light's path.
const card = $('#pick');
let shownPick = '';
function expandPick(open) {
  card.classList.toggle('open', open);
  $('#pick-more').setAttribute('aria-expanded', open);
}
function showPick(state, number, x, y) {
  const now = `${state} ${number} ${innerWidth} ${innerHeight}`;
  if (now === shownPick) return;
  shownPick = now;
  const mark = $('#pick-mark');
  card.hidden = state === 0;
  mark.hidden = state !== 1;
  refresh();
  if (state === 0) return;
  for (const part of ['title', 'brief', 'detail']) {
    $(`#pick-${part}`).textContent = Module.ccall(`bh_pick_${part}`, 'string', [], []);
  }
  // Phones show the gist, and the rest when tapped.
  expandPick(false);
  $('#pick-more').disabled = !phone.matches;
  if (phone.matches) $('#pick-title').textContent = $('#pick-title').textContent.replace('Light from', 'From');
  $('#pick-show').hidden = state === 2;
  $('#pick-show').textContent = phone.matches ? 'Path' : 'Show its path';
  const close = $('#pick-close');
  close.ariaLabel = state === 2 ? 'Back to my view' : 'Close';
  close.textContent = !phone.matches ? close.ariaLabel : state === 2 ? 'Back' : '×';
  card.classList.toggle('docked', state === 2);
  card.style.left = card.style.top = '';
  if (state === 2) return;
  const left = x * innerWidth, top = y * innerHeight;
  mark.style.transform = `translate(${left}px, ${top}px) translate(-50%, -50%)`;
  if (phone.matches) return;
  const { offsetWidth: width, offsetHeight: height } = card;
  card.style.left = `${left + 24 + width < innerWidth - 12 ? left + 24 : left - 24 - width}px`;
  card.style.top = `${Math.max(12, Math.min(innerHeight - height - 12, top - height / 2))}px`;
}

// Readings during a fall. Times are for a hole as heavy as the one in the middle
// of our galaxy, 4.3 million suns, where GM/c³ is 21.2 seconds.
let fallState = 0, noteTimer;
function showFall(state, radius, own, far) {
  if (state !== fallState) {
    fallState = state;
    $('#fall').hidden = state === 0;
    $('#fall-toggle').textContent = state === 0 ? 'Fall in' : 'Stop falling';
    $('#fall-note').textContent = state === 2
      ? 'You are inside the horizon. Nothing marked the crossing, but there is no way back.'
      : 'Falling. Drag to look around.';
    // Phones have no room to keep the note.
    $('#fall-note').classList.remove('read');
    clearTimeout(noteTimer);
    noteTimer = setTimeout(() => $('#fall-note').classList.add('read'), 5000);
    refresh();
  }
  if (state === 0) return;
  const clock = (time) => {
    const seconds = Math.floor(time * 21.2);
    const two = (n) => String(n).padStart(2, '0');
    return `${Math.floor(seconds / 3600)}:${two(Math.floor(seconds / 60) % 60)}:${two(seconds % 60)}`;
  };
  $('#fall-radius').textContent = `${radius.toFixed(2)} GM/c²`;
  $('#fall-own').textContent = clock(own);
  $('#fall-far').textContent = clock(far);
}

const labels = [$('#label-eye'), $('#label-sphere')];
let frames = 0;
function onFrame() {
  const at = Module.ccall('bh_overlay', 'number', [], []) >> 2;
  const values = Module.HEAPF32.subarray(at, at + 16);
  showFall(values[12], values[13], values[14], values[15]);
  showPick(values[8], values[9], values[10], values[11]);
  labels.forEach((label, i) => {
    const [x, y, visible] = values.subarray(2 + 3 * i, 5 + 3 * i);
    label.style.visibility = visible ? 'visible' : 'hidden';
    if (visible) {
      const down = i === 0 ? '-50%' : '6px';
      label.style.transform = `translate(${x * innerWidth}px, ${y * innerHeight}px) translate(-50%, ${down})`;
    }
  });
  if (++frames % 20 === 0) {
    $('#speedometer').textContent = `${values[0].toFixed(0)} fps at ${(values[1] * 100).toFixed(0)}% resolution`;
  }
}

function graphicsProblem() {
  const gl = document.createElement('canvas').getContext('webgl2');
  if (!gl) return 'This page needs WebGL2, which this browser does not offer.\nTry an up-to-date browser, or turn on hardware acceleration in its settings.';
  const ok = gl.getExtension('EXT_color_buffer_float') || gl.getExtension('EXT_color_buffer_half_float');
  return ok ? '' : 'This device\'s graphics cannot draw the high-range colors this page needs.';
}

var Module = {
  canvas,
  locateFile: (file) => file + version,
  ready: start,
  onFrame,
  onPicture,
  showError(text) {
    message.firstElementChild.textContent = text;
    message.hidden = false;
    canvas.style.visibility = 'hidden';
    panel.hidden = true;
  },
  onAbort() { Module.showError('Something went wrong. Reload the page to try again.'); },
};
const problem = graphicsProblem();
if (problem) {
  Module.noInitialRun = true;
  Module.showError(problem);
}
canvas.addEventListener('webglcontextlost', () =>
  Module.showError('The graphics driver was reset. Reload the page to continue.'));
