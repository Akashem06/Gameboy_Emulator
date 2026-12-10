#pragma once

/************************************************************************************************
 * @file   cpu.hpp
 *
 * @brief  Header file for the Sharp LR35902 CPU
 *
 * @date   2024-11-24
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */
#include "common.hpp"
#include "memory_controller.hpp"
#include "register.hpp"
#include "state_io.hpp"

/* Intra-component Headers */
#include "interrupts.hpp"
#include "opcode_handler.hpp"

/**
 * @defgroup CPU
 * @brief    Sharp LR35902 CPU
 * @{
 */

class Gameboy;

/**
 * @class   CPU
 * @brief   Sharp LR35902 registers, flags, stack and interrupt dispatch
 * @details Registers and flags follow https://gbdev.io/pandocs/CPU_Registers_and_Flags.html.
 *          Instruction logic lives in OpcodeHandler, which is a friend so it can reach the 8-bit registers
 */
class CPU {
 private:
  Gameboy *gameboy = nullptr; /**< Owning emulator, set by set_gameboy() */

  Register8 a; /**< Accumulator */
  Register8 f; /**< Flags (Z N H C in bits 7 - 4) */
  Register8 b; /**< Register B */
  Register8 c; /**< Register C */
  Register8 d; /**< Register D */
  Register8 e; /**< Register E */
  Register8 h; /**< Register H */
  Register8 l; /**< Register L */

  OpcodeHandler opcode_handler; /**< Decodes and runs each opcode */

  u32 cycles = 0U; /**< M-cycles run since init */

  u8 fetch8();
  u16 fetch16();
  u8 read8(u16 address);
  u16 read16(u16 address);
  void write8(u16 address, u8 value);
  void write16(u16 address, u16 value);

  u32 execute(u8 opcode);

  bool handle_interrupts();
  u8 pending_interrupts() const;
  void apply_scheduled_ime(bool was_scheduled);

 public:
  friend OpcodeHandler;

  Register8 interrupt_flag;        /**< IF (0xFF0F), requested interrupts */
  Register8 interrupt_enabled_reg; /**< IE (0xFFFF), enabled interrupts */
  bool interrupts_enabled = false; /**< IME, master interrupt enable */
  bool ime_scheduled = false;      /**< Set by EI, IME turns on after the next instruction */
  bool halted = false;             /**< Set by HALT, cleared by any pending interrupt */
  bool branch_taken = false;       /**< Last conditional instruction branched, picks the cycle table */
  bool double_speed = false;       /**< CGB double speed mode, the CPU and timers run at 2x */
  bool speed_switch_armed = false; /**< KEY1 bit 0, the next STOP switches speed */

  RegisterPair af; /**< Accumulator and flags */
  RegisterPair bc; /**< B high, C low */
  RegisterPair de; /**< D high, E low */
  RegisterPair hl; /**< H high, L low */
  Register16 sp;   /**< Stack pointer */
  Register16 pc;   /**< Program counter */

  /**
   * @brief   Construct a CPU with the register pairs bound to their 8-bit halves
   */
  CPU();

  /**
   * @brief   Load the register values the boot ROM leaves behind
   * @param   cgb True for the CGB boot ROM's values, games check A == 0x11 to find colour hardware
   */
  void init(bool cgb);

  /** @brief  Read KEY1 (0xFF4D), bit 7 current speed, bit 0 switch armed */
  u8 read_key1() const;

  /**
   * @brief   Write KEY1 (0xFF4D)
   * @param   value Bit 0 arms a speed switch on the next STOP
   */
  void write_key1(u8 value);

  /** @brief  Run STOP, which switches speed when KEY1 armed it */
  void stop();

  /**
   * @brief   Run one instruction, interrupt dispatch or halted cycle
   * @return  M-cycles taken
   */
  u32 step();

  /** @brief  Set or clear the zero flag (Z) */
  void set_zero(bool value);
  /** @brief  Set or clear the subtract flag (N) */
  void set_subtract(bool value);
  /** @brief  Set or clear the half carry flag (H) */
  void set_half_carry(bool value);
  /** @brief  Set or clear the carry flag (C) */
  void set_carry(bool value);
  /** @brief  Read the zero flag (Z) */
  bool get_zero();
  /** @brief  Read the subtract flag (N) */
  bool get_subtract();
  /** @brief  Read the half carry flag (H) */
  bool get_half_carry();
  /** @brief  Read the carry flag (C) */
  bool get_carry();

  /**
   * @brief   Push a word, high byte first, and move SP down by 2
   * @param   value Word to push
   */
  void stack_push_16(u16 value);

  /**
   * @brief   Pop a word and move SP up by 2
   * @return  Popped word
   */
  u16 stack_pop_16();

  /** @brief  Read the immediate byte at PC and advance PC */
  u8 get_byte_from_pc();
  /** @brief  Read the immediate byte at PC as a signed offset and advance PC */
  i8 get_signed_byte_from_pc();
  /** @brief  Read the little endian immediate word at PC and advance PC by 2 */
  u16 get_word_from_pc();

  /**
   * @brief   Test a branch condition against the flags and record it in branch_taken
   * @param   condition Condition to test
   * @return  True if the branch should be taken
   */
  bool is_condition(Condition condition);

  /**
   * @brief   Request an interrupt by setting its bit in IF
   * @param   flag Interrupt mask, not a bit index
   */
  void request_interrupt(interrupts::flags flag);

  /**
   * @brief   Point the CPU at the emulator that owns it
   * @param   gb Owning emulator
   */
  void set_gameboy(Gameboy *gb);

  /**
   * @brief   Save or load the registers and interrupt state
   * @param   io Save state pass
   */
  void serialize(StateIo &io);

  /** @brief  Get the opcode handler */
  OpcodeHandler &get_opcode_handler() {
    return opcode_handler;
  }
};

/** @} */
