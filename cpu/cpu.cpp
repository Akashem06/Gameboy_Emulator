/************************************************************************************************
 * @file   cpu.cpp
 *
 * @brief  Sharp LR35902 fetch, execute and interrupt dispatch
 *
 * @date   2024-11-24
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */
#include "gameboy.hpp"
#include "log.hpp"

/* Intra-component Headers */
#include "cpu.hpp"

#define ZERO_FLAG_BIT_OFFSET 7U
#define SUBTRACTION_FLAG_BIT_OFFSET 6U
#define HALF_CARRY_FLAG_BIT_OFFSET 5U
#define CARRY_FLAG_BIT_OFFSET 4U

#define HALT_CYCLES 1U               /* M-cycles burned per step while halted */
#define INTERRUPT_DISPATCH_CYCLES 5U /* M-cycles to push PC and jump to a vector */

u8 CPU::fetch8() {
  u8 return_val = gameboy->get_memory_controller().read(pc.get());
  pc.increment();
  return return_val;
}

u16 CPU::fetch16() {
  u16 low = fetch8();
  u16 high = fetch8();

  return (high << 8U) | low;
}

u8 CPU::read8(u16 address) {
  u8 result = gameboy->get_memory_controller().read(address);
  return result;
}

u16 CPU::read16(u16 address) {
  u16 low = read8(address);
  u16 high = read8(address + 1U);

  return (high << 8U) | low;
}

void CPU::write8(u16 address, u8 value) {
  gameboy->get_memory_controller().write(address, value);
}

void CPU::write16(u16 address, u16 value) {
  write8(address, static_cast<u8>(value & 0xFFU));
  write8(address + 1U, static_cast<u8>((value >> 8U) & 0xFFU));
}

u32 CPU::execute(u8 opcode) {
  Cycles instruction_cycles;
  if (opcode == 0xCB) {
    u8 cb_opcode = fetch8();
    instruction_cycles = opcode_handler.handle_cb_opcode(cb_opcode);
  } else {
    instruction_cycles = opcode_handler.handle_opcode(opcode);
  }

  return instruction_cycles;
}

u8 CPU::pending_interrupts() const {
  return interrupt_flag.get() & interrupt_enabled_reg.get() & 0x1FU;
}

bool CPU::handle_interrupts() {
  /* Ordered by priority, VBlank (bit 0) is serviced first */
  static const struct {
    interrupts::flags flag;
    interrupts::vector vector;
  } table[] = {
    { interrupts::flags::vblank, interrupts::vector::vblank }, { interrupts::flags::lcdc_status, interrupts::vector::lcdc_status },
    { interrupts::flags::timer, interrupts::vector::timer },   { interrupts::flags::serial, interrupts::vector::serial },
    { interrupts::flags::joypad, interrupts::vector::joypad },
  };

  u8 fired_interrupts = pending_interrupts();
  if (!interrupts_enabled || fired_interrupts == 0U) {
    return false;
  }

  for (const auto &entry : table) {
    u8 mask = static_cast<u8>(entry.flag);
    if ((fired_interrupts & mask) == 0U) {
      continue;
    }

    interrupts_enabled = false;
    interrupt_flag.set(interrupt_flag.get() & ~mask);
    stack_push_16(pc.get());
    pc.set(static_cast<u16>(entry.vector));
    return true;
  }

  return false;
}

void CPU::apply_scheduled_ime(bool was_scheduled) {
  /* DI between EI and here cancels the schedule */
  if (was_scheduled && ime_scheduled) {
    interrupts_enabled = true;
    ime_scheduled = false;
  }
}

u8 CPU::get_byte_from_pc() {
  u8 byte = gameboy->get_memory_controller().read(pc.get());
  pc.increment();
  return byte;  // Cycles come from the opcode table
}

i8 CPU::get_signed_byte_from_pc() {
  u8 byte = get_byte_from_pc();
  return static_cast<i8>(byte);
}

u16 CPU::get_word_from_pc() {
  u8 low_byte = get_byte_from_pc();
  u8 high_byte = get_byte_from_pc();

  return ((u16)(high_byte) << 8U) | (low_byte);
}

bool CPU::is_condition(Condition condition) {
  bool should_branch;

  switch (condition) {
    case Condition::C:
      should_branch = get_carry();
      break;
    case Condition::NC:
      should_branch = !get_carry();
      break;
    case Condition::Z:
      should_branch = get_zero();
      break;
    case Condition::NZ:
      should_branch = !get_zero();
      break;
    default:  // Should not happen
      should_branch = false;
      break;
  }

  branch_taken = should_branch;
  return should_branch;
}

void CPU::request_interrupt(interrupts::flags flag) {
  interrupt_flag.set(interrupt_flag.get() | static_cast<u8>(flag));
}

void CPU::set_zero(bool value) {
  u16 reg_val = af.get();

  if (value) {
    reg_val |= 1U << ZERO_FLAG_BIT_OFFSET;
  } else {
    reg_val &= ~(1U << ZERO_FLAG_BIT_OFFSET);
  }

  af.set(reg_val);
}

void CPU::set_subtract(bool value) {
  u16 reg_val = af.get();

  if (value) {
    reg_val |= 1U << SUBTRACTION_FLAG_BIT_OFFSET;
  } else {
    reg_val &= ~(1U << SUBTRACTION_FLAG_BIT_OFFSET);
  }

  af.set(reg_val);
}

void CPU::set_half_carry(bool value) {
  u16 reg_val = af.get();

  if (value) {
    reg_val |= 1U << HALF_CARRY_FLAG_BIT_OFFSET;
  } else {
    reg_val &= ~(1U << HALF_CARRY_FLAG_BIT_OFFSET);
  }

  af.set(reg_val);
}

void CPU::set_carry(bool value) {
  u16 reg_val = af.get();

  if (value) {
    reg_val |= 1U << CARRY_FLAG_BIT_OFFSET;
  } else {
    reg_val &= ~(1U << CARRY_FLAG_BIT_OFFSET);
  }

  af.set(reg_val);
}

bool CPU::get_zero() {
  return (af.get() & (1U << ZERO_FLAG_BIT_OFFSET)) == (1U << ZERO_FLAG_BIT_OFFSET);
}

bool CPU::get_subtract() {
  return (af.get() & (1U << SUBTRACTION_FLAG_BIT_OFFSET)) == (1U << SUBTRACTION_FLAG_BIT_OFFSET);
}

bool CPU::get_half_carry() {
  return (af.get() & (1U << HALF_CARRY_FLAG_BIT_OFFSET)) == (1U << HALF_CARRY_FLAG_BIT_OFFSET);
}

bool CPU::get_carry() {
  return (af.get() & (1U << CARRY_FLAG_BIT_OFFSET)) == (1U << CARRY_FLAG_BIT_OFFSET);
}

void CPU::stack_push_16(u16 value) {
  /* Stack grows downwards */
  sp.decrement();
  gameboy->get_memory_controller().write(sp.get(), static_cast<u8>((value >> 8U) & 0xFFU));

  sp.decrement();
  gameboy->get_memory_controller().write(sp.get(), static_cast<u8>(value & 0xFFU));
}

u16 CPU::stack_pop_16() {
  /* Stack pops upwards */
  u16 low_byte = gameboy->get_memory_controller().read(sp.get());
  sp.increment();

  u16 high_byte = gameboy->get_memory_controller().read(sp.get());
  sp.increment();

  return (high_byte << 8U) | low_byte;
}

CPU::CPU() : opcode_handler(), af(a, f), bc(b, c), de(d, e), hl(h, l) {}

void CPU::init(bool cgb) {
  /* Register values left by the DMG or CGB boot ROM, see pandocs Power Up Sequence */
  if (cgb) {
    af.set(0x1180);
    bc.set(0x0000);
    de.set(0xFF56);
    hl.set(0x000D);
  } else {
    af.set(0x01B0);
    bc.set(0x0013);
    de.set(0x00D8);
    hl.set(0x014D);
  }
  sp.set(HIGH_RAM_START_ADDRESS);
  pc.set(PROGRAM_COUNTER_START_VALUE);

  interrupts_enabled = false;
  ime_scheduled = false;
  halted = false;
  branch_taken = false;
  double_speed = false;
  speed_switch_armed = false;
  cycles = 0U;

  interrupt_flag.set(0xE1U);
  interrupt_enabled_reg.set(0x00U);

  log_debug("PC On init: %u\r\n", pc.get());
}

u32 CPU::step() {
  branch_taken = false;

  /* HALT wakes on any pending interrupt, even with IME off */
  if (halted) {
    if (pending_interrupts() == 0U) {
      return HALT_CYCLES;
    }
    halted = false;
  }

  if (handle_interrupts()) {
    return INTERRUPT_DISPATCH_CYCLES;
  }

  bool ime_was_scheduled = ime_scheduled;
  u8 opcode = fetch8();
  u32 instruction_cycles = execute(opcode);
  apply_scheduled_ime(ime_was_scheduled);

  return instruction_cycles;
}

u8 CPU::read_key1() const {
  return (double_speed ? 0x80U : 0U) | (speed_switch_armed ? 0x01U : 0U) | 0x7EU;
}

void CPU::write_key1(u8 value) {
  speed_switch_armed = value & 0x01U;
}

void CPU::stop() {
  /* STOP is two bytes long, the second is skipped */
  pc.set(pc.get() + 1U);
  if (!speed_switch_armed) {
    return;
  }

  double_speed = !double_speed;
  speed_switch_armed = false;
  gameboy->get_timer().reset_divider();
}

void CPU::set_gameboy(Gameboy *gb) {
  this->gameboy = gb;
}

void CPU::serialize(StateIo &io) {
  io.fields(a, f, b, c, d, e, h, l, sp, pc, interrupt_flag, interrupt_enabled_reg);
  io.fields(interrupts_enabled, ime_scheduled, halted, branch_taken, double_speed, speed_switch_armed, cycles);
}
