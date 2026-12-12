#include "backend/llvm_backend/emit.h"

#include <llvm/IR/LegacyPassManager.h>
#include <llvm/MC/TargetRegistry.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/TargetSelect.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/Target/TargetMachine.h>
#include <llvm/Target/TargetOptions.h>
#include <llvm/TargetParser/Host.h>

#include <optional>

namespace myc {

bool emitObjectFile(llvm::Module* module, const std::string& outPath) {
    // 1. 初始化原生目标架构（X86）
    llvm::InitializeNativeTarget();
    llvm::InitializeNativeTargetAsmPrinter();
    llvm::InitializeNativeTargetAsmParser();

    // 2. 获取当前系统的 Target Triple (如 x86_64-pc-windows-msvc)
    auto triple = llvm::Triple(llvm::sys::getDefaultTargetTriple());
    module->setTargetTriple(triple);

    std::string error;
    const llvm::Target* target = llvm::TargetRegistry::lookupTarget(triple, error);
    if (!target) {
        llvm::errs() << "Target lookup failed: " << error << "\n";
        return false;
    }

    // 3. 创建 TargetMachine
    llvm::TargetOptions opt;
    auto RM = std::optional<llvm::Reloc::Model>();
    auto targetMachine = target->createTargetMachine(triple, "generic", "", opt, RM);

    // 4. 设置 DataLayout（数据布局，决定 i32 占几个字节、对齐方式等）
    module->setDataLayout(targetMachine->createDataLayout());

    // 5. 创建输出文件流
    std::error_code EC;
    llvm::raw_fd_ostream dest(outPath, EC, llvm::sys::fs::OF_None);
    if (EC) {
        llvm::errs() << "Could not open file: " << EC.message() << "\n";
        return false;
    }

    // 6. 配置 PassManager 并输出目标文件
    llvm::legacy::PassManager pass;
    if (targetMachine->addPassesToEmitFile(pass, dest, nullptr, llvm::CodeGenFileType::ObjectFile)) {
        llvm::errs() << "TargetMachine can't emit a file of this type\n";
        return false;
    }

    pass.run(*module);
    dest.flush();
    return true;
}

} // namespace myc