cmake_minimum_required(VERSION 3.16)
project(sf2dosdecomp C CXX ASM)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_C_STANDARD 11)
if(NOT ANDROID)                         # there CMake would ask for a linker the NDK does not have
  set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON)
endif()

find_package(Python3 REQUIRED COMPONENTS Interpreter)
if(ANDROID)
  # android/app/build.gradle gives SDL's source
  set(SDL_STATIC OFF CACHE BOOL "" FORCE)
  set(SDL_TEST OFF CACHE BOOL "" FORCE)
  add_subdirectory(${SF2_SDL} SDL2 EXCLUDE_FROM_ALL)
else()
  find_package(SDL2 REQUIRED)
endif()

# the table of the game's routines, from the markers in game/*.c and game/regs/*.c
file(GLOB GAME CONFIGURE_DEPENDS game/*.c game/regs/*.c)
list(REMOVE_ITEM GAME ${CMAKE_SOURCE_DIR}/game/lifted.c)
file(GLOB PORT CONFIGURE_DEPENDS port/*.c port/*.S)
file(GLOB ENGINE CONFIGURE_DEPENDS engine/*.c)
add_custom_command(OUTPUT ${CMAKE_SOURCE_DIR}/game/lifted.c
  COMMAND Python3::Interpreter ${CMAKE_SOURCE_DIR}/tools/gen_lifted.py
  DEPENDS ${GAME} tools/gen_lifted.py)
file(GLOB HEADERS CONFIGURE_DEPENDS game/*.h engine/*.h)
add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/version.h
  COMMAND Python3::Interpreter ${CMAKE_SOURCE_DIR}/tools/gen_version.py ${CMAKE_BINARY_DIR}/version.h
  DEPENDS ${GAME} ${ENGINE} ${HEADERS} port/main.c port/input.c port/online.c port/moment.c port/net.c port/net.h tools/gen_version.py)
include_directories(${CMAKE_BINARY_DIR})

# an exact MT-32, from Munt
file(GLOB MT32 CONFIGURE_DEPENDS third_party/mt32emu/*.cpp third_party/mt32emu/*/*.cpp)
add_library(mt32emu STATIC ${MT32})
target_compile_definitions(mt32emu PRIVATE MT32EMU_FASTER_MATH=1)
target_include_directories(mt32emu PUBLIC third_party/mt32emu)

if(ANDROID)
  add_library(main SHARED ${CMAKE_BINARY_DIR}/version.h ${PORT} ${ENGINE} ${GAME} game/lifted.c)
  target_link_libraries(main PRIVATE mt32emu SDL2::SDL2 m)
  return()
endif()
if(WIN32)
  enable_language(RC)
  set(ICON icon/sf2.rc)
endif()
# not sf2: that is the original's name
add_executable(sf2dosdecomp WIN32 ${CMAKE_BINARY_DIR}/version.h ${PORT} ${ENGINE} ${GAME} game/lifted.c ${ICON})
if(TARGET SDL2::SDL2main)
  target_link_libraries(sf2dosdecomp PRIVATE SDL2::SDL2main)
endif()
if(TARGET SDL2::SDL2-static AND SF2_STATIC)
  target_link_libraries(sf2dosdecomp PRIVATE SDL2::SDL2-static)
else()
  target_link_libraries(sf2dosdecomp PRIVATE SDL2::SDL2)
endif()
target_link_libraries(sf2dosdecomp PRIVATE mt32emu)
if(NOT MSVC AND NOT APPLE)             # nothing more to install
  target_link_options(sf2dosdecomp PRIVATE -static-libgcc -static-libstdc++)
endif()
if(WIN32)
  target_link_libraries(sf2dosdecomp PRIVATE ws2_32)
else()
  target_link_libraries(sf2dosdecomp PRIVATE m)
endif()
