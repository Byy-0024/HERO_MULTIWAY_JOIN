# The drivers of the reordering experiments (Section VI-D of the paper).
#   hbgp_order <graphdir> <output origin2new file> [top level, 2 by default]
#       HBGP, the reordering of the conference version: HBGP() of src/reorder.cpp, the loop that
#       main() of that file keeps commented out, level by level. It builds the SIB forest before and
#       after the reordering and prints the number of nodes of both, which is the size of the index
#       under the ordering.
#   ordtime <graph directory> <bfsr|dfs|hybrid|slashburn|mloggapa> [output origin2new file]
#       The time of the five general-purpose orderings, with the code of the reorder program of the
#       QFilter repository (porder.cpp), the code that made the ordering files of the paper; given an
#       output file it also writes the ordering there, in the format of reorder of src/, for the
#       programs of bench/. porder.hpp includes the header of METIS; src/metis.h stands in for it
#       (the METIS ordering is not in the paper, and src/metis_stub.cpp answers the one reference,
#       which the five orderings never reach), so no METIS installation is needed. METIS_INCLUDE_DIR
#       names the directory of a real metis.h when there should be one.
#   index_size <graphdir> <ordering>
#       The number of SIB-tree nodes of the index under an ordering on disk (Fig. 11): the forest is
#       built on the graph in that ordering and its constructor prints the count.
# The time of the Greedy ordering is what reorder of src/ prints.
set(HERO_DIR "${CMAKE_SOURCE_DIR}/src" CACHE PATH "the sources of HERO")
set(GSI_DIR "${CMAKE_SOURCE_DIR}/third_party/GraphSetIntersection" CACHE PATH "GraphSetIntersection checkout")
set(METIS_INCLUDE_DIR "" CACHE PATH "the directory of metis.h; empty: src/metis.h stands in for it")

# reorder.cpp has the main() of the reorder program; the driver brings its own.
add_library(reorder_without_main OBJECT ${HERO_DIR}/reorder.cpp)
target_include_directories(reorder_without_main PUBLIC ${HERO_DIR})
set_target_properties(reorder_without_main PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_compile_definitions(reorder_without_main PRIVATE main=reorder_unused_main)
target_compile_options(reorder_without_main PRIVATE -O3 -march=native)

add_executable(index_size
  src/index_size_main.cpp
  ${HERO_DIR}/graph.cpp
  ${HERO_DIR}/SIBTree.cpp
  ${HERO_DIR}/util.cpp)
target_include_directories(index_size PRIVATE ${HERO_DIR})
set_target_properties(index_size PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_compile_options(index_size PRIVATE -O3 -march=native)

add_executable(hbgp_order
  src/hbgp_main.cpp
  ${HERO_DIR}/graph.cpp
  ${HERO_DIR}/SIBTree.cpp
  ${HERO_DIR}/util.cpp
  $<TARGET_OBJECTS:reorder_without_main>)
target_include_directories(hbgp_order PRIVATE ${HERO_DIR})
set_target_properties(hbgp_order PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_compile_options(hbgp_order PRIVATE -O3 -march=native)

add_executable(ordtime
  src/ordtime_main.cpp
  src/metis_stub.cpp
  ${GSI_DIR}/src/porder.cpp
  ${GSI_DIR}/src/util.cpp
  ${GSI_DIR}/src/linkedlist_heap.cpp      # the heap and the list of greedy_mheap(), which porder.cpp refers to
  ${GSI_DIR}/src/doublelinked_list.cpp)
# porder.hpp includes "metis.h": the directory of the stand-in comes before that of porder.hpp, and
# the directory of a real METIS before both.
if(METIS_INCLUDE_DIR)
  target_include_directories(ordtime PRIVATE ${METIS_INCLUDE_DIR})
endif()
target_include_directories(ordtime PRIVATE ${CMAKE_SOURCE_DIR}/ordering/src ${GSI_DIR}/src)
set_target_properties(ordtime PROPERTIES CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON)
target_compile_options(ordtime PRIVATE -O3 -march=native -Wno-unused-result -Wno-narrowing)
