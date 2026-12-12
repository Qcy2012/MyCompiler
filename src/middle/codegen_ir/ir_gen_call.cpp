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
    for (auto& a : c->args) {
        llvm::Value* v = genExpr(a.get());
        if (!v) return nullptr;
        args.push_back(v);
    }

    return builder_->CreateCall(callee, args);
}

} // namespace myc