/************************************************************************************************
 * @file   app.js
 *
 * @brief  Run the WASM core at 59.7 fps, draw to a canvas, play its sound, map input and keep saves
 *
 * @date   2026-12-07
 * @author Aryan Kashem
 ************************************************************************************************/

import { initAudio, isSoundEnabled, playAudio, setSoundEnabled } from './audio.js';
import { initDebug, refreshDebug } from './debug.js';
import createGameboy from './gameboy.js';

const WIDTH = 160;
const HEIGHT = 144;
const FRAME_MS = (1000 * 70224) / 4194304; /* T-cycles per frame / clock rate */
const MAX_FRAMES_PER_TICK = 4; /* Catch-up cap so a slow tab doesn't spiral */
const FAST_FORWARD_FACTOR = 4;
const SAVE_INTERVAL_MS = 3000;
const DEMO_ROM = 'roms/libbet.gb';

/* Button ids match the Button enum in peripheral/input.hpp */
const BUTTON = { up: 0, down: 1, left: 2, right: 3, a: 4, b: 5, select: 6, start: 7 };

const KEYMAP = {
  ArrowUp: BUTTON.up,
  ArrowDown: BUTTON.down,
  ArrowLeft: BUTTON.left,
  ArrowRight: BUTTON.right,
  KeyZ: BUTTON.a,
  KeyX: BUTTON.b,
  Backspace: BUTTON.select,
  Enter: BUTTON.start,
};

/* Standard Gamepad API layout to Game Boy buttons */
const PADMAP = { 0: BUTTON.a, 1: BUTTON.b, 8: BUTTON.select, 9: BUTTON.start, 12: BUTTON.up, 13: BUTTON.down, 14: BUTTON.left, 15: BUTTON.right };

const $ = (id) => document.getElementById(id);

const state = {
  gb: null,
  ctx: null,
  image: null,
  rom: null,
  romKey: null,
  title: '',
  loaded: false,
  paused: false,
  fastHeld: false,
  fastToggled: false,
  palette: Number(localStorage.getItem('palette') || 0),
  lastTime: 0,
  backlog: 0,
  frames: 0,
  fpsTime: 0,
  lastSave: null,
  emuMs: 0,
  speed: 1,
  padHeld: new Set(),
};

/* ---------------- Core calls ---------------- */

function withHeapCopy(bytes, fn) {
  const ptr = state.gb._malloc(bytes.length);
  state.gb.HEAPU8.set(bytes, ptr);
  try {
    return fn(ptr);
  } finally {
    state.gb._free(ptr);
  }
}

function setButton(id, pressed) {
  if (state.loaded) {
    state.gb._gb_set_button(id, pressed ? 1 : 0);
  }
}

function readSave() {
  const size = state.gb._gb_save_size();
  if (size === 0) {
    return null;
  }
  const ptr = state.gb._gb_save_data();
  return state.gb.HEAPU8.slice(ptr, ptr + size);
}

function writeSave(bytes) {
  if (!bytes || state.gb._gb_save_size() === 0) {
    return;
  }
  const ptr = state.gb._gb_save_buffer(bytes.length);
  state.gb.HEAPU8.set(bytes, ptr);
  state.gb._gb_load_save();
}

function draw() {
  /* HEAPU8 is re-read every frame, memory growth replaces the buffer */
  const ptr = state.gb._gb_pixels();
  state.image.data.set(state.gb.HEAPU8.subarray(ptr, ptr + WIDTH * HEIGHT * 4));
  state.ctx.putImageData(state.image, 0, 0);
}

/* ---------------- Saves (IndexedDB) ---------------- */

const db = new Promise((resolve, reject) => {
  const request = indexedDB.open('gameboy', 1);
  request.onupgradeneeded = () => request.result.createObjectStore('saves');
  request.onsuccess = () => resolve(request.result);
  request.onerror = () => reject(request.error);
});

async function dbRequest(mode, op) {
  const store = (await db).transaction('saves', mode).objectStore('saves');
  return new Promise((resolve, reject) => {
    const request = op(store);
    request.onsuccess = () => resolve(request.result);
    request.onerror = () => reject(request.error);
  });
}

const loadStoredSave = (key) => dbRequest('readonly', (store) => store.get(key));
const storeSave = (key, bytes) => dbRequest('readwrite', (store) => store.put(bytes, key));

function sameBytes(a, b) {
  return a && b && a.length === b.length && a.every((v, i) => v === b[i]);
}

async function persistSave() {
  if (!state.loaded) {
    return;
  }
  const bytes = readSave();
  if (!bytes || sameBytes(bytes, state.lastSave)) {
    return;
  }
  state.lastSave = bytes;
  await storeSave(state.romKey, bytes);
}

/* FNV-1a, enough to tell two ROMs with the same header title apart */
function romHash(bytes) {
  let hash = 0x811c9dc5;
  for (let i = 0; i < bytes.length; i++) {
    hash = Math.imul(hash ^ bytes[i], 0x01000193);
  }
  return (hash >>> 0).toString(16);
}

/* ---------------- Loading ---------------- */

async function loadRom(bytes, save) {
  await persistSave();

  const ok = withHeapCopy(bytes, (ptr) => state.gb._gb_load_rom(ptr, bytes.length));
  state.loaded = ok === 1;
  if (!state.loaded) {
    showStatus('Not a valid Game Boy ROM');
    return false;
  }

  state.rom = bytes;
  state.title = state.gb.UTF8ToString(state.gb._gb_title()) || 'Untitled';
  state.romKey = `${state.title}:${romHash(bytes)}`;
  writeSave(save || (await loadStoredSave(state.romKey)));
  state.lastSave = readSave();

  $('screen-empty').hidden = true;
  setPaused(false);
  showStatus(state.title);
  return true;
}

async function loadFile(file) {
  if (file) {
    await loadRom(new Uint8Array(await file.arrayBuffer()));
  }
}

async function loadDemo() {
  try {
    const response = await fetch(DEMO_ROM);
    if (response.ok && (await loadRom(new Uint8Array(await response.arrayBuffer())))) {
      $('demo-credit').hidden = false;
    }
  } catch {
    /* No demo bundled, the drop prompt stays up */
  }
}

/* ---------------- Frame loop ---------------- */

function tick(now) {
  const elapsed = Math.min(now - state.lastTime, FRAME_MS * MAX_FRAMES_PER_TICK);
  state.lastTime = now;

  if (state.loaded && !state.paused) {
    pollGamepads();
    state.speed = state.fastHeld || state.fastToggled ? FAST_FORWARD_FACTOR : 1;
    state.backlog += elapsed * state.speed;

    const start = performance.now();
    let ran = 0;
    while (state.backlog >= FRAME_MS && ran < MAX_FRAMES_PER_TICK * state.speed) {
      state.gb._gb_run_frame();
      state.backlog -= FRAME_MS;
      ran++;
    }
    if (ran > 0) {
      trackEmuCost((performance.now() - start) / ran);
      draw();
      playAudio(state.gb, state.speed === 1);
    }
    countFps(now, ran);
  }

  if (state.loaded) {
    refreshDebug(now, { emuMs: state.emuMs, speed: state.speed });
  }

  requestAnimationFrame(tick);
}

/* Smoothed WASM time per emulated frame, shown in the debug panels */
function trackEmuCost(ms) {
  state.emuMs = state.emuMs === 0 ? ms : state.emuMs * 0.9 + ms * 0.1;
}

function countFps(now, ran) {
  state.frames += ran;
  if (now - state.fpsTime >= 1000) {
    $('status-fps').textContent = `${Math.round((state.frames * 1000) / (now - state.fpsTime))} fps`;
    state.frames = 0;
    state.fpsTime = now;
  }
}

/* ---------------- Input ---------------- */

function onKey(event, pressed) {
  /* Tab only becomes fast-forward once a game runs, so keyboard navigation still works before that */
  if (event.code === 'Tab' && state.loaded) {
    state.fastHeld = pressed;
    event.preventDefault();
    return;
  }
  if (event.target instanceof Element && event.target.closest('input')) {
    return;
  }
  if (event.code === 'KeyM') {
    if (pressed && !event.repeat) {
      setSound(!isSoundEnabled());
    }
    return;
  }
  const id = KEYMAP[event.code];
  if (id === undefined) {
    return;
  }
  event.preventDefault();
  if (!event.repeat) {
    setButton(id, pressed);
  }
}

function bindKeyboard() {
  addEventListener('keydown', (e) => onKey(e, true));
  addEventListener('keyup', (e) => onKey(e, false));
}

function bindTouchPad() {
  for (const el of document.querySelectorAll('[data-button]')) {
    const id = Number(el.dataset.button);
    const press = (e) => {
      e.preventDefault();
      el.setPointerCapture?.(e.pointerId);
      el.classList.add('held');
      setButton(id, true);
    };
    const release = () => {
      el.classList.remove('held');
      setButton(id, false);
    };
    el.addEventListener('pointerdown', press);
    el.addEventListener('pointerup', release);
    el.addEventListener('pointercancel', release);
    el.addEventListener('contextmenu', (e) => e.preventDefault());
  }
}

function pollGamepads() {
  const held = new Set();
  for (const pad of navigator.getGamepads?.() || []) {
    if (!pad) {
      continue;
    }
    for (const [index, id] of Object.entries(PADMAP)) {
      if (pad.buttons[index]?.pressed) {
        held.add(id);
      }
    }
  }
  for (const id of held) {
    if (!state.padHeld.has(id)) setButton(id, true);
  }
  for (const id of state.padHeld) {
    if (!held.has(id)) setButton(id, false);
  }
  state.padHeld = held;
}

/* ---------------- UI ---------------- */

function showStatus(text) {
  $('status-title').textContent = text;
}

function setPaused(paused) {
  state.paused = paused;
  $('pause-toggle').textContent = paused ? 'Resume' : 'Pause';
  $('pause-toggle').setAttribute('aria-pressed', String(paused));
}

function setSound(enabled) {
  setSoundEnabled(enabled);
  localStorage.setItem('sound', enabled ? '1' : '0');
  $('mute-toggle').setAttribute('aria-pressed', String(!enabled));
}

function setPalette(index) {
  state.palette = index;
  localStorage.setItem('palette', String(index));
  state.gb._gb_set_palette(index);
  if (state.loaded) {
    draw();
  }
}

function exportSave() {
  const bytes = readSave();
  if (!state.loaded || !bytes) {
    showStatus(`${state.title || 'This game'} has no save`);
    return;
  }
  const link = document.createElement('a');
  link.href = URL.createObjectURL(new Blob([bytes]));
  link.download = `${state.title}.sav`;
  link.click();
  URL.revokeObjectURL(link.href);
}

async function importSave(file) {
  if (!file || !state.rom) {
    return;
  }
  /* Games read battery RAM at boot, so restart the cartridge with the imported save */
  const bytes = new Uint8Array(await file.arrayBuffer());
  await loadRom(state.rom, bytes);
  await persistSave();
}

function bindDropZone() {
  const zone = $('drop-zone');
  const set = (on) => zone.classList.toggle('dragging', on);
  addEventListener('dragover', (e) => {
    e.preventDefault();
    set(true);
  });
  addEventListener('dragleave', (e) => {
    if (!e.relatedTarget) set(false);
  });
  addEventListener('drop', (e) => {
    e.preventDefault();
    set(false);
    loadFile(e.dataTransfer.files[0]);
  });
}

function bindControls() {
  $('rom-input').addEventListener('change', (e) => loadFile(e.target.files[0]));
  $('save-input').addEventListener('change', (e) => importSave(e.target.files[0]));
  $('save-export').addEventListener('click', exportSave);
  $('pause-toggle').addEventListener('click', () => setPaused(!state.paused));
  $('palette-toggle').addEventListener('click', () => setPalette(state.palette === 0 ? 1 : 0));
  $('mute-toggle').addEventListener('click', () => setSound(!isSoundEnabled()));
  $('fast-toggle').addEventListener('click', (e) => {
    state.fastToggled = !state.fastToggled;
    e.currentTarget.setAttribute('aria-pressed', String(state.fastToggled));
  });
}

function bindLifecycle() {
  setInterval(persistSave, SAVE_INTERVAL_MS);
  addEventListener('pagehide', persistSave);
  document.addEventListener('visibilitychange', () => {
    if (document.hidden) {
      persistSave();
    }
  });
}

async function main() {
  state.gb = await createGameboy();
  state.ctx = $('screen').getContext('2d');
  state.image = state.ctx.createImageData(WIDTH, HEIGHT);
  state.gb._gb_set_palette(state.palette);

  bindKeyboard();
  bindTouchPad();
  bindDropZone();
  bindControls();
  bindLifecycle();
  initAudio(localStorage.getItem('sound') !== '0');
  $('mute-toggle').setAttribute('aria-pressed', String(!isSoundEnabled()));
  initDebug(state.gb);

  await loadDemo();
  requestAnimationFrame((now) => {
    state.lastTime = now;
    state.fpsTime = now;
    requestAnimationFrame(tick);
  });
}

main().catch((error) => {
  showStatus('Failed to start the emulator');
  console.error(error);
});
