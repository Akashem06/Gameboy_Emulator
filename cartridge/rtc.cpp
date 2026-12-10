/************************************************************************************************
 * @file   rtc.cpp
 *
 * @brief  MBC3 real time clock
 *
 * @date   2026-12-08
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */

/* Intra-component Headers */
#include "rtc.hpp"

static void s_put_le(std::vector<u8> &out, u64 value, u32 bytes) {
  for (u32 i = 0U; i < bytes; i++) {
    out.push_back(static_cast<u8>(value >> (i * 8U)));
  }
}

static u64 s_get_le(const u8 *data, u32 bytes) {
  u64 value = 0U;
  for (u32 i = 0U; i < bytes; i++) {
    value |= static_cast<u64>(data[i]) << (i * 8U);
  }
  return value;
}

void Rtc::tick(u32 clocks) {
  if (halted) {
    return;
  }

  sub_clocks += clocks;
  while (sub_clocks >= CLOCKS_PER_SECOND) {
    sub_clocks -= CLOCKS_PER_SECOND;
    advance(1U);
  }
}

void Rtc::advance(u64 elapsed) {
  if (halted) {
    return;
  }

  /* Carry each unit into the next, out of range values written by the game wrap here too */
  u64 total = elapsed + seconds;
  seconds = total % 60U;
  total = (total / 60U) + minutes;
  minutes = total % 60U;
  total = (total / 60U) + hours;
  hours = total % 24U;
  total = (total / 24U) + days;
  if (total > 511U) {
    day_carry = true;
  }
  days = total % 512U;
}

std::array<u8, Rtc::REGISTER_COUNT> Rtc::live_registers() const {
  u8 day_high = ((days >> 8U) & 0x01U) | (halted ? 0x40U : 0U) | (day_carry ? 0x80U : 0U);
  return { seconds, minutes, hours, static_cast<u8>(days & 0xFFU), day_high };
}

void Rtc::latch(u8 byte) {
  if (last_latch == 0x00U && byte == 0x01U) {
    latched = live_registers();
  }
  last_latch = byte;
}

u8 Rtc::read(u8 reg) const {
  return reg < REGISTER_COUNT ? latched[reg] : 0xFFU;
}

void Rtc::write(u8 reg, u8 value) {
  switch (reg) {
    case 0U:
      seconds = value & 0x3FU;
      sub_clocks = 0U;
      break;
    case 1U:
      minutes = value & 0x3FU;
      break;
    case 2U:
      hours = value & 0x1FU;
      break;
    case 3U:
      days = (days & 0x100U) | value;
      break;
    case 4U:
      days = (days & 0xFFU) | ((value & 0x01U) << 8U);
      halted = value & 0x40U;
      day_carry = value & 0x80U;
      break;
    default:
      break;
  }
}

void Rtc::serialize(std::vector<u8> &out, u64 now) const {
  for (u8 value : live_registers()) {
    s_put_le(out, value, 4U);
  }
  for (u8 value : latched) {
    s_put_le(out, value, 4U);
  }
  s_put_le(out, now, 8U);
}

bool Rtc::deserialize(const u8 *data, std::size_t size, u64 now) {
  if (size < MIN_SAVE_BYTES) {
    return false;
  }

  for (u8 reg = 0U; reg < REGISTER_COUNT; reg++) {
    write(reg, static_cast<u8>(s_get_le(data + (reg * 4U), 4U)));
    latched[reg] = static_cast<u8>(s_get_le(data + ((REGISTER_COUNT + reg) * 4U), 4U));
  }

  u64 saved_at = s_get_le(data + 40U, size >= SAVE_BYTES ? 8U : 4U);
  if (now > saved_at) {
    advance(now - saved_at);
  }
  return true;
}

void Rtc::serialize(StateIo &io, u64 now) {
  u64 saved_at = now;
  io.fields(seconds, minutes, hours, days, halted, day_carry, sub_clocks, last_latch, latched, saved_at);
  if (io.loading() && !io.failed() && now > saved_at) {
    advance(now - saved_at);
  }
}
