cmake_minimum_required(VERSION 3.16)
project(HERO_MULTIWAY_JOIN C CXX)

# HERO itself: the SIB-tree index, the pairwise and the multi-way intersection, the four tasks and the
# Greedy reordering, as the programs preprocess, reorder and main.
# All programs end up in build/bin.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

add_subdirectory(src)

option(HERO_BUILD_BENCH "the comparison programs of the paper (bench/)" ON)
option(HERO_BUILD_ORDERING "the drivers of the reordering experiments (ordering/)" ON)

if(HERO_BUILD_BENCH)
  add_subdirectory(bench)
endif()
if(HERO_BUILD_ORDERING)
  add_subdirectory(ordering)
endif()
