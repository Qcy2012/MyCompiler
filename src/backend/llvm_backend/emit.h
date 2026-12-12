#pragma once

#include <llvm/IR/Module.h>
#include <string>

namespace myc {

// 将 LLVM Module 编译为目标文件（.obj / .o）
bool emitObjectFile(llvm::Module* module, const std::string& outPath);

} // namespace myc