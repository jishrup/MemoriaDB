add_library(memoriadb
    api/id_generator.cpp
    core/validation.cpp
    query/query_validation.cpp
)

target_include_directories(memoriadb
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}
)

target_compile_features(memoriadb
    PUBLIC
        cxx_std_17
)