# @file   web.cmake
#
#  @brief  Build gb_core + web_api.cpp into gameboy.js / gameboy.wasm with Emscripten, plus the static site
#
#  @date   2026-12-07
#  @author Aryan Kashem
#
#  @details Included from the top-level CMakeLists.txt when EMSCRIPTEN is set
#           emcmake cmake -B build-web && cmake --build build-web, then serve build-web/site/

set(WEB_SITE_DIR "${CMAKE_BINARY_DIR}/site")

add_executable(gameboy_web web/web_api.cpp)
target_link_libraries(gameboy_web PRIVATE gb_core)
target_compile_options(gameboy_web PRIVATE ${WARNINGS})
set_target_properties(gameboy_web PROPERTIES
  OUTPUT_NAME gameboy
  SUFFIX .js
  RUNTIME_OUTPUT_DIRECTORY "${WEB_SITE_DIR}"
)

# gb_* functions are exported by EMSCRIPTEN_KEEPALIVE, JS also needs malloc/free and the heap view
target_link_options(gameboy_web PRIVATE
  -sMODULARIZE=1
  -sEXPORT_ES6=1
  -sEXPORT_NAME=createGameboy
  -sENVIRONMENT=web
  -sALLOW_MEMORY_GROWTH=1
  -sFILESYSTEM=0
  -sEXPORTED_FUNCTIONS=_malloc,_free
  -sEXPORTED_RUNTIME_METHODS=HEAPU8,UTF8ToString
)

# Always runs, so edits to the page or roms/ land in site/ without a relink
add_custom_target(web_site ALL
  COMMAND ${CMAKE_COMMAND} -E make_directory "${WEB_SITE_DIR}"
  COMMAND ${CMAKE_COMMAND} -E copy_if_different index.html app.js audio.js debug.js nav.js style.css tokens.css "${WEB_SITE_DIR}"
  COMMAND ${CMAKE_COMMAND} -E copy_directory roms "${WEB_SITE_DIR}/roms"
  WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}/web"
  COMMENT "Copying web page into site/"
)
