cmake_minimum_required(VERSION 3.22)
project(WolfCoreEngine C CXX)

# Passed in by Gradle (see app/build.gradle / the GitHub workflow)
set(RTCWCOOP_DIR "" CACHE PATH "rtcwcoop source tree")
set(IORTCW_DIR   "" CACHE PATH "iortcw source tree (optional: single player + multiplayer engines)")
set(SDL2_SRC     "" CACHE PATH "SDL2 source tree (release-2.30.x)")
set(OPENAL_SRC   "" CACHE PATH "OpenAL Soft source tree (1.23.x)")
if(NOT RTCWCOOP_DIR OR NOT SDL2_SRC)
  message(FATAL_ERROR "Set -DRTCWCOOP_DIR and -DSDL2_SRC")
endif()

set(COOP_DIR "${RTCWCOOP_DIR}")
include(${CMAKE_CURRENT_SOURCE_DIR}/sources_coop.cmake)
if(IORTCW_DIR)
  set(SP_DIR "${IORTCW_DIR}/SP")
  set(MP_DIR "${IORTCW_DIR}/MP")
  include(${CMAKE_CURRENT_SOURCE_DIR}/sources_sp.cmake)
  include(${CMAKE_CURRENT_SOURCE_DIR}/sources_mp.cmake)
endif()

# ---- SDL2 (built from source, shared) -------------------------------------
set(SDL_SHARED ON  CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST   OFF CACHE BOOL "" FORCE)
add_subdirectory(${SDL2_SRC} ${CMAKE_BINARY_DIR}/sdl2)

# ---- OpenAL Soft (open source, LGPL; loaded by the engine with dlopen) -----
if(OPENAL_SRC)
  set(LIBTYPE SHARED CACHE STRING "" FORCE)
  set(ALSOFT_UTILS OFF CACHE BOOL "" FORCE)
  set(ALSOFT_EXAMPLES OFF CACHE BOOL "" FORCE)
  set(ALSOFT_TESTS OFF CACHE BOOL "" FORCE)
  set(ALSOFT_INSTALL OFF CACHE BOOL "" FORCE)
  set(ALSOFT_INSTALL_CONFIG OFF CACHE BOOL "" FORCE)
  set(ALSOFT_BACKEND_OPENSL ON CACHE BOOL "" FORCE)
  set(ALSOFT_BACKEND_OBOE OFF CACHE BOOL "" FORCE)
  set(ALSOFT_REQUIRE_OPENSL ON CACHE BOOL "" FORCE)
  add_subdirectory(${OPENAL_SRC} ${CMAKE_BINARY_DIR}/openal)
  set_target_properties(OpenAL PROPERTIES VERSION "" SOVERSION "" OUTPUT_NAME openal)
endif()

# Old id-tech C code: be lenient with modern clang defaults.
set(LEGACY_C_FLAGS
  -std=gnu99 -fcommon -fno-strict-aliasing -ffast-math -O2 -w
  -Wno-error -Wno-implicit-function-declaration -Wno-int-conversion
  -Wno-incompatible-pointer-types -Wno-incompatible-function-pointer-types)

# ---- engines: libmain.so (co-op), libmain_sp.so, libmain_mp.so -------------
# SDLActivity loads one of them (MainActivity.getLibraries); SDL2 and OpenAL are shared.
function(add_engine target pfx)
  add_library(${target} SHARED ${${pfx}_ENGINE_SOURCES} android_glue.c)
  target_compile_definitions(${target} PRIVATE ${${pfx}_ENGINE_DEFS})
  target_include_directories(${target} PRIVATE ${SDL2_SRC}/include ${${pfx}_ENGINE_INCS})
  target_compile_options(${target} PRIVATE $<$<COMPILE_LANGUAGE:C>:${LEGACY_C_FLAGS}>
                                       $<$<COMPILE_LANGUAGE:CXX>:-fno-strict-aliasing -ffast-math -O2 -w -fpermissive>)
  target_link_libraries(${target} SDL2 GLESv1_CM log dl m android)
  if(OPENAL_SRC)
    add_dependencies(${target} OpenAL)
  endif()
endfunction()

# ---- game modules (loaded with dlopen at runtime) --------------------------
function(add_game_module target out_name pfx grp)
  add_library(${target} SHARED ${${pfx}_${grp}_SOURCES})
  set_target_properties(${target} PROPERTIES OUTPUT_NAME ${out_name})
  target_compile_definitions(${target} PRIVATE ${${pfx}_${grp}_DEFS})
  target_include_directories(${target} PRIVATE ${${pfx}_${grp}_INCS})
  target_compile_options(${target} PRIVATE ${LEGACY_C_FLAGS})
  target_link_options(${target} PRIVATE -Wl,-Bsymbolic)
  target_link_libraries(${target} m log)
endfunction()

add_engine(main COOP)
add_game_module(cgame_coop  cgame_coop  COOP CGAME)
add_game_module(qagame_coop qagame_coop COOP GAME)
add_game_module(ui_coop     ui_coop     COOP UI)

if(IORTCW_DIR)
  add_engine(main_sp SP)
  add_game_module(cgame_sp  cgame_sp  SP CGAME)
  add_game_module(qagame_sp qagame_sp SP GAME)
  add_game_module(ui_sp     ui_sp     SP UI)
  add_engine(main_mp MP)
  add_game_module(cgame_mp  cgame_mp  MP CGAME)
  add_game_module(qagame_mp qagame_mp MP GAME)
  add_game_module(ui_mp     ui_mp     MP UI)
endif()
