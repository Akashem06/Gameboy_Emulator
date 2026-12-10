#pragma once

/************************************************************************************************
 * @file   state_io.hpp
 *
 * @brief  Header file for the save state reader / writer
 *
 * @date   2026-12-10
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <array>
#include <cstddef>
#include <cstring>
#include <type_traits>
#include <vector>

/* Inter-component Headers */

/* Intra-component Headers */
#include "common.hpp"
#include "register.hpp"

/**
 * @defgroup StateIo
 * @brief    One pass that either saves fields into a buffer or loads them back
 * @{
 */

/**
 * @class   StateIo
 * @brief   Saves or loads fields in the order they are listed
 * @details Each component has one serialize(StateIo &) that lists its fields, so saving and loading can't
 *          drift apart. Loading never reads past the end, a short or mismatched buffer just sets failed()
 */
class StateIo {
 public:
  /**
   * @brief   Construct a saver
   * @param   out Buffer fields are appended to
   */
  explicit StateIo(std::vector<u8> &out);

  /**
   * @brief   Construct a loader
   * @param   data Saved bytes
   * @param   size Byte count
   */
  StateIo(const u8 *data, std::size_t size);

  /** @brief  True when loading */
  bool loading() const {
    return in != nullptr;
  }

  /** @brief  True once a load ran out of bytes or hit a size mismatch */
  bool failed() const {
    return fail;
  }

  /** @brief  True when a load used every byte */
  bool at_end() const {
    return position == in_size;
  }

  /**
   * @brief   Save or load any number of fields
   * @param   values Integers, floats, bools, enums, registers, byte arrays or byte vectors
   */
  template <typename... T>
  void fields(T &...values) {
    (field(values), ...);
  }

  /**
   * @brief   Save or load a block of bytes
   * @param   data Bytes
   * @param   size Byte count
   */
  void bytes(u8 *data, std::size_t size);

 private:
  template <typename T>
  void field(T &value) {
    static_assert(std::is_arithmetic_v<T> || std::is_enum_v<T>, "unsupported state field");
    u8 raw[sizeof(T)];
    if (!loading()) {
      std::memcpy(raw, &value, sizeof(T));
    }
    bytes(raw, sizeof(T));
    if (loading() && !fail) {
      std::memcpy(&value, raw, sizeof(T));
    }
  }

  template <std::size_t N>
  void field(std::array<u8, N> &values) {
    bytes(values.data(), N);
  }

  template <std::size_t N>
  void field(bool (&values)[N]) {
    for (bool &value : values) {
      field(value);
    }
  }

  void field(std::vector<u8> &values);
  void field(Register8 &reg);
  void field(Register16 &reg);

  std::vector<u8> *out = nullptr; /**< Save target */
  const u8 *in = nullptr;         /**< Load source */
  std::size_t in_size = 0U;       /**< Load source length */
  std::size_t position = 0U;      /**< Next byte to load */
  bool fail = false;              /**< Load ran short or a size didn't match */
};

/** @} */
