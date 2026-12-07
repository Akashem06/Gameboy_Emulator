#pragma once

/************************************************************************************************
 * @file   rst.hpp
 *
 * @brief  RST instruction jump vectors
 *
 * @date   2025-06-01
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */
#include "common.hpp"

/* Intra-component Headers */

/**
 * @defgroup Rst
 * @brief    RST jump vectors, single byte calls to fixed addresses
 * @{
 */

namespace rst {

/** @brief  Target address of each RST instruction */
enum class vector : u16 {
  rst_0x00 = 0x00U, /**< RST 00H (0xC7) */
  rst_0x08 = 0x08U, /**< RST 08H (0xCF) */
  rst_0x10 = 0x10U, /**< RST 10H (0xD7) */
  rst_0x18 = 0x18U, /**< RST 18H (0xDF) */
  rst_0x20 = 0x20U, /**< RST 20H (0xE7) */
  rst_0x28 = 0x28U, /**< RST 28H (0xEF) */
  rst_0x30 = 0x30U, /**< RST 30H (0xF7) */
  rst_0x38 = 0x38U, /**< RST 38H (0xFF) */
};

}  // namespace rst

/** @} */
