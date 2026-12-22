# rlc_add_pygame of the CMake package, whose preview draws a game without a
# display.
# RUN: rm -rf %t && split-file %s %t && %cmake_package %t/prefix
# RUN: cmake -G Ninja -S %t -B %t/build -Drlc_DIR=%t/prefix/share/rlc/cmake -DGAME=%S/tic_tac_toe_ui.rl -DGAME_DIRECTORY=%S/..
# RUN: ninja -C %t/build show-preview
# RUN: python -c "import sys; assert open(sys.argv[1], 'rb').read(4)[1:] == b'PNG'" %t/build/show.png
# a second run has nothing to build
# RUN: ninja -C %t/build -n show-files | FileCheck %s
# CHECK: no work to do
# REQUIRES: has_cmake, has_pygame
# UNSUPPORTED: interpret

#--- CMakeLists.txt
cmake_minimum_required(VERSION 3.21)
project(Game LANGUAGES NONE)
find_package(rlc REQUIRED)
rlc_add_pygame(show INPUT ${GAME} INCLUDES ${GAME_DIRECTORY})
