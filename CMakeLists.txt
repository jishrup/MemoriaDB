cmake_minimum_required(VERSION 3.16)

project(MemoriaDB LANGUAGES C CXX)

option(MEMORIADB_BUILD_TESTS "Build MemoriaDB tests" OFF)
option(MEMORIADB_BUILD_BENCHMARKS "Build MemoriaDB benchmarks" OFF)

enable_testing()

add_subdirectory(src)

if(MEMORIADB_BUILD_TESTS)
    add_subdirectory(tests)
endif()

if(MEMORIADB_BUILD_BENCHMARKS)
    add_subdirectory(benchmarks)
endif()