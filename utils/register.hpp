#pragma once

/************************************************************************************************
 * @file   register.hpp
 *
 * @brief  Header file for the register types
 *
 * @date   2025-06-01
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */

/* Intra-component Headers */
#include "common.hpp"

/**
 * @defgroup Register
 * @brief    CPU and IO register value types
 * @{
 */

/**
 * @class   Register8
 * @brief   8-bit register with bit helpers
 * @details A value type. Anything that writes one must take it by reference
 */
class Register8 {
  friend class RegisterPair;

 public:
  /** @brief  Construct a register holding 0 */
  Register8() = default;

  /** @brief  Read the value */
  u8 get() const;
  /** @brief  Overwrite the value */
  void set(u8 new_value);

  /** @brief  Clear the value to 0 */
  void reset();

  /**
   * @brief   Test one bit
   * @param   bit Bit index (0 - 7)
   * @return  True if the bit is set
   */
  bool check_bit(u8 bit) const;

  /**
   * @brief   Set or clear one bit
   * @param   bit Bit index (0 - 7)
   * @param   set True to set, false to clear
   */
  void set_bit_to(u8 bit, bool set);

  /** @brief  Add 1, wrapping at 0xFF */
  void increment();
  /** @brief  Subtract 1, wrapping at 0x00 */
  void decrement();

  /** @brief  Compare the value to a byte */
  bool operator==(u8 other) const;

 private:
  u8 val = 0x0U; /**< Stored value */
};

/**
 * @class   Register16
 * @brief   16-bit register (SP, PC) with bit helpers
 */
class Register16 {
 public:
  /** @brief  Construct a register holding 0 */
  Register16() = default;

  /** @brief  Read the value */
  u16 get() const;
  /** @brief  Overwrite the value */
  void set(u16 new_value);

  /** @brief  Clear the value to 0 */
  void reset();

  /**
   * @brief   Test one bit
   * @param   bit Bit index (0 - 15)
   * @return  True if the bit is set
   */
  bool check_bit(u8 bit) const;

  /**
   * @brief   Set or clear one bit
   * @param   bit Bit index (0 - 15)
   * @param   set True to set, false to clear
   */
  void set_bit_to(u8 bit, bool set);

  /** @brief  Add 1, wrapping at 0xFFFF */
  void increment();
  /** @brief  Subtract 1, wrapping at 0x0000 */
  void decrement();

  /** @brief  Compare the value to a word */
  bool operator==(u16 other) const;

 private:
  u16 val = 0x0U; /**< Stored value */
};

/**
 * @class   RegisterPair
 * @brief   Two Register8s viewed as one 16-bit register (AF, BC, DE, HL)
 * @details Holds references to its halves, so copying a pair is fine
 */
class RegisterPair {
 public:
  /**
   * @brief   Bind a pair to its two halves
   * @param   high Register holding bits 15 - 8
   * @param   low Register holding bits 7 - 0
   */
  RegisterPair(Register8 &high, Register8 &low);

  /** @brief  Read high and low as one word */
  u16 get() const;

  /** @brief  Write both halves from one word */
  void set(u16 word);

  /** @brief  Add 1 to the word, wrapping at 0xFFFF */
  void increment();
  /** @brief  Subtract 1 from the word, wrapping at 0x0000 */
  void decrement();

  /** @brief  Get the high half */
  Register8 &get_hi_ref();
  /** @brief  Get the low half */
  Register8 &get_lo_ref();

 private:
  Register8 &high_ref; /**< Bits 15 - 8 */
  Register8 &low_ref;  /**< Bits 7 - 0 */
};

/** @} */
