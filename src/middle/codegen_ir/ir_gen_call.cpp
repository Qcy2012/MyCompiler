#include "middle/codegen_ir/ir_gen.h"

#include <llvm/IR/Function.h>

namespace myc {

llvm::Value* IRGen::genCall(CallExpr* c) {
    llvm::Function* callee = module_->getFunction(c->callee);
    if (!callee) {
        diag_.report(DiagLevel::Error, c->loc,
                     "unknown function in IR gen: " + c->callee);
        return nullptr;
    }

    std::vector<llvm::Value*> args;
    auto argIt = callee->arg_begin();
    bool fixedDone = false;
    for (auto& a : c->args) {
        llvm::Value* v = genExpr(a.get());
        if (!v) return nullptr;
        if (!fixedDone && argIt != callee->arg_end()) {
            llvm::Type* expected = argIt->getType();
            if (expected->isFloatingPointTy() && !v->getType()->isFloatingPointTy())
                v = builder_->CreateSIToFP(v, expected);
            else if (expected->isIntegerTy() && v->getType()->isFloatingPointTy())
                v = builder_->CreateFPToSI(v, expected);
            ++argIt;
            if (argIt == callee->arg_end() && !callee->isVarArg()) fixedDone = true;
        }
        args.push_back(v);
    }
    return builder_->CreateCall(callee, args);
}

} // namespace myc