#pragma once

/************************************************************************************************
 * @file   desktop_files.hpp
 *
 * @brief  Header file for the files the desktop app keeps next to a ROM
 *
 * @date   2026-12-10
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <string>
#include <vector>

/* Inter-component Headers */
#include "common.hpp"

/* Intra-component Headers */

/**
 * @defgroup DesktopFiles
 * @brief    Paths and whole-file reads and writes for saves and states
 * @{
 */

/**
 * @brief   Swap a ROM path's extension for a suffix, game.gb and ".slot1.state" give game.slot1.state
 * @param   rom_path ROM file path
 * @param   suffix Replacement for the extension, including its dot
 * @return  Path next to the ROM
 */
std::string rom_sibling_path(const std::string &rom_path, const std::string &suffix);

/**
 * @brief   Read a whole file
 * @param   path File to read
 * @param   out Receives the bytes
 * @return  False if it can't be opened
 */
bool read_whole_file(const std::string &path, std::vector<u8> &out);

/**
 * @brief   Write a whole file through a temp file and a rename, so a crash never leaves half a file
 * @param   path File to write
 * @param   data Bytes
 * @return  False if it couldn't be written
 */
bool write_whole_file(const std::string &path, const std::vector<u8> &data);

/**
 * @brief   Last change time of a file
 * @param   path File to check
 * @return  Unix time in seconds, 0 if the file doesn't exist
 */
i64 file_time(const std::string &path);

/**
 * @brief   Last change time as short local text, like "Dec 10 14:05"
 * @param   path File to check
 * @return  Empty if the file doesn't exist
 */
std::string file_time_text(const std::string &path);

/** @} */
