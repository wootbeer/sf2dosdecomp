cmake_minimum_required(VERSION 3.16)
project(sf2dosdecomp C)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_C_STANDARD 11)
set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON)

find_package(Python3 REQUIRED COMPONENTS Interpreter)
find_package(SDL2 REQUIRED)

# the table of the game's routines, from the markers in game/*.c and game/regs/*.c
file(GLOB GAME CONFIGURE_DEPENDS game/*.c game/regs/*.c)
list(REMOVE_ITEM GAME ${CMAKE_SOURCE_DIR}/game/lifted.c)
file(GLOB ENGINE CONFIGURE_DEPENDS engine/*.c)
add_custom_command(OUTPUT ${CMAKE_SOURCE_DIR}/game/lifted.c
  COMMAND Python3::Interpreter ${CMAKE_SOURCE_DIR}/tools/gen_lifted.py
  DEPENDS ${GAME} tools/gen_lifted.py)

add_executable(sf2 WIN32 port/main.c port/audio.c port/opl.c ${ENGINE} ${GAME} game/lifted.c)
if(TARGET SDL2::SDL2main)
  target_link_libraries(sf2 PRIVATE SDL2::SDL2main)
endif()
if(TARGET SDL2::SDL2-static AND SF2_STATIC)
  target_link_libraries(sf2 PRIVATE SDL2::SDL2-static)
else()
  target_link_libraries(sf2 PRIVATE SDL2::SDL2)
endif()
if(NOT WIN32)
  target_link_libraries(sf2 PRIVATE m)
endif()
