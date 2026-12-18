cmake_minimum_required(VERSION 3.25)
project(cb_ctt_el4 LANGUAGES CXX)

# EasyLocal 4 is header-only: point EASYLOCAL_DIR to a checkout of
# iolab-uniud/easylocal (the audit used the commit recorded in
# audit/cb-ctt/README.md).
set(EASYLOCAL_DIR "" CACHE PATH "Root of the iolab-uniud/easylocal checkout")
if(NOT EASYLOCAL_DIR OR NOT EXISTS "${EASYLOCAL_DIR}/include/easylocal/easylocal.hpp")
  message(FATAL_ERROR "Set -DEASYLOCAL_DIR=<path to iolab-uniud/easylocal>")
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# All builds use clang with libc++: the standard distributions differ between
# standard libraries, and the reference results are those of libc++.
if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  message(WARNING "use clang with libc++: with another compiler and standard library the random draws, hence the results for a seed, may differ")
elseif(NOT APPLE)
  add_compile_options(-stdlib=libc++)
  add_link_options(-stdlib=libc++)
endif()
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
# Release: -O3 -DNDEBUG (CMake default), as the original (-O3, asserts unused).

add_library(ctt_model STATIC src/ctt_data.cpp)
target_include_directories(ctt_model PUBLIC src "${EASYLOCAL_DIR}/include")
target_compile_options(ctt_model PUBLIC -Wall)

# The solver.
add_executable(ctt_el4 src/ctt_main.cpp)
target_link_libraries(ctt_el4 PRIVATE ctt_model)

# The same solver with every delta checked against a full evaluation after each
# applied move (EASYLOCAL_VERIFY_DELTAS) and the EL4 assertions on (each random
# move is checked with is_valid): slow, for the audit only.
add_executable(ctt_el4_verify src/ctt_main.cpp)
target_link_libraries(ctt_el4_verify PRIVATE ctt_model)
target_compile_definitions(ctt_el4_verify PRIVATE EASYLOCAL_VERIFY_DELTAS)
target_compile_options(ctt_el4_verify PRIVATE -UNDEBUG)

# The neighborhood and delta checks of EasyLocal 4 (easylocal::testing).
add_executable(ctt_el4_checks src/ctt_checks.cpp)
target_link_libraries(ctt_el4_checks PRIVATE ctt_model)
target_compile_options(ctt_el4_checks PRIVATE -UNDEBUG)
