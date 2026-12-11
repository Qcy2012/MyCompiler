add_library(myc_sema STATIC
    sema.cpp
    types.cpp
    symbol_table.cpp
)
target_include_directories(myc_sema PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(myc_sema PUBLIC myc_parser myc_support)