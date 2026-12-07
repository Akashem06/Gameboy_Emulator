#pragma once

/************************************************************************************************
 * @file   mem.h
 *
 * @brief  Address type and range helper
 *
 * @date   2025-06-01
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */
#include "common.hpp"

/* Intra-component Headers */

/**
 * @defgroup Mem
 * @brief    Address type and range helper
 * @{
 */

/** @brief  16-bit bus address */
using Address = u16;

/** @brief  True if address lies in [lower, upper], both inclusive */
#define MEMORY_IN_RANGE(address, lower, upper) ((address) >= (lower) && (address) <= (upper))

/** @} */
