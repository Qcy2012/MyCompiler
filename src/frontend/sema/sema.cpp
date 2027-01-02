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
        if (d->kind == Decl::Kind::Function) {
            auto* fn = static_cast<FunctionDecl*>(d.get());
            Symbol sym;
            sym.name = fn->name;
            sym.isFunction = true;
            sym.returnType = fn->returnType.kind;
            sym.loc = fn->loc;
            for (auto& p : fn->params) {
                sym.paramTypes.push_back(p.type.kind);
                if (p.type.kind == TypeRef::Kind::Unknown)
                    diag_.report(DiagLevel::Error, p.loc,
                                 "parameter '" + p.name + "' needs a type annotation");
            }
            if (!scopes_.current().declare(sym))
                diag_.report(DiagLevel::Error, fn->loc,
                             "redefinition of function '" + fn->name + "'");
        } else if (d->kind == Decl::Kind::ExternFunction) {
            auto* fn = static_cast<ExternFunctionDecl*>(d.get());
            Symbol sym;
            sym.name = fn->name;
            sym.isFunction = true;
            sym.returnType = fn->returnType.kind;
            sym.loc = fn->loc;
            sym.isVariadic = fn->isVariadic;
            for (auto& p : fn->params) {
                sym.paramTypes.push_back(p.type.kind);
                if (p.type.kind == TypeRef::Kind::Unknown)
                    diag_.report(DiagLevel::Error, p.loc,
                                 "parameter '" + p.name + "' needs a type annotation");
            }
            if (!scopes_.current().declare(sym))
                diag_.report(DiagLevel::Error, fn->loc,
                             "redefinition of function '" + fn->name + "'");
        }
    }
}

void Sema::checkFunction(FunctionDecl& fn) {
    scopes_.push();
    for (auto& p : fn.params) {
        Symbol sym;
        sym.name = p.name;
        sym.type = p.type.kind;
        sym.loc = p.loc;
        if (!scopes_.current().declare(sym))
            diag_.report(DiagLevel::Error, p.loc,
                         "redefinition of parameter '" + p.name + "'");
    }
    checkBlock(fn.body);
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
            if (!scopes_.current().declare(sym))
                diag_.report(DiagLevel::Error, l->loc,
                             "redefinition of variable '" + l->name + "'");
            break;
        }
        case Stmt::Kind::AssignStmt: {
            auto* a = static_cast<AssignStmt*>(s);
            const Symbol* sym = scopes_.lookup(a->name);
            if (!sym) {
                diag_.report(DiagLevel::Error, a->loc,
                             "assignment to undeclared variable '" + a->name + "'");
                checkExpr(a->value.get());
                break;
            }
            if (sym->isFunction) {
                diag_.report(DiagLevel::Error, a->loc,
                             "cannot assign to function '" + a->name + "'");
                checkExpr(a->value.get());
                break;
            }
            TypeRef::Kind valType = checkExpr(a->value.get());
            if (valType != sym->type &&
                !(isNumericType(valType) && isNumericType(sym->type))) {
                diag_.report(DiagLevel::Error, a->loc,
                             "type mismatch in assignment to '" + a->name + "'");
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
            if (condType != TypeRef::Kind::Bool)
                diag_.report(DiagLevel::Error, i->cond->loc,
                             "condition of 'if' must be bool");
            checkBlock(i->thenBody);
            checkBlock(i->elseBody);
            break;
        }
        case Stmt::Kind::WhileStmt: {
            auto* w = static_cast<WhileStmt*>(s);
            TypeRef::Kind condType = checkExpr(w->cond.get());
            if (condType != TypeRef::Kind::Bool)
                diag_.report(DiagLevel::Error, w->cond->loc,
                             "condition of 'while' must be bool");
            ++loopDepth_;
            checkBlock(w->body);
            --loopDepth_;
            break;
        }
        case Stmt::Kind::ForStmt: {
            auto* f = static_cast<ForStmt*>(s);
            scopes_.push();
            if (f->init) checkStmt(f->init.get());
            if (f->cond) {
                TypeRef::Kind ct = checkExpr(f->cond.get());
                if (ct != TypeRef::Kind::Bool)
                    diag_.report(DiagLevel::Error, f->cond->loc,
                                 "condition of 'for' must be bool");
            }
            if (f->update) checkStmt(f->update.get());
            ++loopDepth_;
            checkBlock(f->body);
            --loopDepth_;
            scopes_.pop();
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
        case Stmt::Kind::BreakStmt: {
            if (loopDepth_ == 0)
                diag_.report(DiagLevel::Error, s->loc, "'break' outside loop");
            break;
        }
        case Stmt::Kind::ContinueStmt: {
            if (loopDepth_ == 0)
                diag_.report(DiagLevel::Error, s->loc, "'continue' outside loop");
            break;
        }
    }
}

TypeRef::Kind Sema::checkExpr(Expr* e) {
    if (!e) return TypeRef::Kind::Unknown;
    switch (e->kind) {
        case Expr::Kind::IntLit:   e->type.kind = TypeRef::Kind::Int; return e->type.kind;
        case Expr::Kind::FloatLit: e->type.kind = TypeRef::Kind::Float; return e->type.kind;
        case Expr::Kind::BoolLit:  e->type.kind = TypeRef::Kind::Bool; return e->type.kind;
        case Expr::Kind::StringLit:
            e->type.kind = TypeRef::Kind::String;
            return e->type.kind;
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
            if (u->op == TokenKind::Minus && isNumericType(operand)) e->type.kind = operand;
            else {
                diag_.report(DiagLevel::Error, u->loc, "invalid operand type for unary operator");
                e->type.kind = TypeRef::Kind::Unknown;
            }
            return e->type.kind;
        }
        case Expr::Kind::Binary: {
            auto* b = static_cast<BinaryExpr*>(e);
            TypeRef::Kind lhs = checkExpr(b->lhs.get());
            TypeRef::Kind rhs = checkExpr(b->rhs.get());
            TypeRef::Kind result = binaryResultType(b->op, lhs, rhs);
            if (result == TypeRef::Kind::Unknown)
                diag_.report(DiagLevel::Error, b->loc,
                             "invalid operand types for binary operator '" +
                             std::string(tokenKindName(b->op)) + "'");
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
    size_t fixed = sym->paramTypes.size();
    bool countOk = sym->isVariadic ? (call->args.size() >= fixed)
                                   : (call->args.size() == fixed);
    if (!countOk) {
        diag_.report(DiagLevel::Error, call->loc,
                     "function '" + call->callee + "' expects " +
                     std::to_string(fixed) + (sym->isVariadic ? "+" : "") +
                     " argument(s), got " + std::to_string(call->args.size()));
    } else {
        size_t checkN = sym->isVariadic ? fixed : call->args.size();
        for (size_t i = 0; i < checkN; ++i) {
            TypeRef::Kind at = checkExpr(call->args[i].get());
            TypeRef::Kind pt = sym->paramTypes[i];
            if (at != pt && !(isNumericType(at) && isNumericType(pt))) {
                diag_.report(DiagLevel::Error, call->args[i]->loc,
                             "argument " + std::to_string(i + 1) +
                             " type mismatch in call to '" + call->callee + "'");
            }
        }
        // 变参部分仍需 checkExpr（推导类型）
        for (size_t i = fixed; i < call->args.size(); ++i)
            checkExpr(call->args[i].get());
    }
    call->type.kind = sym->returnType;
    return call->type.kind;
}

} // namespace myc