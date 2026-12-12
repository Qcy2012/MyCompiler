Remove-Item -Recurse -Force build
cmake -S . -B build -DLLVM_DIR="D:/ProgramFiles/CodeLibraries/LLVM/build/lib/cmake/llvm"
cmake --build build --config Release