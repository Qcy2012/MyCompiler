add_library(myc_parser STATIC
    parser.cpp
    expr_parser.cpp
)
target_include_directories(myc_parser PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(myc_parser PUBLIC myc_lexer myc_support)