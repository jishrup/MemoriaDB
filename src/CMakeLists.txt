add_library(memoriadb
    core/dummy.cpp
)

target_include_directories(memoriadb PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})