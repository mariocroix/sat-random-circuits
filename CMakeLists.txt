cmake_minimum_required(VERSION 3.16)
project(sat_project CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)  # optimized build, important for timing experiments
endif()

# Library: circuits, Tseitin encoder, SAT solvers, miters
add_library(satcore
  src/circuit.cpp
  src/encoder.cpp
  src/solver.cpp
  src/miter.cpp)
target_include_directories(satcore PUBLIC include)
target_compile_options(satcore PRIVATE -Wall -Wextra)

# Demo:  ./sat example | ./sat random|equiv|bug <pins> <gates> <seed>
add_executable(sat apps/main.cpp)
target_link_libraries(sat satcore)

# Experiments -> CSV files in results/
add_executable(bench apps/bench.cpp)
target_link_libraries(bench satcore)

# Tests
add_executable(test_encoder tests/test_encoder.cpp)
target_link_libraries(test_encoder satcore)
add_executable(test_solver tests/test_solver.cpp)
target_link_libraries(test_solver satcore)
