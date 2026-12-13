cmake_minimum_required(VERSION 3.14)
project(snake CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

add_library(snake_core
  src/Game.cpp
  src/HamiltonianSolver.cpp
  src/GreedySolver.cpp)
target_include_directories(snake_core PUBLIC src)
target_compile_options(snake_core PRIVATE -Wall -Wextra)

add_executable(snake src/main.cpp src/Terminal.cpp)
target_link_libraries(snake PRIVATE snake_core)
target_compile_options(snake PRIVATE -Wall -Wextra)

enable_testing()
add_executable(snake_tests tests/test_solvers.cpp)
target_link_libraries(snake_tests PRIVATE snake_core)
add_test(NAME snake_tests COMMAND snake_tests)
