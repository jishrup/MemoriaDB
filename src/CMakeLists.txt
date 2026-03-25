add_library(memoriadb
    core/core.cpp
)

target_include_directories(memoriadb PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})