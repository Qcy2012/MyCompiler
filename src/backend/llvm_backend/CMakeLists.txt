add_library(myc_backend STATIC
    emit.cpp
    link.cpp
)

target_include_directories(myc_backend PUBLIC
    ${CMAKE_SOURCE_DIR}/src
)
target_include_directories(myc_backend SYSTEM PRIVATE
    ${LLVM_INCLUDE_DIRS}
    "D:/ProgramFiles/CodeLibraries/LLVM/llvm-project/lld/include"
)
target_compile_definitions(myc_backend PRIVATE ${LLVM_DEFINITIONS})

target_link_libraries(myc_backend
    PUBLIC myc_middle
    PRIVATE
        ${llvm_libs}
        "D:/Program Files/LLVM/lib/lldCOFF.lib"
        "D:/Program Files/LLVM/lib/lldCommon.lib"
)