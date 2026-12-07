#pragma once

/************************************************************************************************
 * @file   log.hpp
 *
 * @brief  Header file for the logger
 *
 * @date   2025-06-01
 * @author Aryan Kashem
 ************************************************************************************************/

/* Standard library Headers */
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <mutex>
#include <string>
#include <vector>

/* Inter-component Headers */

/* Intra-component Headers */

/**
 * @defgroup Logger
 * @brief    Levelled, coloured logging to stdout / stderr
 * @{
 */

/** @brief  Log severity, messages below the logger's level are dropped */
enum class LogLevel {
  TRACE, /**< Per instruction detail, very slow */
  DEBUG, /**< Developer detail */
  INFO,  /**< Normal progress */
  WARN,  /**< Unexpected but recoverable */
  ERROR, /**< Operation failed */
  FATAL, /**< Emulator can't continue */
  NONE,  /**< Log nothing */
};

#ifndef LOG_LEVEL
#define LOG_LEVEL LogLevel::TRACE /**< Starting log level, override at compile time */
#endif

/**
 * @class   Logger
 * @brief   Thread safe printf style logger
 * @details One process wide instance, reached through global_logger and the log_* macros, which add the
 *          file and line. ERROR and FATAL go to stderr, the rest to stdout
 */
class Logger {
 private:
  const char *COLOR_TRACE = "\033[1;30m";   /**< Dark grey */
  const char *COLOR_DEBUG = "\033[0;37m";   /**< Light grey */
  const char *COLOR_INFO = "\033[0;34m";    /**< Blue */
  const char *COLOR_WARNING = "\033[0;33m"; /**< Yellow */
  const char *COLOR_ERROR = "\033[0;31m";   /**< Red */
  const char *COLOR_FATAL = "\033[1;31m";   /**< Bold red */
  const char *COLOR_RESET = "\033[0m";      /**< Default colour */

  LogLevel current_level = LOG_LEVEL; /**< Lowest level that gets printed */
  std::mutex log_mutex;               /**< Keeps lines from interleaving */

  const char *short_file_name(const char *file);
  std::string format_string(const char *fmt, va_list args);
  const char *level_to_color(LogLevel level);
  std::string level_to_string(LogLevel level);

 public:
  /**
   * @brief   Get the process wide logger
   * @return  Logger instance
   */
  static Logger &instance();

  /**
   * @brief   Set the lowest level that gets printed
   * @param   level New minimum level, NONE silences everything
   */
  void set_log_level(LogLevel level);

  /**
   * @brief   Print a formatted message if level is at or above the current level
   * @param   level Message severity
   * @param   file Source file, trimmed to its base name
   * @param   line Source line
   * @param   fmt printf style format string
   */
  void log(LogLevel level, const char *file, int line, const char *fmt, ...);
};

/** @brief  Process wide logger used by the log_* macros */
extern Logger &global_logger;

/** @brief  Log at TRACE */
#define log_trace(...) global_logger.log(LogLevel::TRACE, __FILE__, __LINE__, __VA_ARGS__)
/** @brief  Log at DEBUG */
#define log_debug(...) global_logger.log(LogLevel::DEBUG, __FILE__, __LINE__, __VA_ARGS__)
/** @brief  Log at INFO */
#define log_info(...) global_logger.log(LogLevel::INFO, __FILE__, __LINE__, __VA_ARGS__)
/** @brief  Log at WARN */
#define log_warn(...) global_logger.log(LogLevel::WARN, __FILE__, __LINE__, __VA_ARGS__)
/** @brief  Log at ERROR */
#define log_error(...) global_logger.log(LogLevel::ERROR, __FILE__, __LINE__, __VA_ARGS__)
/** @brief  Log at FATAL */
#define log_fatal(...) global_logger.log(LogLevel::FATAL, __FILE__, __LINE__, __VA_ARGS__)

/** @} */
