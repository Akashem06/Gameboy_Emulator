/************************************************************************************************
 * @file   state_io.cpp
 *
 * @brief  Save state reader / writer
 *
 * @date   2026-12-10
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */

/* Intra-component Headers */
#include "state_io.hpp"

StateIo::StateIo(std::vector<u8> &out) : out(&out) {}

StateIo::StateIo(const u8 *data, std::size_t size) : in(data), in_size(size) {}

void StateIo::bytes(u8 *data, std::size_t size) {
  if (!loading()) {
    out->insert(out->end(), data, data + size);
    return;
  }

  if (fail || size > in_size - position) {
    fail = true;
    return;
  }
  std::memcpy(data, in + position, size);
  position += size;
}

void StateIo::field(std::vector<u8> &values) {
  /* Sizes come from the ROM header, so a mismatch means the state belongs to another cartridge */
  u32 size = static_cast<u32>(values.size());
  field(size);
  if (size != values.size()) {
    fail = true;
    return;
  }
  bytes(values.data(), values.size());
}

void StateIo::field(Register8 &reg) {
  u8 value = reg.get();
  field(value);
  reg.set(value);
}

void StateIo::field(Register16 &reg) {
  u16 value = reg.get();
  field(value);
  reg.set(value);
}
