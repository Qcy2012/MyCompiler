#include "middle/codegen_ir/ir_gen.h"

#include <llvm/IR/Constants.h>
#include <llvm/IR/DerivedTypes.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Verifier.h>
#include <llvm/MC/TargetRegistry.h>
#include <llvm/Support/TargetSelect.h>
#include <llvm/Target/TargetMachine.h>
#include <llvm/Target/TargetOptions.h>
#include <llvm/TargetParser/Host.h>
#include <llvm/TargetParser/Triple.h>

#include <optional>

namespace myc {

namespace {

llvm::Type* toLLVMType(TypeRef::Kind k, llvm::LLVMContext& ctx) {
    switch (k) {
        case TypeRef::Kind::Int:    return llvm::Type::getInt32Ty(ctx);
        case TypeRef::Kind::Float:  return llvm::Type::getDoubleTy(ctx);
        case TypeRef::Kind::Bool:   return llvm::Type::getInt1Ty(ctx);
        case TypeRef::Kind::Void:   return llvm::Type::getVoidTy(ctx);
        case TypeRef::Kind::String: return llvm::PointerType::getUnqual(ctx);
        default:                    return llvm::Type::getInt32Ty(ctx);
    }
}

bool blockTerminated(llvm::BasicBlock* bb) {
    return bb && !bb->empty() && bb->back().isTerminator();
}

} // namespace

IRGen::IRGen(Diagnostics& diag)
    : diag_(diag),
      context_(std::make_unique<llvm::LLVMContext>()) {}

IRGen::~IRGen() = default;

std::unique_ptr<llvm::Module> IRGen::generate(const std::vector<DeclPtr>& decls,
                                              const std::string& moduleName) {
    llvm::InitializeNativeTarget();
    llvm::InitializeNativeTargetAsmPrinter();
    llvm::InitializeNativeTargetAsmParser();

    module_ = std::make_unique<llvm::Module>(moduleName, *context_);
    module_->setSourceFileName(moduleName);

    llvm::Triple triple(llvm::sys::getDefaultTargetTriple());
    module_->setTargetTriple(triple);

    std::string targetError;
    const llvm::Target* target = llvm::TargetRegistry::lookupTarget(triple, targetError);
    if (target) {
        llvm::TargetOptions opt;
        auto RM = std::optional<llvm::Reloc::Model>();
        auto TM = target->createTargetMachine(triple, "generic", "", opt, RM);
        module_->setDataLayout(TM->createDataLayout());
    } else {
        diag_.report(DiagLevel::Warning, "Could not find target: " + targetError);
    }

    builder_ = std::make_unique<llvm::IRBuilder<>>(*module_);

    for (auto& d : decls) {
        if (d->kind == Decl::Kind::Function)
            genFunction(static_cast<FunctionDecl*>(d.get()));
        else if (d->kind == Decl::Kind::ExternFunction)
            genExternFunction(static_cast<ExternFunctionDecl*>(d.get()));
    }

    std::string err;
    llvm::raw_string_ostream os(err);
    if (llvm::verifyModule(*module_, &os)) {
        diag_.report(DiagLevel::Error, "generated IR is invalid: " + os.str());
    }

    return std::move(module_);
}

void IRGen::genFunction(FunctionDecl* fn) {
    std::vector<llvm::Type*> paramTypes;
    for (auto& p : fn->params) {
        paramTypes.push_back(toLLVMType(p.type.kind, *context_));
    }
    llvm::Type* retType = toLLVMType(fn->returnType.kind, *context_);
    llvm::FunctionType* fnType = llvm::FunctionType::get(retType, paramTypes, false);
    llvm::Function* func = llvm::Function::Create(
        fnType, llvm::Function::ExternalLinkage, fn->name, module_.get());

    size_t idx = 0;
    for (auto& arg : func->args()) {
        arg.setName(fn->params[idx++].name);
    }

    llvm::BasicBlock* entry = llvm::BasicBlock::Create(*context_, "entry", func);
    builder_->SetInsertPoint(entry);

    currentFunction_ = func;
    currentReturnType_ = fn->returnType.kind;
    locals_.clear();

    idx = 0;
    for (auto& arg : func->args()) {
        llvm::AllocaInst* alloca = builder_->CreateAlloca(
            arg.getType(), nullptr, fn->params[idx].name + ".addr");
        builder_->CreateStore(&arg, alloca);
        locals_[fn->params[idx].name] = alloca;
        ++idx;
    }

    genBlock(fn->body);

    // 兜底：用 blockTerminated 而不是 getTerminator()
    for (llvm::BasicBlock& bb : *func) {
        if (!blockTerminated(&bb)) {
            builder_->SetInsertPoint(&bb);
            if (fn->returnType.kind == TypeRef::Kind::Void) {
                builder_->CreateRetVoid();
            } else {
                builder_->CreateRet(llvm::Constant::getNullValue(retType));
            }
        }
    }

    currentFunction_ = nullptr;
}

void IRGen::genBlock(const std::vector<StmtPtr>& body) {
    for (auto& s : body) {
        if (blockTerminated(builder_->GetInsertBlock())) {
            break;
        }
        genStmt(s.get());
    }
}

void IRGen::genStmt(Stmt* s) {
    switch (s->kind) {
        case Stmt::Kind::LetStmt: {
            auto* l = static_cast<LetStmt*>(s);
            llvm::Value* init = genExpr(l->init.get());
            if (!init) return;
            if (l->type.kind == TypeRef::Kind::Float && !init->getType()->isFloatingPointTy()) {
                init = builder_->CreateSIToFP(init, llvm::Type::getDoubleTy(*context_));
            }
            llvm::AllocaInst* alloca = builder_->CreateAlloca(
                init->getType(), nullptr, l->name + ".addr");
            builder_->CreateStore(init, alloca);
            locals_[l->name] = alloca;
            break;
        }
        case Stmt::Kind::AssignStmt: {
            auto* a = static_cast<AssignStmt*>(s);
            auto it = locals_.find(a->name);
            if (it == locals_.end()) {
                diag_.report(DiagLevel::Error, a->loc,
                             "unknown variable in assignment: " + a->name);
                return;
            }
            llvm::AllocaInst* alloca = it->second;
            llvm::Value* val = genExpr(a->value.get());
            if (!val) return;
            if (alloca->getAllocatedType()->isFloatingPointTy() &&
                !val->getType()->isFloatingPointTy()) {
                val = builder_->CreateSIToFP(val, alloca->getAllocatedType());
            }
            builder_->CreateStore(val, alloca);
            break;
        }
        case Stmt::Kind::ReturnStmt: {
            auto* r = static_cast<ReturnStmt*>(s);
            if (r->value) {
                llvm::Value* v = genExpr(r->value.get());
                if (v) {
                    if (currentReturnType_ == TypeRef::Kind::Float &&
                        !v->getType()->isFloatingPointTy()) {
                        v = builder_->CreateSIToFP(v, llvm::Type::getDoubleTy(*context_));
                    }
                    builder_->CreateRet(v);
                }
            } else {
                builder_->CreateRetVoid();
            }
            break;
        }
        case Stmt::Kind::IfStmt: {
            auto* i = static_cast<IfStmt*>(s);
            llvm::Value* cond = genExpr(i->cond.get());
            if (!cond) return;

            llvm::Function* func = currentFunction_;
            llvm::BasicBlock* thenBB = llvm::BasicBlock::Create(*context_, "then", func);
            llvm::BasicBlock* elseBB = llvm::BasicBlock::Create(*context_, "else", func);
            llvm::BasicBlock* mergeBB = llvm::BasicBlock::Create(*context_, "merge", func);

            builder_->CreateCondBr(cond, thenBB, elseBB);

            builder_->SetInsertPoint(thenBB);
            genBlock(i->thenBody);
            if (llvm::BasicBlock* cur = builder_->GetInsertBlock();
                cur && !blockTerminated(cur)) {
                builder_->SetInsertPoint(cur);
                builder_->CreateBr(mergeBB);
            }

            builder_->SetInsertPoint(elseBB);
            genBlock(i->elseBody);
            if (llvm::BasicBlock* cur = builder_->GetInsertBlock();
                cur && !blockTerminated(cur)) {
                builder_->SetInsertPoint(cur);
                builder_->CreateBr(mergeBB);
            }

            builder_->SetInsertPoint(mergeBB);
            break;
        }
        case Stmt::Kind::WhileStmt: {
            auto* w = static_cast<WhileStmt*>(s);
            llvm::Function* func = currentFunction_;
            llvm::BasicBlock* condBB = llvm::BasicBlock::Create(*context_, "while.cond", func);
            llvm::BasicBlock* bodyBB = llvm::BasicBlock::Create(*context_, "while.body", func);
            llvm::BasicBlock* endBB  = llvm::BasicBlock::Create(*context_, "while.end", func);

            builder_->CreateBr(condBB);

            builder_->SetInsertPoint(condBB);
            llvm::Value* cond = genExpr(w->cond.get());
            if (!cond) { builder_->CreateUnreachable(); return; }
            builder_->CreateCondBr(cond, bodyBB, endBB);

            loopCondStack_.push_back(condBB);
            loopEndStack_.push_back(endBB);

            builder_->SetInsertPoint(bodyBB);
            genBlock(w->body);
            if (llvm::BasicBlock* cur = builder_->GetInsertBlock();
                cur && !blockTerminated(cur)) {
                builder_->SetInsertPoint(cur);
                builder_->CreateBr(condBB);
            }

            loopCondStack_.pop_back();
            loopEndStack_.pop_back();

            builder_->SetInsertPoint(endBB);
            break;
        }
        case Stmt::Kind::ForStmt: {
            auto* f = static_cast<ForStmt*>(s);
            if (f->init) genStmt(f->init.get());

            llvm::Function* func = currentFunction_;
            llvm::BasicBlock* condBB = llvm::BasicBlock::Create(*context_, "for.cond", func);
            llvm::BasicBlock* bodyBB = llvm::BasicBlock::Create(*context_, "for.body", func);
            llvm::BasicBlock* stepBB = llvm::BasicBlock::Create(*context_, "for.step", func);
            llvm::BasicBlock* endBB  = llvm::BasicBlock::Create(*context_, "for.end", func);

            builder_->CreateBr(condBB);

            builder_->SetInsertPoint(condBB);
            if (f->cond) {
                llvm::Value* cond = genExpr(f->cond.get());
                if (!cond) { builder_->CreateUnreachable(); return; }
                builder_->CreateCondBr(cond, bodyBB, endBB);
            } else {
                builder_->CreateBr(bodyBB);
            }

            loopCondStack_.push_back(stepBB);   // continue 跳到 step
            loopEndStack_.push_back(endBB);

            builder_->SetInsertPoint(bodyBB);
            genBlock(f->body);
            if (llvm::BasicBlock* cur = builder_->GetInsertBlock();
                cur && !blockTerminated(cur)) {
                builder_->SetInsertPoint(cur);
                builder_->CreateBr(stepBB);
            }

            loopCondStack_.pop_back();
            loopEndStack_.pop_back();

            builder_->SetInsertPoint(stepBB);
            if (f->update) genStmt(f->update.get());
            if (!blockTerminated(stepBB)) builder_->CreateBr(condBB);

            builder_->SetInsertPoint(endBB);
            break;
        }
        case Stmt::Kind::BreakStmt: {
            if (loopEndStack_.empty()) return;
            builder_->CreateBr(loopEndStack_.back());
            break;
        }
        case Stmt::Kind::ContinueStmt: {
            if (loopCondStack_.empty()) return;
            builder_->CreateBr(loopCondStack_.back());
            break;
        }
        case Stmt::Kind::BlockStmt: {
            auto* b = static_cast<BlockStmt*>(s);
            genBlock(b->body);
            break;
        }
        case Stmt::Kind::ExprStmt: {
            auto* e = static_cast<ExprStmt*>(s);
            genExpr(e->expr.get());
            break;
        }
    }
}

llvm::Value* IRGen::genExpr(Expr* e) {
    if (!e) return nullptr;
    switch (e->kind) {
        case Expr::Kind::IntLit: {
            auto* i = static_cast<IntLitExpr*>(e);
            return llvm::ConstantInt::get(llvm::Type::getInt32Ty(*context_), i->value, true);
        }
        case Expr::Kind::FloatLit: {
            auto* f = static_cast<FloatLitExpr*>(e);
            return llvm::ConstantFP::get(llvm::Type::getDoubleTy(*context_), f->value);
        }
        case Expr::Kind::BoolLit: {
            auto* b = static_cast<BoolLitExpr*>(e);
            return llvm::ConstantInt::get(llvm::Type::getInt1Ty(*context_), b->value);
        }
        case Expr::Kind::Ident: {
            auto* id = static_cast<IdentExpr*>(e);
            auto it = locals_.find(id->name);
            if (it == locals_.end()) {
                diag_.report(DiagLevel::Error, id->loc,
                             "unknown variable in IR gen: " + id->name);
                return nullptr;
            }
            return builder_->CreateLoad(it->second->getAllocatedType(), it->second, id->name);
        }
        case Expr::Kind::Unary: {
            auto* u = static_cast<UnaryExpr*>(e);
            llvm::Value* v = genExpr(u->operand.get());
            if (!v) return nullptr;
            if (u->op == TokenKind::Minus) {
                if (v->getType()->isFloatingPointTy()) return builder_->CreateFNeg(v);
                return builder_->CreateNeg(v);
            }
            return v;
        }
        case Expr::Kind::Binary:
            return genBinary(static_cast<BinaryExpr*>(e));
        case Expr::Kind::Call:
            return genCall(static_cast<CallExpr*>(e));
        case Expr::Kind::StringLit: {
            auto* s = static_cast<StringLitExpr*>(e);
            return builder_->CreateGlobalString(s->value, "str");
        }
    }
    return nullptr;
}

void IRGen::genExternFunction(ExternFunctionDecl* fn) {
    std::vector<llvm::Type*> paramTypes;
    for (auto& p : fn->params)
        paramTypes.push_back(toLLVMType(p.type.kind, *context_));
    llvm::Type* retType = toLLVMType(fn->returnType.kind, *context_);
    llvm::FunctionType* fnType =
        llvm::FunctionType::get(retType, paramTypes, fn->isVariadic);
    llvm::Function::Create(fnType, llvm::Function::ExternalLinkage,
                           fn->name, module_.get());
}

} // namespace myc