#pragma once

#include "frontend/parser/ast.h"
#include "support/diagnostics.h"

#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Value.h>

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace myc {

class IRGen {
public:
    explicit IRGen(Diagnostics& diag);
    ~IRGen();

    // 入口：把一组顶层声明生成一个 LLVM Module
    std::unique_ptr<llvm::Module> generate(const std::vector<DeclPtr>& decls,
                                           const std::string& moduleName);

private:
    // 声明
    void genFunction(FunctionDecl* fn);
    // 语句
    void genStmt(Stmt* s);
    void genBlock(const std::vector<StmtPtr>& body);
    void genExternFunction(ExternFunctionDecl* fn);
    // 表达式：返回 LLVM Value*
    llvm::Value* genExpr(Expr* e);
    llvm::Value* genBinary(BinaryExpr* b);
    llvm::Value* genCall(CallExpr* c);

    // 局部变量：名字 → alloca 指令（栈上地址）
    std::unordered_map<std::string, llvm::AllocaInst*> locals_;

    Diagnostics& diag_;
    std::unique_ptr<llvm::LLVMContext> context_;
    std::unique_ptr<llvm::Module> module_;
    std::unique_ptr<llvm::IRBuilder<>> builder_;

    std::vector<llvm::BasicBlock*> loopCondStack_;
    std::vector<llvm::BasicBlock*> loopEndStack_;

    // 当前正在生成的函数及其返回类型
    llvm::Function* currentFunction_ = nullptr;
    TypeRef::Kind currentReturnType_ = TypeRef::Kind::Void;
};

} // namespace myc