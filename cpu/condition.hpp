#pragma once

/************************************************************************************************
 * @file   condition.hpp
 *
 * @brief  Branch conditions used by JP, JR, CALL and RET
 *
 * @date   2025-06-01
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */

/* Inter-component Headers */

/* Intra-component Headers */

/**
 * @defgroup Condition
 * @brief    Branch conditions used by JP, JR, CALL and RET
 * @{
 */

/** @brief  Flag test a conditional instruction branches on */
enum class Condition {
  NZ, /**< Zero flag clear */
  Z,  /**< Zero flag set */
  NC, /**< Carry flag clear */
  C,  /**< Carry flag set */
};

/** @} */
