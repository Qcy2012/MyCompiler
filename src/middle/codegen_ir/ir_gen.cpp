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
        case TypeRef::Kind::Int:   return llvm::Type::getInt32Ty(ctx);
        case TypeRef::Kind::Float: return llvm::Type::getDoubleTy(ctx);
        case TypeRef::Kind::Bool:  return llvm::Type::getInt1Ty(ctx);
        case TypeRef::Kind::Void:  return llvm::Type::getVoidTy(ctx);
        default:                   return llvm::Type::getInt32Ty(ctx);
    }
}

} // namespace

IRGen::IRGen(Diagnostics& diag)
    : diag_(diag),
      context_(std::make_unique<llvm::LLVMContext>()),
      builder_(std::make_unique<llvm::IRBuilder<>>(*context_)) {}

IRGen::~IRGen() = default;

std::unique_ptr<llvm::Module> IRGen::generate(const std::vector<DeclPtr>& decls,
                                              const std::string& moduleName) {
    // 初始化 LLVM 的本机架构（X86）
    llvm::InitializeNativeTarget();
    llvm::InitializeNativeTargetAsmPrinter();
    llvm::InitializeNativeTargetAsmParser();

    module_ = std::make_unique<llvm::Module>(moduleName, *context_);

    // 设置目标架构和 DataLayout
    llvm::Triple triple(llvm::sys::getDefaultTargetTriple());
    module_->setTargetTriple(triple);
    
    std::string targetError;
    // 参数直接传 triple
    const llvm::Target* target = llvm::TargetRegistry::lookupTarget(triple, targetError);
    
    if (target) {
        llvm::TargetOptions opt;
        auto RM = std::optional<llvm::Reloc::Model>();
        // 参数直接传 triple
        auto TM = target->createTargetMachine(triple, "generic", "", opt, RM);
        module_->setDataLayout(TM->createDataLayout());
    } else {
        diag_.report(DiagLevel::Warning, "Could not find target: " + targetError);
    }

    for (auto& d : decls) {
        if (d->kind == Decl::Kind::Function) {
            genFunction(static_cast<FunctionDecl*>(d.get()));
        }
    }

    // 验证生成的 IR 是否合法
    // std::string err;
    // llvm::raw_string_ostream os(err);
    // if (llvm::verifyModule(*module_, &os)) {
    //     diag_.report(DiagLevel::Error, "generated IR is invalid: " + os.str());
    // }

    return std::move(module_);
}

void IRGen::genFunction(FunctionDecl* fn) {
    // 构造函数类型
    std::vector<llvm::Type*> paramTypes;
    for (auto& p : fn->params) {
        paramTypes.push_back(toLLVMType(p.type.kind, *context_));
    }
    llvm::Type* retType = toLLVMType(fn->returnType.kind, *context_);
    llvm::FunctionType* fnType = llvm::FunctionType::get(retType, paramTypes, false);
    llvm::Function* func = llvm::Function::Create(
        fnType, llvm::Function::ExternalLinkage, fn->name, module_.get());

    // 为参数命名
    size_t idx = 0;
    for (auto& arg : func->args()) {
        arg.setName(fn->params[idx++].name);
    }

    // 创建 entry 基本块
    llvm::BasicBlock* entry = llvm::BasicBlock::Create(*context_, "entry", func);
    builder_->SetInsertPoint(entry);

    currentFunction_ = func;
    currentReturnType_ = fn->returnType.kind;
    locals_.clear();

    // 把参数存到栈上（alloca），后续对参数的读写都走 alloca
    idx = 0;
    for (auto& arg : func->args()) {
        llvm::AllocaInst* alloca = builder_->CreateAlloca(
            arg.getType(), nullptr, fn->params[idx].name + ".addr");
        builder_->CreateStore(&arg, alloca);
        locals_[fn->params[idx].name] = alloca;
        ++idx;
    }

    genBlock(fn->body);

    llvm::BasicBlock* currentBB = builder_->GetInsertBlock();
    if (currentBB && !currentBB->getTerminator()) {
        if (fn->returnType.kind == TypeRef::Kind::Void) {
            builder_->CreateRetVoid();
        } else {
            builder_->CreateRet(llvm::Constant::getNullValue(retType));
        }
    }

    currentFunction_ = nullptr;
}

void IRGen::genBlock(const std::vector<StmtPtr>& body) {
    for (auto& s : body) genStmt(s.get());
}

void IRGen::genStmt(Stmt* s) {
    switch (s->kind) {
        case Stmt::Kind::LetStmt: {
            auto* l = static_cast<LetStmt*>(s);
            llvm::Value* init = genExpr(l->init.get());
            if (!init) return;
            llvm::AllocaInst* alloca = builder_->CreateAlloca(
                init->getType(), nullptr, l->name + ".addr");
            builder_->CreateStore(init, alloca);
            locals_[l->name] = alloca;
            break;
        }
        case Stmt::Kind::ReturnStmt: {
            auto* r = static_cast<ReturnStmt*>(s);
            if (r->value) {
                llvm::Value* v = genExpr(r->value.get());
                if (v) builder_->CreateRet(v);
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

            // 在 entry 块生成跳转
            builder_->CreateCondBr(cond, thenBB, elseBB);

            // 生成 then 块
            builder_->SetInsertPoint(thenBB);
            genBlock(i->thenBody);
            bool thenTerminated = builder_->GetInsertBlock()->getTerminator() != nullptr;
            if (!thenTerminated) {
                builder_->CreateBr(mergeBB);
            }

            // 生成 else 块
            builder_->SetInsertPoint(elseBB);
            genBlock(i->elseBody);
            bool elseTerminated = builder_->GetInsertBlock()->getTerminator() != nullptr;
            if (!elseTerminated) {
                builder_->CreateBr(mergeBB);
            }

            // 如果两个分支都 return 了，说明 merge 块永远不会被执行，直接删掉它！
            if (thenTerminated && elseTerminated) {
                mergeBB->eraseFromParent();
            } else {
                builder_->SetInsertPoint(mergeBB);
            }
            break;
        }
        case Stmt::Kind::WhileStmt: {
            auto* w = static_cast<WhileStmt*>(s);
            llvm::Function* func = currentFunction_;
            llvm::BasicBlock* condBB = llvm::BasicBlock::Create(*context_, "while.cond", func);
            llvm::BasicBlock* bodyBB = llvm::BasicBlock::Create(*context_, "while.body", func);
            llvm::BasicBlock* endBB = llvm::BasicBlock::Create(*context_, "while.end", func);

            builder_->CreateBr(condBB);
            builder_->SetInsertPoint(condBB);
            llvm::Value* cond = genExpr(w->cond.get());
            if (!cond) return;
            builder_->CreateCondBr(cond, bodyBB, endBB);

            builder_->SetInsertPoint(bodyBB);
            genBlock(w->body);
            // 只有当 body 没有终结时，才跳回 cond
            if (!builder_->GetInsertBlock()->getTerminator()) {
                builder_->CreateBr(condBB);
            }
            builder_->SetInsertPoint(endBB);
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
                if (v->getType()->isFloatingPointTy())
                    return builder_->CreateFNeg(v);
                return builder_->CreateNeg(v);
            }
            return v;
        }
        case Expr::Kind::Binary:
            return genBinary(static_cast<BinaryExpr*>(e));
        case Expr::Kind::Call:
            return genCall(static_cast<CallExpr*>(e));
        case Expr::Kind::StringLit:
            diag_.report(DiagLevel::Error, e->loc,
                         "string literals are not supported in IR gen yet");
            return nullptr;
    }
    return nullptr;
}

} // namespace myc