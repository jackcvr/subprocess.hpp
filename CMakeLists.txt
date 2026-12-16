cmake_minimum_required(VERSION 3.25)
project(subprocess LANGUAGES CXX)

option(SUBPROCESS_BUILD_TESTS "Build unit tests" ${PROJECT_IS_TOP_LEVEL})
option(SUBPROCESS_BUILD_EXAMPLES "Build example executable" ${PROJECT_IS_TOP_LEVEL})
option(SUBPROCESS_INSTALL "Generate install target" ${PROJECT_IS_TOP_LEVEL})

if(PROJECT_IS_TOP_LEVEL)
  set(CMAKE_CXX_STANDARD 20)
  set(CMAKE_CXX_STANDARD_REQUIRED ON)
  set(CMAKE_CXX_EXTENSIONS OFF)
  set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

  if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
  endif()

  option(ENABLE_NATIVE_ARCH "Optimize Release builds for the host CPU (-march=native)" OFF)

  add_compile_options(-Wall -Wextra -Wpedantic)

  # Production optimizations (Release builds)
  include(CheckIPOSupported)
  check_ipo_supported(RESULT ipo_supported OUTPUT ipo_error)
  if(ipo_supported)
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
  endif()

  add_compile_options(
    $<$<CONFIG:Release>:-O3>
    $<$<CONFIG:Release>:-DNDEBUG>
    $<$<CONFIG:Release>:-ffunction-sections>
    $<$<CONFIG:Release>:-fdata-sections>
  )

  if(ENABLE_NATIVE_ARCH)
    add_compile_options($<$<CONFIG:Release>:-march=native>)
  endif()

  add_link_options(
    $<$<CONFIG:Release>:-Wl,--gc-sections>
    $<$<CONFIG:Release>:-Wl,--as-needed>
    $<$<CONFIG:Release>:-Wl,-O1>
    $<$<CONFIG:Release>:-s>
  )
endif()

# Locate sheredom/subprocess.h (prefer git submodule, fallback to system/user path)
find_path(SUBPROCESS_H_INCLUDE_DIR
  NAMES subprocess.h
  HINTS "${CMAKE_CURRENT_SOURCE_DIR}/external/subprocess.h"
)
if(NOT SUBPROCESS_H_INCLUDE_DIR)
  message(FATAL_ERROR
    "Could not find 'subprocess.h'. Initialize the git submodule "
    "(git submodule update --init --recursive) or pass "
    "-DSUBPROCESS_H_INCLUDE_DIR=/path/to/dir."
  )
endif()

include(GNUInstallDirs)

# Header-only library
add_library(subprocess_lib INTERFACE)
add_library(subprocess::subprocess ALIAS subprocess_lib)
set_target_properties(subprocess_lib PROPERTIES EXPORT_NAME subprocess)
target_include_directories(subprocess_lib INTERFACE
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)
target_include_directories(subprocess_lib SYSTEM INTERFACE
  $<BUILD_INTERFACE:${SUBPROCESS_H_INCLUDE_DIR}>
)
target_compile_features(subprocess_lib INTERFACE cxx_std_20)

# Example executable
if(SUBPROCESS_BUILD_EXAMPLES)
  add_executable(subprocess src/main.cpp)
  target_link_libraries(subprocess PRIVATE subprocess::subprocess)
endif()

# GoogleTest suite
if(SUBPROCESS_BUILD_TESTS)
  enable_testing()
  find_package(GTest REQUIRED)

  add_executable(unit_tests
    tests/subprocess_test.cpp
  )
  target_link_libraries(unit_tests PRIVATE subprocess::subprocess GTest::gtest_main)

  include(GoogleTest)
  gtest_discover_tests(unit_tests)
endif()

# Install rules
if(SUBPROCESS_INSTALL)
  install(TARGETS subprocess_lib EXPORT subprocessTargets)
  install(DIRECTORY include/subprocess DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
  install(FILES "${SUBPROCESS_H_INCLUDE_DIR}/subprocess.h"
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
  )
  install(EXPORT subprocessTargets
    NAMESPACE subprocess::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/subprocess
  )
  file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/subprocessConfig.cmake"
    "include(\"\${CMAKE_CURRENT_LIST_DIR}/subprocessTargets.cmake\")\n"
  )
  install(FILES "${CMAKE_CURRENT_BINARY_DIR}/subprocessConfig.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/subprocess
  )
endif()
