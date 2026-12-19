add_library(myc_middle STATIC
    ir_gen.cpp
    ir_gen_expr.cpp
    ir_gen_call.cpp
)
target_include_directories(myc_middle PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)

# 将 LLVM 的头文件暴露给依赖它的目标（比如你的 main.cpp）
target_include_directories(myc_middle SYSTEM PUBLIC ${LLVM_INCLUDE_DIRS})
target_compile_definitions(myc_middle PUBLIC ${LLVM_DEFINITIONS})

# 链接顶层拿到的真实库名
target_link_libraries(myc_middle
    PUBLIC myc_sema myc_parser myc_lexer myc_support
    PRIVATE ${llvm_libs}
)