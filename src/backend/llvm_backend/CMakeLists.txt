add_library(myc_backend STATIC
    emit.cpp
)

target_include_directories(myc_backend PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)

# 依赖 LLVM 的头文件
target_include_directories(myc_backend SYSTEM PRIVATE ${LLVM_INCLUDE_DIRS})
target_compile_definitions(myc_backend PRIVATE ${LLVM_DEFINITIONS})

# 链接中端库和 LLVM 库
target_link_libraries(myc_backend
    PUBLIC myc_middle
    PRIVATE ${llvm_libs}
)