/************************************************************************************************
 * @file   app.js
 *
 * @brief  Run the WASM core at 59.7 fps, draw to a canvas, play its sound, map input, keep saves and states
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
const RESUME_INTERVAL_MS = 10000;
const SLOT_COUNT = 4;
const DEMO_ROM = 'roms/libbet.gb';

/* Button ids match the Button enum in peripheral/input.hpp */
const BUTTON = { up: 0, down: 1, left: 2, right: 3, a: 4, b: 5, select: 6, start: 7 };

/* Bindable actions, the joypad ones use BUTTON ids, fast and mute are handled here */
const ACTIONS = [
  ['up', 'Up'],
  ['down', 'Down'],
  ['left', 'Left'],
  ['right', 'Right'],
  ['a', 'A'],
  ['b', 'B'],
  ['select', 'Select'],
  ['start', 'Start'],
  ['fast', 'Fast forward (hold)'],
  ['mute', 'Mute'],
];

const DEFAULT_KEYS = {
  up: 'ArrowUp',
  down: 'ArrowDown',
  left: 'ArrowLeft',
  right: 'ArrowRight',
  a: 'KeyZ',
  b: 'KeyX',
  select: 'Backspace',
  start: 'Enter',
  fast: 'Tab',
  mute: 'KeyM',
};

/* Taken by the state shortcuts, so they can't be bound */
const RESERVED_KEYS = new Set(['F1', 'F2', 'F3', 'F4', 'F9', 'Escape']);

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
  keys: loadKeys(),
  binding: null,
  resume: localStorage.getItem('resume') !== '0',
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

function readState() {
  const size = state.gb._gb_state_size();
  if (size === 0) {
    return null;
  }
  const ptr = state.gb._gb_state_data();
  return state.gb.HEAPU8.slice(ptr, ptr + size);
}

function writeState(bytes) {
  const ptr = state.gb._gb_state_buffer(bytes.length);
  state.gb.HEAPU8.set(bytes, ptr);
  return state.gb._gb_load_state() === 1;
}

function draw() {
  /* HEAPU8 is re-read every frame, memory growth replaces the buffer */
  const ptr = state.gb._gb_pixels();
  state.image.data.set(state.gb.HEAPU8.subarray(ptr, ptr + WIDTH * HEIGHT * 4));
  state.ctx.putImageData(state.image, 0, 0);
}

/* ---------------- Saves and states (IndexedDB) ---------------- */

/* Version 2 adds the states store, saves from version 1 carry over */
const db = new Promise((resolve, reject) => {
  const request = indexedDB.open('gameboy', 2);
  request.onupgradeneeded = () => {
    for (const name of ['saves', 'states']) {
      if (!request.result.objectStoreNames.contains(name)) {
        request.result.createObjectStore(name);
      }
    }
  };
  request.onsuccess = () => resolve(request.result);
  request.onerror = () => reject(request.error);
});

async function dbRequest(storeName, mode, op) {
  const store = (await db).transaction(storeName, mode).objectStore(storeName);
  return new Promise((resolve, reject) => {
    const request = op(store);
    request.onsuccess = () => resolve(request.result);
    request.onerror = () => reject(request.error);
  });
}

const loadStoredSave = (key) => dbRequest('saves', 'readonly', (store) => store.get(key));
const storeSave = (key, bytes) => dbRequest('saves', 'readwrite', (store) => store.put(bytes, key));

/* States are kept per ROM as { bytes, time }, named resume, slot1 - slot4 and undo */
const stateKey = (name) => `${state.romKey}:${name}`;
const loadStoredState = (name) => dbRequest('states', 'readonly', (store) => store.get(stateKey(name)));
const storeState = (name, bytes) => dbRequest('states', 'readwrite', (store) => store.put({ bytes, time: Date.now() }, stateKey(name)));
const deleteState = (name) => dbRequest('states', 'readwrite', (store) => store.delete(stateKey(name)));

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
  /* A fresh resume state with it, so resuming never brings back RAM from before an in-game save */
  await persistResume();
}

async function persistResume() {
  if (state.loaded && state.resume) {
    await storeState('resume', readState());
  }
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

async function loadRom(bytes, save, resume = true) {
  await persistSave();
  await persistResume();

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
  const resumed = resume && !save && state.resume && (await resumeState());
  state.lastSave = readSave();

  $('screen-empty').hidden = true;
  setPaused(false);
  showStatus(resumed ? `${state.title}, resumed` : state.title);
  await refreshStates();
  return true;
}

async function resumeState() {
  const stored = await loadStoredState('resume');
  if (stored && writeState(stored.bytes)) {
    draw();
    return true;
  }
  return false;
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

function loadKeys() {
  try {
    return { ...DEFAULT_KEYS, ...JSON.parse(localStorage.getItem('keys') || '{}') };
  } catch {
    return { ...DEFAULT_KEYS };
  }
}

function actionFor(code) {
  return ACTIONS.find(([action]) => state.keys[action] === code)?.[0];
}

function onKey(event, pressed) {
  if (state.binding) {
    if (pressed) {
      captureKey(event);
    }
    return;
  }
  if (pressed && handleShortcut(event)) {
    return;
  }

  const action = actionFor(event.code);
  /* Fast-forward only takes its key once a game runs, so Tab navigation still works before that */
  if (action === 'fast' && state.loaded) {
    state.fastHeld = pressed;
    event.preventDefault();
    return;
  }
  if (!action || action === 'fast' || (event.target instanceof Element && event.target.closest('input, select'))) {
    return;
  }
  if (action === 'mute') {
    if (pressed && !event.repeat) {
      setSound(!isSoundEnabled());
    }
    return;
  }
  event.preventDefault();
  if (!event.repeat) {
    setButton(BUTTON[action], pressed);
  }
}

/* F1 - F4 save a slot, Shift + F1 - F4 load one, F9 undoes a load */
function handleShortcut(event) {
  const slot = ['F1', 'F2', 'F3', 'F4'].indexOf(event.code);
  if (slot < 0 && event.code !== 'F9') {
    return false;
  }
  event.preventDefault();
  if (!event.repeat && state.loaded) {
    if (slot < 0) {
      undoLoad();
    } else if (event.shiftKey) {
      loadSlot(slot);
    } else {
      saveSlot(slot);
    }
  }
  return true;
}

function captureKey(event) {
  event.preventDefault();
  if (event.code === 'Escape') {
    state.binding = null;
  } else if (!RESERVED_KEYS.has(event.code)) {
    /* An action already on this key takes the old one, so nothing ends up unbound */
    const other = actionFor(event.code);
    if (other) {
      state.keys[other] = state.keys[state.binding];
    }
    state.keys[state.binding] = event.code;
    state.binding = null;
    localStorage.setItem('keys', JSON.stringify(state.keys));
  }
  renderKeys();
}

function keyLabel(code) {
  return code.replace(/^Key|^Digit/, '').replace(/^Arrow(.+)/, '$1 arrow');
}

function renderKeys() {
  const rows = ACTIONS.map(([action, label]) => {
    const waiting = state.binding === action;
    const row = document.createElement('tr');
    const name = document.createElement('td');
    const cell = document.createElement('td');
    const button = document.createElement('button');
    name.textContent = label;
    button.type = 'button';
    button.className = 'ghost';
    button.textContent = waiting ? 'Press a key' : keyLabel(state.keys[action]);
    button.setAttribute('aria-pressed', String(waiting));
    button.setAttribute('aria-label', `${label} key, ${keyLabel(state.keys[action])}`);
    button.addEventListener('click', () => {
      state.binding = waiting ? null : action;
      renderKeys();
    });
    cell.append(button);
    row.append(name, cell);
    return row;
  });
  $('key-rows').replaceChildren(...rows);
}

function resetKeys() {
  state.keys = { ...DEFAULT_KEYS };
  state.binding = null;
  localStorage.removeItem('keys');
  renderKeys();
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
  await persistResume();
}

/* ---------------- Save states ---------------- */

async function saveSlot(slot) {
  if (!state.loaded) {
    return;
  }
  await storeState(`slot${slot + 1}`, readState());
  showStatus(`Saved slot ${slot + 1}`);
  await refreshStates();
}

async function loadSlot(slot) {
  const stored = state.loaded && (await loadStoredState(`slot${slot + 1}`));
  if (!stored) {
    showStatus(`Slot ${slot + 1} is empty`);
    return;
  }
  const before = readState();
  if (!writeState(stored.bytes)) {
    showStatus(`Slot ${slot + 1} is from another version`);
    return;
  }
  draw();
  await storeState('undo', before);
  showStatus(`Loaded slot ${slot + 1}, F9 undoes`);
  await refreshStates();
}

async function undoLoad() {
  const stored = state.loaded && (await loadStoredState('undo'));
  if (!stored) {
    return;
  }
  /* Swap, so undoing again goes back to the slot */
  const before = readState();
  if (writeState(stored.bytes)) {
    draw();
    await storeState('undo', before);
    showStatus('Undid the last load');
  }
}

async function restart() {
  if (!state.rom) {
    return;
  }
  await loadRom(state.rom, null, false);
  await deleteState('resume');
  showStatus(`${state.title}, restarted`);
}

function slotLabel(slot, stored) {
  if (!stored) {
    return `Slot ${slot + 1}, empty`;
  }
  const time = new Date(stored.time).toLocaleString([], { month: 'short', day: 'numeric', hour: '2-digit', minute: '2-digit' });
  return `Slot ${slot + 1}, ${time}`;
}

async function refreshStates() {
  const select = $('state-slot');
  const chosen = select.value || '0';
  const options = [];
  for (let slot = 0; slot < SLOT_COUNT; slot++) {
    const option = document.createElement('option');
    option.value = String(slot);
    option.textContent = slotLabel(slot, state.loaded && (await loadStoredState(`slot${slot + 1}`)));
    options.push(option);
  }
  select.replaceChildren(...options);
  select.value = chosen;
  $('state-undo').disabled = !(state.loaded && (await loadStoredState('undo')));
}

function setResume(enabled) {
  state.resume = enabled;
  localStorage.setItem('resume', enabled ? '1' : '0');
  if (!enabled && state.loaded) {
    deleteState('resume');
  }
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
  $('state-save').addEventListener('click', () => saveSlot(Number($('state-slot').value)));
  $('state-load').addEventListener('click', () => loadSlot(Number($('state-slot').value)));
  $('state-undo').addEventListener('click', undoLoad);
  $('game-restart').addEventListener('click', restart);
  $('keys-reset').addEventListener('click', resetKeys);
  $('resume-toggle').checked = state.resume;
  $('resume-toggle').addEventListener('change', (e) => setResume(e.target.checked));
  $('fast-toggle').addEventListener('click', (e) => {
    state.fastToggled = !state.fastToggled;
    e.currentTarget.setAttribute('aria-pressed', String(state.fastToggled));
  });
}

function persistAll() {
  persistSave();
  persistResume();
}

function bindLifecycle() {
  setInterval(persistSave, SAVE_INTERVAL_MS);
  setInterval(persistResume, RESUME_INTERVAL_MS);
  addEventListener('pagehide', persistAll);
  document.addEventListener('visibilitychange', () => {
    if (document.hidden) {
      persistAll();
    }
  });
}

async function main() {
  state.gb = await createGameboy();
  state.ctx = $('screen').getContext('2d');
  state.image = state.ctx.createImageData(WIDTH, HEIGHT);
  state.gb._gb_set_palette(state.palette);

  bindKeyboard();
  renderKeys();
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
