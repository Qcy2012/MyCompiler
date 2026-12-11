add_library(myc_frontend STATIC
    lexer/lexer.cpp
    parser/parser.cpp
    parser/expr_parser.cpp
    sema/sema.cpp
    sema/type_check.cpp
)
target_include_directories(myc_frontend PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(myc_frontend PUBLIC myc_support)