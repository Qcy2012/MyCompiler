#include "middle/codegen_ir/ir_gen.h"

#include <llvm/IR/Function.h>
#include <llvm/IR/DerivedTypes.h>

namespace myc {

llvm::Value* IRGen::genBinary(BinaryExpr* b) {
    llvm::Value* lhs = genExpr(b->lhs.get());
    llvm::Value* rhs = genExpr(b->rhs.get());
    if (!lhs || !rhs) return nullptr;

    bool isFloat = lhs->getType()->isFloatingPointTy() ||
                   rhs->getType()->isFloatingPointTy();

    // 混合 int/float：把 int 提升成 float
    if (isFloat) {
        if (!lhs->getType()->isFloatingPointTy())
            lhs = builder_->CreateSIToFP(lhs, llvm::Type::getDoubleTy(*context_));
        if (!rhs->getType()->isFloatingPointTy())
            rhs = builder_->CreateSIToFP(rhs, llvm::Type::getDoubleTy(*context_));
    }

    switch (b->op) {
        case TokenKind::Plus:
            return isFloat ? builder_->CreateFAdd(lhs, rhs) : builder_->CreateAdd(lhs, rhs);
        case TokenKind::Minus:
            return isFloat ? builder_->CreateFSub(lhs, rhs) : builder_->CreateSub(lhs, rhs);
        case TokenKind::Star:
            return isFloat ? builder_->CreateFMul(lhs, rhs) : builder_->CreateMul(lhs, rhs);
        case TokenKind::Slash:
            return isFloat ? builder_->CreateFDiv(lhs, rhs) : builder_->CreateSDiv(lhs, rhs);
        case TokenKind::Percent:
            return isFloat ? builder_->CreateFRem(lhs, rhs) : builder_->CreateSRem(lhs, rhs);
        case TokenKind::Lt:
            return isFloat ? builder_->CreateFCmpOLT(lhs, rhs) : builder_->CreateICmpSLT(lhs, rhs);
        case TokenKind::Le:
            return isFloat ? builder_->CreateFCmpOLE(lhs, rhs) : builder_->CreateICmpSLE(lhs, rhs);
        case TokenKind::Gt:
            return isFloat ? builder_->CreateFCmpOGT(lhs, rhs) : builder_->CreateICmpSGT(lhs, rhs);
        case TokenKind::Ge:
            return isFloat ? builder_->CreateFCmpOGE(lhs, rhs) : builder_->CreateICmpSGE(lhs, rhs);
        case TokenKind::Eq:
        case TokenKind::Ne: {
            if (lhs->getType()->isPointerTy() && rhs->getType()->isPointerTy()) {
                llvm::Function* strcmpFn = module_->getFunction("strcmp");
                if (!strcmpFn) {
                    llvm::FunctionType* ft = llvm::FunctionType::get(
                        llvm::Type::getInt32Ty(*context_),
                        {llvm::PointerType::getUnqual(*context_),
                         llvm::PointerType::getUnqual(*context_)},
                        false);
                    strcmpFn = llvm::Function::Create(
                        ft, llvm::Function::ExternalLinkage, "strcmp", module_.get());
                }
                llvm::Value* cmp = builder_->CreateCall(strcmpFn, {lhs, rhs});
                llvm::Constant* zero = llvm::ConstantInt::get(cmp->getType(), 0);
                if (b->op == TokenKind::Eq)
                    return builder_->CreateICmpEQ(cmp, zero);
                return builder_->CreateICmpNE(cmp, zero);
            }
            if (b->op == TokenKind::Eq)
                return isFloat ? builder_->CreateFCmpOEQ(lhs, rhs)
                               : builder_->CreateICmpEQ(lhs, rhs);
            return isFloat ? builder_->CreateFCmpONE(lhs, rhs)
                           : builder_->CreateICmpNE(lhs, rhs);
        }
        case TokenKind::AmpAmp:
            return builder_->CreateAnd(lhs, rhs);
        case TokenKind::PipePipe:
            return builder_->CreateOr(lhs, rhs);
        default:
            diag_.report(DiagLevel::Error, b->loc, "unsupported binary operator");
            return nullptr;
    }
}

} // namespace myc