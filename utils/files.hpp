#pragma once

/************************************************************************************************
 * @file   files.hpp
 *
 * @brief  Header file for binary file reading
 *
 * @date   2024-11-24
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <string>
#include <vector>

/* Inter-component Headers */

/* Intra-component Headers */
#include "common.hpp"

/**
 * @defgroup File
 * @brief    Binary file reading
 * @{
 */

namespace File {

/**
 * @brief   Read a whole file into a byte vector
 * @param   filename Path to read
 * @param   data Filled with the file contents, resized to fit
 * @throws  std::runtime_error if the file can't be opened or read
 */
void read_file(const std::string &filename, std::vector<u8> &data);

}  // namespace File

/** @} */
