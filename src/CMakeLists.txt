add_library(memoriadb INTERFACE)

target_include_directories(memoriadb
    INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_compile_features(memoriadb
    INTERFACE
        cxx_std_17
)