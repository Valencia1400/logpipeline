cmake_minimum_required(VERSION 3.20)
project(logpipeline VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Default to an optimised build when none was requested (single-config generators).
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(LOGPIPELINE_BUILD_TESTS "Build the unit tests (downloads GoogleTest)" ON)
option(LOGPIPELINE_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

# Must be in the top-level file so `ctest` run from the build folder finds the tests.
if(LOGPIPELINE_BUILD_TESTS)
  enable_testing()
endif()

add_subdirectory(core)
