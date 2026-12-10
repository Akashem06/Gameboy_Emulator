/************************************************************************************************
 * @file   desktop_files.cpp
 *
 * @brief  Files the desktop app keeps next to a ROM
 *
 * @date   2026-12-10
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <sys/stat.h>

#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>

/* Inter-component Headers */
#include "log.hpp"

/* Intra-component Headers */
#include "desktop_files.hpp"

std::string rom_sibling_path(const std::string &rom_path, const std::string &suffix) {
  size_t dot = rom_path.find_last_of('.');
  size_t slash = rom_path.find_last_of("/\\");
  bool has_extension = dot != std::string::npos && (slash == std::string::npos || dot > slash);
  return (has_extension ? rom_path.substr(0U, dot) : rom_path) + suffix;
}

bool read_whole_file(const std::string &path, std::vector<u8> &out) {
  std::ifstream file(path, std::ios::binary);
  if (!file) {
    return false;
  }
  out.assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
  return true;
}

bool write_whole_file(const std::string &path, const std::vector<u8> &data) {
  std::string temp_path = path + ".tmp";
  {
    std::ofstream file(temp_path, std::ios::binary);
    file.write(reinterpret_cast<const char *>(data.data()), data.size());
    if (!file) {
      log_error("Failed to write %s\n", temp_path.c_str());
      return false;
    }
  }

  std::error_code error;
  std::filesystem::rename(temp_path, path, error);
  if (error) {
    log_error("Failed to replace %s: %s\n", path.c_str(), error.message().c_str());
    return false;
  }
  return true;
}

i64 file_time(const std::string &path) {
  struct stat info;
  return stat(path.c_str(), &info) == 0 ? static_cast<i64>(info.st_mtime) : 0;
}

std::string file_time_text(const std::string &path) {
  std::time_t time = static_cast<std::time_t>(file_time(path));
  if (time == 0) {
    return "";
  }

  char text[32];
  std::strftime(text, sizeof(text), "%b %d %H:%M", std::localtime(&time));
  return text;
}
