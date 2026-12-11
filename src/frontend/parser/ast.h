#pragma once
#include "support/source_manager.h"
#include <memory>
#include <string>
#include <vector>

namespace myc {

struct Expr;
struct Stmt;
struct Decl;
using ExprPtr = std::unique_ptr<Expr>;
using StmtPtr = std::unique_ptr<Stmt>;
using DeclPtr = std::unique_ptr<Decl>;

struct Expr {
    enum class Kind { IntLit, FloatLit, StringLit, Ident, Binary, Unary, Call } kind;
    SourceLocation loc;
    virtual ~Expr() = default;
};
// 具体节点：IntLitExpr, BinaryExpr, CallExpr ... 各自继承 Expr

struct Stmt {
    enum class Kind { ExprStmt, Return, If, While, Block } kind;
    SourceLocation loc;
    virtual ~Stmt() = default;
};

struct Decl {
    enum class Kind { Function, Var } kind;
    SourceLocation loc;
    virtual ~Decl() = default;
};

} // namespace myc