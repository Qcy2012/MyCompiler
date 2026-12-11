cmake_minimum_required(VERSION 3.20)
project(myc LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 输出目录统一（可选但推荐，方便找可执行文件）
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

# 公共头文件
include_directories(${CMAKE_SOURCE_DIR}/include)

if (MSVC)
    add_compile_options(/utf-8)
endif()

# 本阶段只接入 support 和 lexer
add_subdirectory(src/support)
add_subdirectory(src/frontend/lexer)
add_subdirectory(src/frontend/parser)
add_subdirectory(src/frontend/sema)
add_subdirectory(src)          # 临时验证程序