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
  $('#legend').hidden = get('lightPaths') === 0;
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

function start() {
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
  const dock = () => {
    Module.ccall('bh_docking', null, [], []);
    refresh();
  };
  for (const button of $$('[data-docking]')) button.addEventListener('click', dock);
  $('#fold').addEventListener('click', () => fold(!panel.classList.contains('folded')));

  // The app's window layer listens on the document and swallows keys, which
  // would break sliders and buttons, so keys pressed in the panel stop here.
  for (const type of ['keydown', 'keyup']) panel.addEventListener(type, (e) => e.stopPropagation());
  window.addEventListener('keydown', (e) => {
    if (e.repeat || e.ctrlKey || e.metaKey || e.altKey) return;
    const key = e.key.toLowerCase();
    if (key === 'h') {
      document.body.classList.toggle('bare');
      place();
    } else if (key === 'c') fold(!panel.classList.contains('folded'));
    else if (key === 'd') dock();
    else if (key === 'l') toggle('lightPaths');
    else if (key === ' ' && !e.target.closest('button, input, summary')) {
      e.preventDefault();
      toggle('paused');
    }
  }, true);

  addEventListener('resize', place);
  phone.addEventListener('change', place);
  refresh();
  panel.hidden = false;
  fold(phone.matches);
  message.hidden = true;
}

// Captions for ShipScene::Phase in src/ship.h, whose first entry is not playing.
const phases = ['', 'The ring is spinning out of control', 'Match its spin', 'Closing in',
  'Docked. Now slow it down', 'Burn, and get clear'];
let phase = 0;
function showDocking(now, ring, lander) {
  const box = $('#docking');
  if (now !== phase) {
    phase = now;
    box.hidden = now === 0;
    if (now) box.firstElementChild.textContent = phases[now];
    for (const button of $$('[data-docking]')) button.setAttribute('aria-pressed', now !== 0);
    $('.row [data-docking]').textContent = now ? 'Leave the docking' : 'Play the docking';
    refresh();
  }
  if (!now) return;
  const [a, b] = box.querySelectorAll('dd');
  a.textContent = `${ring.toFixed(0)} rpm`;
  b.textContent = `${lander.toFixed(0)} rpm`;
  box.classList.toggle('matched', now >= 3);
}

const labels = [$('#label-eye'), $('#label-sphere')];
let frames = 0;
function onFrame() {
  const at = Module.ccall('bh_overlay', 'number', [], []) >> 2;
  const values = Module.HEAPF32.subarray(at, at + 11);
  showDocking(values[8], values[9], values[10]);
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
  ready: start,
  onFrame,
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
