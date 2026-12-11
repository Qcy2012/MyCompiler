#include "frontend/sema/sema.h"
#include "frontend/sema/types.h"

namespace myc {

bool Sema::analyze(const std::vector<DeclPtr>& decls) {
    collectFunctions(decls);
    if (diag_.hasError()) return false;

    for (auto& d : decls) {
        if (d->kind == Decl::Kind::Function) {
            checkFunction(*static_cast<FunctionDecl*>(d.get()));
        }
    }
    return !diag_.hasError();
}

void Sema::collectFunctions(const std::vector<DeclPtr>& decls) {
    for (auto& d : decls) {
        if (d->kind != Decl::Kind::Function) continue;
        auto* fn = static_cast<FunctionDecl*>(d.get());
        Symbol sym;
        sym.name = fn->name;
        sym.isFunction = true;
        sym.returnType = fn->returnType.kind;
        sym.loc = fn->loc;
        for (auto& p : fn->params) {
            sym.paramTypes.push_back(p.type.kind);
            if (p.type.kind == TypeRef::Kind::Unknown) {
                diag_.report(DiagLevel::Error, p.loc,
                             "parameter '" + p.name + "' needs a type annotation");
            }
        }
        if (!scopes_.current().declare(sym)) {
            diag_.report(DiagLevel::Error, fn->loc,
                         "redefinition of function '" + fn->name + "'");
        }
    }
}

void Sema::checkFunction(FunctionDecl& fn) {
    scopes_.push();
    // 参数作为局部符号
    for (auto& p : fn.params) {
        Symbol sym;
        sym.name = p.name;
        sym.type = p.type.kind;
        sym.loc = p.loc;
        if (!scopes_.current().declare(sym)) {
            diag_.report(DiagLevel::Error, p.loc,
                         "redefinition of parameter '" + p.name + "'");
        }
    }
    checkBlock(fn.body);

    // 检查函数体返回类型：简单规则——非 void 函数最后必须有 return
    if (fn.returnType.kind != TypeRef::Kind::Void) {
        bool hasReturn = false;
        for (auto& s : fn.body) {
            if (s->kind == Stmt::Kind::ReturnStmt) { hasReturn = true; break; }
        }
        if (!hasReturn) {
            diag_.report(DiagLevel::Warning, fn.loc,
                         "function '" + fn.name + "' may not return a value on all paths");
        }
    }
    scopes_.pop();
}

void Sema::checkBlock(const std::vector<StmtPtr>& body) {
    scopes_.push();
    for (auto& s : body) checkStmt(s.get());
    scopes_.pop();
}

void Sema::checkStmt(Stmt* s) {
    switch (s->kind) {
        case Stmt::Kind::LetStmt: {
            auto* l = static_cast<LetStmt*>(s);
            TypeRef::Kind initType = checkExpr(l->init.get());
            if (l->type.kind != TypeRef::Kind::Unknown) {
                // 有显式类型注解：要求 init 类型可赋值给它
                if (initType != l->type.kind &&
                    !(isNumericType(initType) && isNumericType(l->type.kind))) {
                    diag_.report(DiagLevel::Error, l->loc,
                                 "type mismatch in initialization of '" + l->name + "'");
                }
            } else {
                l->type.kind = initType;
            }
            Symbol sym;
            sym.name = l->name;
            sym.type = l->type.kind;
            sym.loc = l->loc;
            if (!scopes_.current().declare(sym)) {
                diag_.report(DiagLevel::Error, l->loc,
                             "redefinition of variable '" + l->name + "'");
            }
            break;
        }
        case Stmt::Kind::ReturnStmt: {
            auto* r = static_cast<ReturnStmt*>(s);
            if (r->value) checkExpr(r->value.get());
            break;
        }
        case Stmt::Kind::IfStmt: {
            auto* i = static_cast<IfStmt*>(s);
            TypeRef::Kind condType = checkExpr(i->cond.get());
            if (condType != TypeRef::Kind::Bool) {
                diag_.report(DiagLevel::Error, i->cond->loc,
                             "condition of 'if' must be bool");
            }
            checkBlock(i->thenBody);
            checkBlock(i->elseBody);
            break;
        }
        case Stmt::Kind::WhileStmt: {
            auto* w = static_cast<WhileStmt*>(s);
            TypeRef::Kind condType = checkExpr(w->cond.get());
            if (condType != TypeRef::Kind::Bool) {
                diag_.report(DiagLevel::Error, w->cond->loc,
                             "condition of 'while' must be bool");
            }
            checkBlock(w->body);
            break;
        }
        case Stmt::Kind::BlockStmt: {
            auto* b = static_cast<BlockStmt*>(s);
            checkBlock(b->body);
            break;
        }
        case Stmt::Kind::ExprStmt: {
            auto* e = static_cast<ExprStmt*>(s);
            checkExpr(e->expr.get());
            break;
        }
    }
}

TypeRef::Kind Sema::checkExpr(Expr* e) {
    if (!e) return TypeRef::Kind::Unknown;
    switch (e->kind) {
        case Expr::Kind::IntLit:
            e->type.kind = TypeRef::Kind::Int;
            return e->type.kind;
        case Expr::Kind::FloatLit:
            e->type.kind = TypeRef::Kind::Float;
            return e->type.kind;
        case Expr::Kind::BoolLit:
            e->type.kind = TypeRef::Kind::Bool;
            return e->type.kind;
        case Expr::Kind::StringLit:
            // 字符串暂不纳入类型系统
            e->type.kind = TypeRef::Kind::Unknown;
            diag_.report(DiagLevel::Error, e->loc,
                         "string literals are not supported yet");
            return TypeRef::Kind::Unknown;
        case Expr::Kind::Ident: {
            auto* id = static_cast<IdentExpr*>(e);
            const Symbol* sym = scopes_.lookup(id->name);
            if (!sym) {
                diag_.report(DiagLevel::Error, id->loc,
                             "use of undeclared identifier '" + id->name + "'");
                e->type.kind = TypeRef::Kind::Unknown;
                return e->type.kind;
            }
            e->type.kind = sym->type;
            return e->type.kind;
        }
        case Expr::Kind::Unary: {
            auto* u = static_cast<UnaryExpr*>(e);
            TypeRef::Kind operand = checkExpr(u->operand.get());
            if (u->op == TokenKind::Minus && isNumericType(operand)) {
                e->type.kind = operand;
            } else {
                diag_.report(DiagLevel::Error, u->loc,
                             "invalid operand type for unary operator");
                e->type.kind = TypeRef::Kind::Unknown;
            }
            return e->type.kind;
        }
        case Expr::Kind::Binary: {
            auto* b = static_cast<BinaryExpr*>(e);
            TypeRef::Kind lhs = checkExpr(b->lhs.get());
            TypeRef::Kind rhs = checkExpr(b->rhs.get());
            TypeRef::Kind result = binaryResultType(b->op, lhs, rhs);
            if (result == TypeRef::Kind::Unknown) {
                diag_.report(DiagLevel::Error, b->loc,
                             "invalid operand types for binary operator '" +
                             std::string(tokenKindName(b->op)) + "'");
            }
            e->type.kind = result;
            return result;
        }
        case Expr::Kind::Call: {
            auto* c = static_cast<CallExpr*>(e);
            return checkCall(c);
        }
    }
    return TypeRef::Kind::Unknown;
}

TypeRef::Kind Sema::checkCall(CallExpr* call) {
    const Symbol* sym = scopes_.lookup(call->callee);
    if (!sym || !sym->isFunction) {
        diag_.report(DiagLevel::Error, call->loc,
                     "'" + call->callee + "' is not a function");
        call->type.kind = TypeRef::Kind::Unknown;
        return call->type.kind;
    }
    if (call->args.size() != sym->paramTypes.size()) {
        diag_.report(DiagLevel::Error, call->loc,
                     "function '" + call->callee + "' expects " +
                     std::to_string(sym->paramTypes.size()) + " argument(s), got " +
                     std::to_string(call->args.size()));
    } else {
        for (size_t i = 0; i < call->args.size(); ++i) {
            TypeRef::Kind at = checkExpr(call->args[i].get());
            TypeRef::Kind pt = sym->paramTypes[i];
            if (at != pt && !(isNumericType(at) && isNumericType(pt))) {
                diag_.report(DiagLevel::Error, call->args[i]->loc,
                             "argument " + std::to_string(i + 1) +
                             " type mismatch in call to '" + call->callee + "'");
            }
        }
    }
    call->type.kind = sym->returnType;
    return call->type.kind;
}

} // namespace myc