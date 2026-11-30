# Strict warnings for our own targets only (not for GoogleTest).
function(logpipeline_set_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive-)
    if(LOGPIPELINE_WARNINGS_AS_ERRORS)
      target_compile_options(${target} PRIVATE /WX)
    endif()
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
    if(LOGPIPELINE_WARNINGS_AS_ERRORS)
      target_compile_options(${target} PRIVATE -Werror)
    endif()
  endif()
endfunction()

# The library holds all the logic, so the command line tool and the tests share it.
add_library(logcore STATIC src/parser.cpp src/stats.cpp)
target_include_directories(logcore PUBLIC include)
logpipeline_set_warnings(logcore)

add_executable(logparse app/main.cpp)
target_link_libraries(logparse PRIVATE logcore)
target_compile_definitions(logparse PRIVATE LOGPARSE_VERSION=\"${PROJECT_VERSION}\")
logpipeline_set_warnings(logparse)

if(LOGPIPELINE_BUILD_TESTS)
  include(FetchContent)
  FetchContent_Declare(
    googletest
    URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
  # Use the same runtime library as our code on Windows.
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(googletest)

  add_executable(logcore_tests tests/parser_test.cpp tests/stats_test.cpp)
  target_link_libraries(logcore_tests PRIVATE logcore GTest::gtest_main)
  logpipeline_set_warnings(logcore_tests)

  include(GoogleTest)
  gtest_discover_tests(logcore_tests)
endif()
