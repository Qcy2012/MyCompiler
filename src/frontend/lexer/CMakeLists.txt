add_library(myc_lexer STATIC
    lexer.cpp
)
target_include_directories(myc_lexer PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)
target_link_libraries(myc_lexer PUBLIC myc_support)