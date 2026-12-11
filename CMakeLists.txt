# @file   CMakeLists.txt
#
#  @brief  Build gb_core, the SDL2 desktop frontend, the web build and the blargg tests
#
#  @date   2024-11-24
#  @author Aryan Kashem

cmake_minimum_required(VERSION 3.21)
project(GameboyEmulator VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

option(GB_DEBUGGER "Build the register debugger window (needs SDL2_ttf)" OFF)

set(WARNINGS -Wall -Wextra -Wpedantic)

################################ Core (no SDL, no platform code) ################################
set(CORE_DIRS audio cartridge cpu lib mem peripheral utils video)

foreach(DIR ${CORE_DIRS})
  file(GLOB DIR_SOURCES "${PROJECT_SOURCE_DIR}/${DIR}/*.cpp")
  list(APPEND CORE_SOURCES ${DIR_SOURCES})
  list(APPEND CORE_INCLUDES "${PROJECT_SOURCE_DIR}/${DIR}")
endforeach()

add_library(gb_core STATIC ${CORE_SOURCES})
target_include_directories(gb_core PUBLIC ${CORE_INCLUDES})
target_compile_options(gb_core PRIVATE ${WARNINGS})

if(EMSCRIPTEN)
  include(web/web.cmake)
  return()
endif()

################################### Desktop (SDL2) frontend ####################################
find_package(SDL2 REQUIRED CONFIG)

# Dear ImGui draws the menu bar, it ships no CMake build so its sources are listed here
include(FetchContent)
FetchContent_Declare(imgui
  GIT_REPOSITORY https://github.com/ocornut/imgui.git
  GIT_TAG v1.93.1
  GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(imgui)
add_library(imgui STATIC
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl2.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_sdlrenderer2.cpp
)
target_include_directories(imgui PUBLIC ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends)
target_link_libraries(imgui PUBLIC SDL2::SDL2)

add_executable(gameboy_emulator
  desktop/main.cpp
  desktop/desktop_app.cpp
  desktop/desktop_console.cpp
  desktop/desktop_files.cpp
  desktop/link_session.cpp
  desktop/menu_bar.cpp
  desktop/net_link.cpp
  desktop/sdl_ui.cpp
  desktop/settings.cpp
  desktop/tcp_socket.cpp
)
target_include_directories(gameboy_emulator PRIVATE desktop)
target_compile_options(gameboy_emulator PRIVATE ${WARNINGS})

if(WIN32 AND TARGET SDL2::SDL2main)
  target_link_libraries(gameboy_emulator PRIVATE SDL2::SDL2main)
endif()
target_link_libraries(gameboy_emulator PRIVATE gb_core imgui SDL2::SDL2)

if(GB_DEBUGGER)
  find_package(SDL2_ttf REQUIRED CONFIG)
  target_sources(gameboy_emulator PRIVATE desktop/sdl_ui_debugger.cpp)
  target_compile_definitions(gameboy_emulator PRIVATE GB_DEBUGGER)
  target_link_libraries(gameboy_emulator PRIVATE SDL2_ttf::SDL2_ttf)
  add_custom_command(TARGET gameboy_emulator POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different "${PROJECT_SOURCE_DIR}/desktop/RobotoMono[200].ttf" $<TARGET_FILE_DIR:gameboy_emulator>
  )
endif()

if(WIN32)
  # GUI app (no console window), C++ runtime linked in, SDL2.dll copied next to the exe
  set_target_properties(gameboy_emulator PROPERTIES WIN32_EXECUTABLE TRUE OUTPUT_NAME Gameboy)
  target_link_options(gameboy_emulator PRIVATE -static-libgcc -static-libstdc++)
  # Win7 API floor, SDL.h otherwise drops it to Server 2003 and hides the condvars <mutex> needs
  target_compile_definitions(gameboy_emulator PRIVATE _WIN32_WINNT=0x0601)
  target_link_libraries(gameboy_emulator PRIVATE ws2_32)
  # Icon, version details and an asInvoker manifest, and no debug symbols in the shipped exe
  enable_language(RC)
  target_sources(gameboy_emulator PRIVATE packaging/gameboy.rc)
  set_source_files_properties(packaging/gameboy.rc PROPERTIES
    COMPILE_DEFINITIONS "GB_VERSION_MAJOR=${PROJECT_VERSION_MAJOR};GB_VERSION_MINOR=${PROJECT_VERSION_MINOR}")
  target_link_options(gameboy_emulator PRIVATE -s)
  add_custom_command(TARGET gameboy_emulator POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_RUNTIME_DLLS:gameboy_emulator> $<TARGET_FILE_DIR:gameboy_emulator>
    COMMAND_EXPAND_LISTS
  )
endif()

install(TARGETS gameboy_emulator
    RUNTIME DESTINATION bin
)

# Headless runner with scripted input and PNG screenshots, see tools/game_run.cpp
find_package(ZLIB QUIET)
if(ZLIB_FOUND)
  add_executable(game_run tools/game_run.cpp)
  target_link_libraries(game_run PRIVATE gb_core ZLIB::ZLIB)
endif()

# Save state replay check, see tools/state_check.cpp
add_executable(state_check tools/state_check.cpp)
target_link_libraries(state_check PRIVATE gb_core)

# Link cable checks, in one process and over TCP, see tools/link_check.cpp and tools/net_link_check.cpp
add_executable(link_check tools/link_check.cpp)
target_link_libraries(link_check PRIVATE gb_core)
add_executable(net_link_check tools/net_link_check.cpp desktop/link_session.cpp desktop/net_link.cpp desktop/tcp_socket.cpp)
target_include_directories(net_link_check PRIVATE desktop)
target_compile_options(net_link_check PRIVATE ${WARNINGS})
target_link_libraries(net_link_check PRIVATE gb_core)
if(WIN32)
  target_compile_definitions(net_link_check PRIVATE _WIN32_WINNT=0x0601)
  target_link_libraries(net_link_check PRIVATE ws2_32)
endif()

############################### Custom targets ###############################
# Only the project's own sources, by absolute path, so it is safe from any build directory
set(FORMAT_GLOBS "")
foreach(DIR ${CORE_DIRS} desktop tools web)
  list(APPEND FORMAT_GLOBS "${PROJECT_SOURCE_DIR}/${DIR}/*.cpp" "${PROJECT_SOURCE_DIR}/${DIR}/*.hpp")
endforeach()
file(GLOB FORMAT_SOURCES CONFIGURE_DEPENDS ${FORMAT_GLOBS})

add_custom_target(format
    COMMAND clang-format -i -style=file ${FORMAT_SOURCES}
    COMMENT "Formatting source files..."
)

# "How it works" site, writes doxygen/figures/site and doxygen/html in the source tree, see doxygen/Doxyfile
find_package(Doxygen QUIET)
find_package(Python3 QUIET COMPONENTS Interpreter)
if(DOXYGEN_FOUND AND Python3_FOUND)
  add_custom_target(docs
      COMMAND Python3::Interpreter doxygen/figures/render_figures.py
      COMMAND Doxygen::doxygen doxygen/Doxyfile
      WORKING_DIRECTORY ${PROJECT_SOURCE_DIR}
      COMMENT "Building the documentation site into doxygen/html..."
  )
endif()

################################## Testing ###################################
if(CMAKE_CROSSCOMPILING)
  return()
endif()

enable_testing()

set(BLARGG_TEST_ROM_DIR "${CMAKE_SOURCE_DIR}/ROM/blargg_tests")
file(GLOB BLARGG_TEST_ROMS "${BLARGG_TEST_ROM_DIR}/*.gb")

foreach(TEST_ROM ${BLARGG_TEST_ROMS})
    get_filename_component(TEST_NAME "${TEST_ROM}" NAME_WE)

    add_test(
        NAME "blargg_${TEST_NAME}"
        COMMAND gameboy_emulator
                "${TEST_ROM}"
                --headless
                --print-serial-output
                --exit-on-infinite-jr
    )

    set_tests_properties(blargg_${TEST_NAME} PROPERTIES
        PASS_REGULAR_EXPRESSION "Passed"
        FAIL_REGULAR_EXPRESSION "Failed"
        TIMEOUT 120
    )
endforeach()

# A loaded save state must replay frame for frame, on a game with sound and on a CPU test
foreach(STATE_ROM "${CMAKE_SOURCE_DIR}/web/roms/libbet.gb" "${BLARGG_TEST_ROM_DIR}/02-interrupts.gb")
    get_filename_component(STATE_NAME "${STATE_ROM}" NAME_WE)
    add_test(NAME "state_${STATE_NAME}" COMMAND state_check "${STATE_ROM}")
    set_tests_properties("state_${STATE_NAME}" PROPERTIES PASS_REGULAR_EXPRESSION "Passed" TIMEOUT 120)
endforeach()

add_test(NAME link_cable COMMAND link_check "${CMAKE_SOURCE_DIR}/web/roms/libbet.gb")
add_test(NAME net_link_cable COMMAND net_link_check "${CMAKE_SOURCE_DIR}/web/roms/libbet.gb")
set_tests_properties(link_cable PROPERTIES PASS_REGULAR_EXPRESSION "Passed" TIMEOUT 60)
