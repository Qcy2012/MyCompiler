cmake_minimum_required(VERSION 3.20)
project(myc LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 设置全局输出目录
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
# 强制覆盖 VS 多配置下的输出目录，把所有配置都放到 bin 下
foreach(cfg IN ITEMS DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${cfg} ${CMAKE_BINARY_DIR}/bin)
endforeach()

if (MSVC)
    add_compile_options(/utf-8)
endif()

# 查找 LLVM 并映射具体库名
find_package(LLVM REQUIRED CONFIG)
message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION} at ${LLVM_DIR}")

# 引入配置
include(${LLVM_CMAKE_DIR}/LLVM-Config.cmake)

# 核心：把 Core 和 Support 映射成真实路径
llvm_map_components_to_libnames(llvm_libs Core Support)
# 后面如果有需要，可以加 Analysis, IRReader 等

# 公共头文件
include_directories(${CMAKE_SOURCE_DIR}/include)

add_subdirectory(src/support)
add_subdirectory(src/frontend/lexer)
add_subdirectory(src/frontend/parser)
add_subdirectory(src/frontend/sema)
add_subdirectory(src/middle/codegen_ir)
add_subdirectory(src)