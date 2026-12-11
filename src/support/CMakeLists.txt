add_library(myc_support STATIC
    source_manager.cpp
    diagnostics.cpp
)
target_include_directories(myc_support PUBLIC
    ${CMAKE_SOURCE_DIR}/src
    ${CMAKE_SOURCE_DIR}/include
)