cmake_minimum_required(VERSION 3.20)
project(myc LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (MSVC)
    add_compile_options(/utf-8)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    
    # 开启 MSVC 的外部头文件警告过滤
    add_compile_options(/experimental:external /external:W0)
    # 让 CMake 的 SYSTEM 标记映射到 MSVC 的 /external:I
    set(CMAKE_INCLUDE_SYSTEM_FLAG_CXX "/external:I ")
endif()

# 统一输出目录
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
foreach(cfg IN ITEMS DEBUG RELEASE RELWITHDEBINFO MINSIZEREL)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${cfg} ${CMAKE_BINARY_DIR}/bin)
endforeach()

# --- 修复 LLVM 在 Windows 下找不到 DIA SDK 的问题 ---
if (WIN32 AND NOT TARGET DIASDK::Diaguids)
    # 请确认此路径与你实际的 VS 安装路径一致
    set(_dia_sdk_lib_path "D:/Program Files/Visual Studio/VS2026Community/DIA SDK/lib/amd64/diaguids.lib")
    
    if (EXISTS "${_dia_sdk_lib_path}")
        message(STATUS "Manually creating DIASDK::Diaguids target from: ${_dia_sdk_lib_path}")
        add_library(DIASDK::Diaguids UNKNOWN IMPORTED)
        set_target_properties(DIASDK::Diaguids PROPERTIES
            IMPORTED_LOCATION "${_dia_sdk_lib_path}"
        )
    else()
        message(WARNING "Could not find diaguids.lib at ${_dia_sdk_lib_path}. LLVM DebugInfoPDB will fail.")
    endif()
endif()
# ----------------------------------------------------

# LLVM 配置
find_package(LLVM REQUIRED CONFIG)
message(STATUS "Found LLVM ${LLVM_PACKAGE_VERSION} at ${LLVM_DIR}")
include(${LLVM_CMAKE_DIR}/LLVM-Config.cmake)

# 需要用到 Native 目标生成，所以引入 Target、CodeGen、MC 等组件
llvm_map_components_to_libnames(llvm_libs
    Core Support IRReader
    Target MC CodeGen
    X86
)

# 列出需要的 LLVM 库
set(llvm_libs
    LLVMCore
    LLVMSupport
    LLVMIRReader
    LLVMTarget
    LLVMMC
    LLVMCodeGen
    LLVMX86CodeGen
    LLVMX86Desc
    LLVMX86Info
    LLVMX86AsmParser
    LLVMX86Disassembler
    LLVMSelectionDAG
    LLVMAsmPrinter
    LLVMTransformUtils
    LLVMAnalysis
    LLVMScalarOpts
    LLVMWindowsDriver
    LLVMLTO
    LLVMLibDriver
    LLVMWindowsManifest
    LLVMOption
    LLVMBitReader
    LLVMBitWriter
    LLVMObject
    LLVMDemangle
    LLVMTargetParser
    LLVMBinaryFormat
    LLVMRemarks
    LLVMBitstreamReader
    LLVMTextAPI
    LLVMMCParser
    LLVMDebugInfoCodeView
    LLVMDebugInfoMSF
    LLVMDTLTO
)

include_directories(${CMAKE_SOURCE_DIR}/include)

add_subdirectory(src/support)
add_subdirectory(src/frontend/lexer)
add_subdirectory(src/frontend/parser)
add_subdirectory(src/frontend/sema)
add_subdirectory(src/middle/codegen_ir)
add_subdirectory(src/backend)
add_subdirectory(src)