cmake_minimum_required(VERSION 3.10)
project(castleofdemon C CXX)

# Same shape as the Hydra Castle Labyrinth port: SF3500=ON builds for the
# handheld (no SDL); otherwise a PC build with no window.
option(SF3500 "Build for the Datafrog SF3500 handheld" OFF)

if(NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE Release)
endif()
# -O2 on purpose and stated here: never rely on the build type alone. NDEBUG
# matters: without it assert() puts the builder's source paths in the program.
set(CMAKE_C_FLAGS_RELEASE "-O2 -DNDEBUG")
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -DNDEBUG")
add_compile_options(-std=gnu99 -fno-strict-aliasing -Wall -Wno-unused-function -Wno-misleading-indentation)

set(COMMON src/phl_time.c src/gfx.c src/data.c src/zg.c src/vm.c src/engine.c src/collision.c src/message.c src/save.c
    src/particle.c src/trig.c src/level.c)
if(SF3500)
	add_definitions(-D_SF3500)
	set(PLATFORM src/sf3500/system.c src/sf3500/graphics.c src/sf3500/input.c
	    src/sf3500/audio.c src/sf3500/hwaudio.c src/sf3500/hwdisp.c src/sf3500/joykey.c)
else()
	set(PLATFORM src/host/platform.c)
endif()

add_executable(speedtest src/speedtest.c ${COMMON} ${PLATFORM})
target_include_directories(speedtest PRIVATE src)
target_link_libraries(speedtest pthread dl m)

add_executable(ratelab src/ratelab.c ${COMMON} ${PLATFORM})
target_include_directories(ratelab PRIVATE src)
target_link_libraries(ratelab pthread dl m)

add_executable(castleofdemon src/main.c src/sound.c src/menu.c ${COMMON} ${PLATFORM})
target_include_directories(castleofdemon PRIVATE src)
target_link_libraries(castleofdemon pthread dl m)
