# The comparison programs of the paper. Every method is called from the same task loop, so that the
# tasks and nothing else are what differs: HERO's own three intersection methods (Merge-Pipeline,
# SIB-Pipeline, SIB-MultiJoin), the bitmap pipelines that the programs of the QFilter repository run
# (Roaring, QFilter), PRISM, and the intersections over sorted arrays that need no index. One program
# per task:
#   compare_tc, compare_mc, compare_dm, compare_sm   the four tasks of the paper
#   compare_ot                                      the operator benchmark (Section VI-B)
#   profile_tasks                                   what the intersection calls of the tasks look like
# README.md describes them.
#
# What is not in this repository is looked up through cache variables:
#   PRISM_DIR   the sources of PRISM (third_party/PRISM.md); HERO_WITH_PRISM=OFF builds without them,
#               and the PRISM methods then stop with a message when they are asked for
# The rest is in third_party/ of this repository: the GraphSetIntersection checkout (QFilter with the
# CRoaring 0.2.37 that comes with it), the headers of fmt and SIMDe that PRISM needs, and the pairwise
# kernels of RapidsAtHKUST/SubgraphMatching.
set(HERO_DIR "${CMAKE_SOURCE_DIR}/src" CACHE PATH "the sources of HERO")
set(PRISM_DIR "${CMAKE_SOURCE_DIR}/third_party/PRISM" CACHE PATH "PRISM checkout")
set(GSI_DIR "${CMAKE_SOURCE_DIR}/third_party/GraphSetIntersection" CACHE PATH "GraphSetIntersection checkout")
set(SIMDE_DIR "${CMAKE_SOURCE_DIR}/third_party/simde" CACHE PATH "directory that contains simde/")
set(FMT_DIR "${CMAKE_SOURCE_DIR}/third_party/fmt/include" CACHE PATH "directory that contains fmt/")
option(HERO_WITH_PRISM "Build PRISM as a baseline (it needs its sources: third_party/PRISM.md)" ON)
option(HERO_STATIC_RUNTIME "Link the C++ runtime statically, for a compiler that is newer than the runtime of the system" OFF)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Threads REQUIRED)
find_package(OpenMP REQUIRED)

# HERO, with the flags of its own CMakeLists.txt (C++17, -O3 -march=native).
add_library(hero STATIC
  ${HERO_DIR}/graph.cpp
  ${HERO_DIR}/SIBTree.cpp
  ${HERO_DIR}/util.cpp)
target_include_directories(hero PUBLIC ${HERO_DIR})
set_target_properties(hero PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_compile_options(hero PRIVATE -O3 -march=native)

# PRISM, with the flags of its own CMakeLists.txt (C++23, -O3 -march=native
# -fno-tree-vectorize; Release adds -DNDEBUG, which turns off its validateTree asserts).
# Without PRISM (HERO_WITH_PRISM=OFF) the target is an empty interface library and src/prism_none.cpp
# stands in for src/prism_iface.cpp: the programs build and run every other method.
if(HERO_WITH_PRISM)
  if(NOT EXISTS "${PRISM_DIR}/prism/PRISM.h")
    message(FATAL_ERROR
      "PRISM was not found in \"${PRISM_DIR}\". Fetch it as third_party/PRISM.md says and pass "
      "-DPRISM_DIR=<its directory>, or configure with -DHERO_WITH_PRISM=OFF.")
  endif()
  add_library(prism STATIC
    ${PRISM_DIR}/prism/PRISM.cpp
    ${PRISM_DIR}/prism/PRISM64.cpp
    ${PRISM_DIR}/prism/PRISM128.cpp
    ${PRISM_DIR}/prism/infra/AVXMode.cpp
    ${PRISM_DIR}/prism/infra/BitSet.cpp
    ${PRISM_DIR}/prism/infra/CPUFeatures.cpp
    ${PRISM_DIR}/prism/infra/PerfEvent.cpp
    ${PRISM_DIR}/prism/infra/RuntimeException.cpp
    ${PRISM_DIR}/prism/infra/Setting.cpp)
  target_include_directories(prism PUBLIC ${PRISM_DIR} ${SIMDE_DIR} ${FMT_DIR})
  target_compile_definitions(prism PUBLIC FMT_HEADER_ONLY=1)
  target_compile_options(prism PRIVATE -O3 -march=native -fno-tree-vectorize)
  set_target_properties(prism PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON)
  target_link_libraries(prism PUBLIC Threads::Threads)
  set(PRISM_IFACE src/prism_iface.cpp)
else()
  add_library(prism INTERFACE)
  set(PRISM_IFACE src/prism_none.cpp)
endif()

# CRoaring as GraphSetIntersection/src/Makefile builds it: the amalgamated .c file
# compiled by the C++ compiler, -O3 and the machine's own SIMD instructions.
add_library(croaring STATIC ${GSI_DIR}/src/roaring/roaring.c)
set_source_files_properties(${GSI_DIR}/src/roaring/roaring.c PROPERTIES LANGUAGE CXX)
target_compile_options(croaring PRIVATE -O3 -march=native)
set_target_properties(croaring PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)

# QFilter's kernels over sorted arrays and over (base, state) pairs, and the set
# operations over the bit-packed form that its triangle counting and maximal clique
# enumeration use; the flags of the same Makefile.
add_library(qfilter STATIC
  ${GSI_DIR}/src/intersection_algos.cpp
  ${GSI_DIR}/src/set_operation.cpp
  ${GSI_DIR}/src/util.cpp)
target_include_directories(qfilter PUBLIC ${GSI_DIR}/src)
target_compile_options(qfilter PRIVATE -O3 -march=native -Wno-unused-result -Wno-narrowing)
set_target_properties(qfilter PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)

# The bitmap baselines behind plain types (Roaring, QFilter), and the maximal clique
# enumeration written once for the operators of both sides (task MC).
add_library(bitmaps STATIC src/bitmap_iface.cpp)
target_include_directories(bitmaps PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(bitmaps PUBLIC croaring qfilter)

# The four tasks as the programs of the authors' baseline run them: classes of
# GraphSetIntersection/src, compiled unmodified, behind the plain interfaces of gsi_dm.hpp,
# gsi_tc_mc.hpp and gsi_sm.hpp. They are the paper's Roaring-Pipeline and QFilter-Pipeline in
# the dominance graph construction (bitpack_dominance_graph.cpp, roaring_dominance_graph.cpp)
# and in subgraph matching (bitpack_subgraph_match.cpp, roaring_subgraph_match.cpp), and its
# Roaring and QFilter in triangle counting (bitpack_triangle_count.cpp,
# roaring_triangle_count.cpp) and in maximal clique enumeration (bitpack_maximal_clique.cpp,
# roaring_maximal_clique.cpp).
add_library(gsi_tasks STATIC
  ${GSI_DIR}/src/bitpack_dominance_graph.cpp
  ${GSI_DIR}/src/roaring_dominance_graph.cpp
  ${GSI_DIR}/src/bitpack_triangle_count.cpp
  ${GSI_DIR}/src/roaring_triangle_count.cpp
  ${GSI_DIR}/src/bitpack_maximal_clique.cpp
  ${GSI_DIR}/src/roaring_maximal_clique.cpp
  ${GSI_DIR}/src/org_subgraph_match.cpp
  ${GSI_DIR}/src/bitpack_subgraph_match.cpp
  ${GSI_DIR}/src/roaring_subgraph_match.cpp
  src/gsi_dm.cpp
  src/gsi_tc.cpp
  src/gsi_mc.cpp
  src/gsi_sm.cpp)
target_include_directories(gsi_tasks PUBLIC ${GSI_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_options(gsi_tasks PRIVATE -O3 -march=native -Wno-unused-result -Wno-narrowing)
set_target_properties(gsi_tasks PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_link_libraries(gsi_tasks PUBLIC croaring qfilter)

# The two maximal clique classes of GraphSetIntersection in copies under other names
# (gsi/*_pivot.*) whose pivot follows one of the three heuristics of that repository (the
# originals are fixed to one each), behind gsi_mc_pivot.hpp. They are what compare_mc runs
# under --pivot.
add_library(gsi_pivot STATIC
  gsi/bitpack_maximal_clique_pivot.cpp
  gsi/roaring_maximal_clique_pivot.cpp
  src/gsi_mc_pivot.cpp)
target_include_directories(gsi_pivot PUBLIC ${GSI_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/src ${CMAKE_CURRENT_SOURCE_DIR}/gsi)
target_compile_options(gsi_pivot PRIVATE -O3 -march=native -Wno-unused-result -Wno-narrowing)
set_target_properties(gsi_pivot PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_link_libraries(gsi_pivot PUBLIC croaring qfilter)

add_library(mc STATIC src/mc_engine.cpp)
set_target_properties(mc PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_options(mc PRIVATE -O3 -march=native)

# The search of subgraph matching (task SM), written down once for the operators of both
# sides; built with the flags of HERO, whose search it reproduces.
add_library(sm STATIC src/sm_engine.cpp)
set_target_properties(sm PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_compile_options(sm PRIVATE -O3 -march=native)

# Every program: C++23 (the drivers use it, and so do the headers of PRISM), -march=native (the kernels of
# the baselines and the walks of the SIB forest that the wrappers re-implement need the
# instructions of the machine), and, when asked for, the C++ runtime linked statically.
function(hero_program name)
  add_executable(${name} ${ARGN})
  set_target_properties(${name} PROPERTIES CXX_STANDARD 23 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
  target_compile_options(${name} PRIVATE -march=native)
  if(HERO_STATIC_RUNTIME)
    target_link_options(${name} PRIVATE -static-libstdc++ -static-libgcc)
  endif()
endfunction()

# Whether the machine (and -march=native) has AVX-512, which the AVX-512 variant of the kernels
# of RapidsAtHKUST/SubgraphMatching needs.
include(CheckCXXSourceCompiles)
set(CMAKE_REQUIRED_FLAGS "-march=native")
check_cxx_source_compiles("
#ifndef __AVX512F__
#error no AVX-512
#endif
int main() { return 0; }" HERO_HAVE_AVX512)
unset(CMAKE_REQUIRED_FLAGS)

# The operator benchmark.
set(SMIS_SOURCES src/smis_iface.cpp src/smis_avx2.cpp src/smis_scalar.cpp)
if(HERO_HAVE_AVX512)
  list(INSERT SMIS_SOURCES 2 src/smis_avx512.cpp)
else()
  list(APPEND SMIS_SOURCES src/smis_noavx512.cpp)
endif()
hero_program(compare_ot
  src/compare_ot.cpp
  src/hero_iface.cpp
  ${PRISM_IFACE}
  src/list_baselines.cpp
  ${SMIS_SOURCES})
target_include_directories(compare_ot PRIVATE ${CMAKE_SOURCE_DIR}/third_party ${CMAKE_SOURCE_DIR}/third_party/smis)
if(NOT HERO_HAVE_AVX512)
  # A machine without AVX-512: the variant is left out and the dispatcher knows it (NO_AVX512).
  target_compile_definitions(compare_ot PRIVATE NO_AVX512)
endif()
target_link_libraries(compare_ot hero prism bitmaps OpenMP::OpenMP_CXX)

# The dominance graph construction (task DM) with the same choice of operators.
hero_program(compare_dm
  src/compare_dm.cpp
  src/hero_iface.cpp
  ${PRISM_IFACE})
# The DM driver has the copy of SIB-MultiJoin's walk that keeps its buffers (sib_multijoin_scratch).
target_link_libraries(compare_dm hero prism bitmaps gsi_tasks)

# Subgraph matching (task SM).
hero_program(compare_sm
  src/compare_sm.cpp
  src/hero_iface.cpp
  ${PRISM_IFACE})
target_link_libraries(compare_sm hero prism sm bitmaps gsi_tasks)

# What the intersection calls of the four tasks look like (profile_tasks): the searches of the
# two engines over sorted lists, every call recorded.
hero_program(profile_tasks
  src/profile_tasks.cpp
  src/hero_iface.cpp)
set_target_properties(profile_tasks PROPERTIES CXX_STANDARD 17)
target_link_libraries(profile_tasks hero sm mc)

# Triangle counting and maximal clique enumeration (the paper's tasks TC and MC) with
# HERO's own implementations and with PRISM, Roaring and QFilter as the operator.
foreach(task tc mc)
  hero_program(compare_${task}
    src/compare_${task}.cpp
    src/hero_iface.cpp
    ${PRISM_IFACE})
  target_link_libraries(compare_${task} hero prism bitmaps mc gsi_tasks)
endforeach()
# compare_mc also runs the search of HERO under the pivot rules of the QFilter repository
# (--pivot), which needs the two class copies of gsi/.
target_link_libraries(compare_mc gsi_pivot)
