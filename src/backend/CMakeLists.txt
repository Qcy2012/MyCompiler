add_library(myc_backend STATIC
    llvm_backend/emit.cpp
)
target_include_directories(myc_backend PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(myc_backend
    PUBLIC myc_middle
    PRIVATE
        LLVM::Core LLVM::Support
        LLVM::Target LLVM::TargetParser
        LLVM::CodeGen LLVM::MC LLVM::MIRParser
        LLVM::AsmPrinter LLVM::SelectionDAG
        LLVM::X86   # 目标架构，按需加
)