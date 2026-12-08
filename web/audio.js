/************************************************************************************************
 * @file   audio.js
 *
 * @brief  Play the APU's samples through Web Audio
 *
 * @date   2026-12-08
 * @author Aryan Kashem
 *
 * @details Each display frame's samples become one AudioBuffer, scheduled back to back a little
 *          ahead of the playback clock. Browsers only start sound after a click or key press, so the
 *          AudioContext is created on the first one
 ************************************************************************************************/

const SAMPLE_RATE = 48000; /* Matches APU::SAMPLE_RATE */
const LEAD_S = 0.05; /* Scheduling lead after a gap, absorbs frame jitter */
const MAX_LEAD_S = 0.15; /* Past this the page is ahead of the speakers, drop audio to catch up */

const audio = {
  ctx: null,
  enabled: true,
  next: 0, /* AudioContext time the next buffer starts at */
};

function unlock() {
  if (!audio.ctx) {
    audio.ctx = new AudioContext();
  }
  if (audio.enabled) {
    audio.ctx.resume();
  }
}

/**
 * Start listening for the first click or key press that is allowed to start sound
 * @param enabled Whether sound starts on
 */
export function initAudio(enabled) {
  audio.enabled = enabled;
  for (const type of ['pointerdown', 'keydown']) {
    addEventListener(type, unlock, { capture: true });
  }
}

/**
 * Turn sound on or off, off suspends the AudioContext so queued sound stops at once
 * @param enabled True for sound on
 */
export function setSoundEnabled(enabled) {
  audio.enabled = enabled;
  if (!audio.ctx) {
    return;
  }
  if (enabled) {
    audio.ctx.resume();
  } else {
    audio.ctx.suspend();
  }
}

/** @returns True while sound is on */
export function isSoundEnabled() {
  return audio.enabled;
}

function schedule(samples, frames) {
  const ctx = audio.ctx;
  const buffer = ctx.createBuffer(2, frames, SAMPLE_RATE);
  const left = buffer.getChannelData(0);
  const right = buffer.getChannelData(1);
  for (let i = 0; i < frames; i++) {
    left[i] = samples[i * 2];
    right[i] = samples[i * 2 + 1];
  }

  const source = ctx.createBufferSource();
  source.buffer = buffer;
  source.connect(ctx.destination);
  source.start(audio.next);
  audio.next += buffer.duration;
}

/**
 * Hand the frame's sound to the speakers and clear the core's buffer
 * @param gb Emscripten module with the gb_audio_* exports
 * @param play False to drop the sound, used while fast-forwarding
 */
export function playAudio(gb, play) {
  const frames = gb._gb_audio_count();
  const ctx = audio.ctx;
  if (frames > 0 && play && audio.enabled && ctx && ctx.state === 'running') {
    const now = ctx.currentTime;
    if (audio.next < now) {
      audio.next = now + LEAD_S;
    }
    if (audio.next < now + MAX_LEAD_S) {
      /* HEAPU8 is re-read every call, memory growth replaces the buffer */
      schedule(new Float32Array(gb.HEAPU8.buffer, gb._gb_audio_samples(), frames * 2), frames);
    }
  }
  gb._gb_audio_clear();
}
