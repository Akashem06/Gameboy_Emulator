# @file   mingw-w64.cmake
#
#  @brief  Toolchain for cross-compiling the Windows exe from Linux/WSL with mingw-w64
#
#  @date   2026-12-07
#  @author Aryan Kashem
#
#  @details cmake -B build-win -DCMAKE_TOOLCHAIN_FILE=cmake/mingw-w64.cmake
#           Expects SDL2 from tools/fetch_sdl2_mingw.sh in deps/ (override with -DSDL2_MINGW_ROOT=...)

set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

set(MINGW_TRIPLE x86_64-w64-mingw32)
set(CMAKE_C_COMPILER ${MINGW_TRIPLE}-gcc)
set(CMAKE_CXX_COMPILER ${MINGW_TRIPLE}-g++)
set(CMAKE_RC_COMPILER ${MINGW_TRIPLE}-windres)

if(NOT SDL2_MINGW_ROOT)
  set(SDL2_MINGW_ROOT "${CMAKE_CURRENT_LIST_DIR}/../deps/SDL2/${MINGW_TRIPLE}")
endif()

set(CMAKE_FIND_ROOT_PATH /usr/${MINGW_TRIPLE} ${SDL2_MINGW_ROOT})
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
