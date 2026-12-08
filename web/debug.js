/************************************************************************************************
 * @file   debug.js
 *
 * @brief  Live debug panels, CPU registers, background map, tile data, sprites, cartridge banks and timer
 *
 * @date   2026-12-07
 * @author Aryan Kashem
 ************************************************************************************************/

const REFRESH_MS = 100;
const TILE_COUNT = 384;
const SPRITE_COUNT = 40;
const OAM_CELL_W = 10; /* 8 px sprite plus a 2 px gap */
const OAM_CELL_H = 18; /* 16 px tall sprite plus a 2 px gap */

/* Slot order of DebugSlot in web_api.cpp */
const SLOTS = [
  'PC', 'SP', 'AF', 'BC', 'DE', 'HL', 'IME', 'HALTED', 'IE', 'IF', 'OPCODE', 'OPERAND',
  'LCDC', 'STAT', 'LY', 'LYC', 'SCY', 'SCX', 'WY', 'WX', 'BGP', 'OBP0', 'OBP1',
  'DIV', 'TIMA', 'TMA', 'TAC', 'MAPPER', 'ROM_BANK', 'ROM_BANKS', 'RAM_BANK', 'CYCLES',
];

const MAPPERS = ['None', 'MBC1', 'MBC3', 'MBC5'];
const PPU_MODES = ['HBlank', 'VBlank', 'OAM scan', 'Drawing'];
const INTERRUPTS = ['VBlank', 'LCD', 'Timer', 'Serial', 'Joypad'];
const TIMER_HZ = [4096, 262144, 65536, 16384];

const $ = (id) => document.getElementById(id);
const hex = (value, digits) => value.toString(16).toUpperCase().padStart(digits, '0');

const view = {
  gb: null,
  visible: false,
  last: 0,
  fields: {},
  canvases: {},
  meters: {},
  bankCount: -1,
};

/* ---------------- Setup ---------------- */

/* Build a <dl> of label/value rows once, later refreshes only touch the values */
function buildRows(listId, labels) {
  const list = $(listId);
  for (const label of labels) {
    const row = document.createElement('div');
    const dt = document.createElement('dt');
    const dd = document.createElement('dd');
    dt.textContent = label;
    dd.textContent = '-';
    row.append(dt, dd);
    list.append(row);
    view.fields[`${listId}:${label}`] = dd;
  }
}

function setRow(listId, label, text) {
  view.fields[`${listId}:${label}`].textContent = text;
}

function buildFlags() {
  for (const name of ['Z', 'N', 'H', 'C']) {
    const lamp = document.createElement('span');
    lamp.textContent = name;
    $('dbg-flags').append(lamp);
  }
}

function buildMeters() {
  for (const name of ['DIV', 'TIMA']) {
    const row = document.createElement('div');
    row.className = 'meter';
    row.innerHTML = `<span>${name}</span><span class="meter-bar"><i></i></span><span>00</span>`;
    $('dbg-meters').append(row);
    view.meters[name] = { bar: row.querySelector('i'), value: row.lastElementChild };
  }
}

function setMeter(name, value) {
  view.meters[name].bar.style.width = `${(value / 255) * 100}%`;
  view.meters[name].value.textContent = hex(value, 2);
}

function setupCanvas(id) {
  const canvas = $(id);
  const ctx = canvas.getContext('2d');
  view.canvases[id] = { canvas, ctx, image: ctx.createImageData(canvas.width, canvas.height) };
}

/**
 * Prepare the panels and start refreshing them while they are on screen
 * @param gb Emscripten module with the gb_* exports
 */
export function initDebug(gb) {
  view.gb = gb;
  if (gb._gb_debug_slots() !== SLOTS.length) {
    console.warn('debug.js slot list is out of sync with web_api.cpp');
  }

  buildRows('dbg-cpu', ['PC', 'SP', 'AF', 'BC', 'DE', 'HL']);
  buildRows('dbg-int', ['IME', 'IE', 'IF', 'State']);
  buildRows('dbg-ppu', ['LCDC', 'Mode', 'LY', 'SCX', 'SCY', 'WX', 'WY', 'BGP']);
  buildRows('dbg-vram', ['In use', 'Map at', 'Tiles at']);
  buildRows('dbg-obj', ['On screen', 'Size', 'OBP0', 'OBP1']);
  buildRows('dbg-cart', ['Mapper', 'ROM bank', 'RAM bank', 'Timer', 'Cycles', 'WASM', 'Speed']);
  buildFlags();
  buildMeters();
  ['dbg-bg', 'dbg-tiles', 'dbg-oam'].forEach(setupCanvas);

  new IntersectionObserver((entries) => {
    view.visible = entries.some((e) => e.isIntersecting);
  }).observe($('inside-title').closest('section'));
}

/* ---------------- Reading WASM memory ---------------- */

function readState() {
  const ptr = view.gb._gb_debug_state();
  const words = new Uint16Array(view.gb.HEAPU8.buffer, ptr, SLOTS.length);
  return Object.fromEntries(SLOTS.map((name, i) => [name, words[i]]));
}

function readBytes(ptr, length) {
  return view.gb.HEAPU8.subarray(ptr, ptr + length);
}

function readShades() {
  const bytes = readBytes(view.gb._gb_shades(), 16);
  return [0, 1, 2, 3].map((i) => bytes.subarray(i * 4, i * 4 + 4));
}

/* ---------------- Text panels ---------------- */

function drawCpu(s) {
  for (const reg of ['PC', 'SP', 'AF', 'BC', 'DE', 'HL']) {
    setRow('dbg-cpu', reg, hex(s[reg], 4));
  }

  const lamps = $('dbg-flags').children;
  for (let i = 0; i < 4; i++) {
    lamps[i].classList.toggle('on', (s.AF & (0x80 >> i)) !== 0);
  }

  const cb = s.OPCODE === 0xcb;
  const name = view.gb.UTF8ToString(view.gb._gb_opcode_name(cb ? s.OPERAND : s.OPCODE, cb ? 1 : 0));
  $('dbg-op').textContent = `${hex(s.OPCODE, 2)}${cb ? ` ${hex(s.OPERAND, 2)}` : ''}  ${name}`;

  const pending = INTERRUPTS.filter((_, bit) => s.IF & s.IE & (1 << bit));
  setRow('dbg-int', 'IME', s.IME ? 'On' : 'Off');
  setRow('dbg-int', 'IE', hex(s.IE, 2));
  setRow('dbg-int', 'IF', hex(s.IF & 0x1f, 2));
  setRow('dbg-int', 'State', s.HALTED ? 'Halted' : pending.length ? pending[0] : 'Running');
}

function drawPpu(s) {
  setRow('dbg-ppu', 'LCDC', hex(s.LCDC, 2));
  setRow('dbg-ppu', 'Mode', s.LCDC & 0x80 ? PPU_MODES[s.STAT & 0x03] : 'LCD off');
  setRow('dbg-ppu', 'LY', String(s.LY));
  for (const reg of ['SCX', 'SCY', 'WX', 'WY']) {
    setRow('dbg-ppu', reg, String(s[reg]));
  }
  setRow('dbg-ppu', 'BGP', hex(s.BGP, 2));
}

/* One square per 16 KB ROM bank, rebuilt only when a new cartridge changes the count */
function drawBanks(count, mapped) {
  const strip = $('dbg-banks');
  if (count !== view.bankCount) {
    view.bankCount = count;
    strip.replaceChildren(...Array.from({ length: count }, () => document.createElement('span')));
  }
  [...strip.children].forEach((cell, i) => {
    cell.classList.toggle('fixed', i === 0);
    cell.classList.toggle('on', i === mapped);
  });
}

function drawCart(s, stats) {
  const mapped = s.ROM_BANK % Math.max(s.ROM_BANKS, 1);
  setRow('dbg-cart', 'Mapper', MAPPERS[s.MAPPER] || '?');
  setRow('dbg-cart', 'ROM bank', `${mapped} of ${s.ROM_BANKS}`);
  setRow('dbg-cart', 'RAM bank', String(s.RAM_BANK));
  setRow('dbg-cart', 'Timer', s.TAC & 0x04 ? `${TIMER_HZ[s.TAC & 0x03]} Hz` : 'Off');
  setRow('dbg-cart', 'Cycles', `${s.CYCLES} M`);
  setRow('dbg-cart', 'WASM', `${stats.emuMs.toFixed(2)} ms`);
  setRow('dbg-cart', 'Speed', `${stats.speed}x`);
  drawBanks(s.ROM_BANKS, mapped);
  setMeter('DIV', s.DIV);
  setMeter('TIMA', s.TIMA);
}

/* ---------------- Pixel panels ---------------- */

/* Colour index 0-3 of one pixel in a 16 byte 2bpp tile */
function tilePixel(vram, tileAddr, x, y) {
  const lo = vram[tileAddr + y * 2];
  const hi = vram[tileAddr + y * 2 + 1];
  const bit = 7 - x;
  return (((hi >> bit) & 1) << 1) | ((lo >> bit) & 1);
}

function putPixel(data, width, x, y, rgba, alpha = 255) {
  const i = (y * width + x) * 4;
  data[i] = rgba[0];
  data[i + 1] = rgba[1];
  data[i + 2] = rgba[2];
  data[i + 3] = alpha;
}

/* Map a colour index through a palette register (BGP, OBP0, OBP1) */
const shadeOf = (palette, index) => (palette >> (index * 2)) & 0x03;

/* Tiles with at least one non-zero byte */
function countTilesInUse(vram) {
  let used = 0;
  for (let t = 0; t < TILE_COUNT; t++) {
    used += vram.subarray(t * 16, t * 16 + 16).some((b) => b !== 0) ? 1 : 0;
  }
  return used;
}

function drawTiles(vram, shades, s) {
  const bgp = s.BGP;
  setRow('dbg-vram', 'In use', `${countTilesInUse(vram)} of ${TILE_COUNT}`);
  setRow('dbg-vram', 'Map at', s.LCDC & 0x08 ? '9C00' : '9800');
  setRow('dbg-vram', 'Tiles at', s.LCDC & 0x10 ? '8000' : '8800');
  const { ctx, image } = view.canvases['dbg-tiles'];
  for (let t = 0; t < TILE_COUNT; t++) {
    const ox = (t % 16) * 8;
    const oy = Math.floor(t / 16) * 8;
    for (let y = 0; y < 8; y++) {
      for (let x = 0; x < 8; x++) {
        putPixel(image.data, 128, ox + x, oy + y, shades[shadeOf(bgp, tilePixel(vram, t * 16, x, y))]);
      }
    }
  }
  ctx.putImageData(image, 0, 0);
}

/* VRAM offset of a background tile, LCDC bit 4 picks unsigned 0x8000 or signed 0x8800 addressing */
function bgTileAddr(lcdc, index) {
  return lcdc & 0x10 ? index * 16 : 0x1000 + ((index << 24) >> 24) * 16;
}

function drawBackground(vram, shades, s) {
  const { ctx, image } = view.canvases['dbg-bg'];
  const map = s.LCDC & 0x08 ? 0x1c00 : 0x1800;
  for (let ty = 0; ty < 32; ty++) {
    for (let tx = 0; tx < 32; tx++) {
      const addr = bgTileAddr(s.LCDC, vram[map + ty * 32 + tx]);
      for (let y = 0; y < 8; y++) {
        for (let x = 0; x < 8; x++) {
          putPixel(image.data, 256, tx * 8 + x, ty * 8 + y, shades[shadeOf(s.BGP, tilePixel(vram, addr, x, y))]);
        }
      }
    }
  }
  ctx.putImageData(image, 0, 0);
  drawViewport(ctx, s.SCX, s.SCY);
}

/* Outline the 160x144 screen window, split into up to four boxes where it wraps past 256 */
function drawViewport(ctx, scx, scy) {
  ctx.strokeStyle = getComputedStyle(document.documentElement).getPropertyValue('--accent').trim() || '#c9a76a';
  ctx.lineWidth = 2;
  for (const dx of [0, -256]) {
    for (const dy of [0, -256]) {
      ctx.strokeRect(scx + dx + 1, scy + dy + 1, 158, 142);
    }
  }
}

function drawSprites(vram, oam, shades, s) {
  const { ctx, image } = view.canvases['dbg-oam'];
  const tall = (s.LCDC & 0x04) !== 0;
  const width = image.width;
  image.data.fill(0);
  const slot = shades[0];

  let onScreen = 0;
  for (let n = 0; n < SPRITE_COUNT; n++) {
    const [sy, sx, tile, flags] = oam.subarray(n * 4, n * 4 + 4);
    const visible = sy > 0 && sy < 160 && sx > 0 && sx < 168;
    onScreen += visible ? 1 : 0;

    const palette = flags & 0x10 ? s.OBP1 : s.OBP0;
    const ox = (n % 8) * OAM_CELL_W;
    const oy = Math.floor(n / 8) * OAM_CELL_H;
    const base = (tall ? tile & 0xfe : tile) * 16;
    for (let y = 0; y < (tall ? 16 : 8); y++) {
      for (let x = 0; x < 8; x++) {
        const index = tilePixel(vram, base, x, y);
        if (index !== 0) {
          putPixel(image.data, width, ox + x, oy + y, shades[shadeOf(palette, index)], visible ? 255 : 70);
        } else {
          putPixel(image.data, width, ox + x, oy + y, slot, visible ? 60 : 25); // Faint slot so empty sprites still show
        }
      }
    }
  }
  ctx.putImageData(image, 0, 0);
  setRow('dbg-obj', 'On screen', `${onScreen} of ${SPRITE_COUNT}`);
  setRow('dbg-obj', 'Size', tall ? '8x16' : '8x8');
  setRow('dbg-obj', 'OBP0', hex(s.OBP0, 2));
  setRow('dbg-obj', 'OBP1', hex(s.OBP1, 2));
}

/* ---------------- Refresh ---------------- */

/**
 * Redraw the panels, throttled to REFRESH_MS and skipped while they are scrolled away
 * @param now Frame timestamp from requestAnimationFrame
 * @param stats Frontend numbers the core does not know, { emuMs, speed }
 */
export function refreshDebug(now, stats) {
  if (!view.gb || !view.visible || now - view.last < REFRESH_MS || !view.gb._gb_vram()) {
    return;
  }
  view.last = now;

  const s = readState();
  const vram = readBytes(view.gb._gb_vram(), 0x2000);
  const oam = readBytes(view.gb._gb_oam(), SPRITE_COUNT * 4);
  const shades = readShades();

  drawCpu(s);
  drawPpu(s);
  drawCart(s, stats);
  drawTiles(vram, shades, s);
  drawBackground(vram, shades, s);
  drawSprites(vram, oam, shades, s);
}
