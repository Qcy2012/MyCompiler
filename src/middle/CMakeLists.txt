add_library(myc_middle STATIC
    codegen_ir/ir_gen.cpp
    codegen_ir/ir_gen_expr.cpp
    codegen_ir/ir_gen_stmt.cpp
    codegen_ir/ir_gen_decl.cpp
)
target_include_directories(myc_middle PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(myc_middle
    PUBLIC myc_frontend
    PRIVATE LLVM::Core LLVM::Support
)