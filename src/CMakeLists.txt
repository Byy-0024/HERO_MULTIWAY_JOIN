cmake_minimum_required(VERSION 3.16)
project(HERO LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O3 -march=native")

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

include_directories(${PROJECT_SOURCE_DIR})

# reorder <graphdir> <output origin2new file> [alpha]
#   The Greedy ordering of the paper. It builds the SIB forest before and after the reordering, so
#   its output holds the number of SIB-tree nodes under both, which is the size of the index.
add_executable(reorder reorder.cpp graph.cpp util.cpp SIBTree.cpp)
# main <tc|mc|dominance|sm|ot> <graphdir> <ordering> [...]
#   The four tasks of the paper (triangle counting, maximal clique enumeration, the dominance graph
#   construction, subgraph matching) and the operator test, each with Merge-Pipeline, SIB-Pipeline
#   and SIB-MultiJoin.
add_executable(main main.cpp graph.cpp SIBTree.cpp)
# preprocess <graphdir> <edge list file> <vertex_rehash 0|1>
#   An edge list becomes the CSR files that all programs read: <graphdir>/origin/csr_vlist.bin and
#   csr_elist.bin.
add_executable(preprocess preprocess.cpp graph.cpp)
