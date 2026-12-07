/************************************************************************************************
 * @file   files.cpp
 *
 * @brief  Binary file reading
 *
 * @date   2024-11-24
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <fstream>
#include <stdexcept>

/* Inter-component Headers */

/* Intra-component Headers */
#include "files.hpp"

void File::read_file(const std::string &filename, std::vector<u8> &data) {
  std::ifstream file(filename, std::ios::binary);

  if (!file) {
    throw std::runtime_error("Could not open file: " + filename);
  }

  file.seekg(0, std::ios::end);
  std::streampos fileSize = file.tellg();

  file.seekg(0, std::ios::beg);

  data.resize(fileSize);
  file.read(reinterpret_cast<char *>(data.data()), fileSize);

  if (!file) {
    throw std::runtime_error("Error reading file: " + filename);
  }

  file.close();
}
