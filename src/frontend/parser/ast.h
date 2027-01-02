#pragma once

#include "frontend/lexer/token.h"
#include "support/source_manager.h"

#include <cstdint>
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

struct TypeRef {
    enum class Kind { Int, Float, Bool, Void, String, Unknown } kind = Kind::Unknown;
    SourceLocation loc;
};

struct Expr {
    enum class Kind {
        IntLit, FloatLit, StringLit, BoolLit,
        Ident, Binary, Unary, Call,
    };
    Kind kind;
    SourceLocation loc;
    TypeRef type;
    explicit Expr(Kind k, SourceLocation l) : kind(k), loc(l) {}
    virtual ~Expr() = default;
};

struct IntLitExpr : Expr {
    int64_t value;
    IntLitExpr(SourceLocation l, int64_t v) : Expr(Kind::IntLit, l), value(v) {}
};

struct FloatLitExpr : Expr {
    double value;
    FloatLitExpr(SourceLocation l, double v) : Expr(Kind::FloatLit, l), value(v) {}
};

struct StringLitExpr : Expr {
    std::string value;
    StringLitExpr(SourceLocation l, std::string v)
        : Expr(Kind::StringLit, l), value(std::move(v)) {}
};

struct BoolLitExpr : Expr {
    bool value;
    BoolLitExpr(SourceLocation l, bool v) : Expr(Kind::BoolLit, l), value(v) {}
};

struct IdentExpr : Expr {
    std::string name;
    IdentExpr(SourceLocation l, std::string n)
        : Expr(Kind::Ident, l), name(std::move(n)) {}
};

struct BinaryExpr : Expr {
    TokenKind op;
    ExprPtr lhs, rhs;
    BinaryExpr(SourceLocation l, TokenKind o, ExprPtr a, ExprPtr b)
        : Expr(Kind::Binary, l), op(o), lhs(std::move(a)), rhs(std::move(b)) {}
};

struct UnaryExpr : Expr {
    TokenKind op;
    ExprPtr operand;
    UnaryExpr(SourceLocation l, TokenKind o, ExprPtr e)
        : Expr(Kind::Unary, l), op(o), operand(std::move(e)) {}
};

struct CallExpr : Expr {
    std::string callee;
    std::vector<ExprPtr> args;
    CallExpr(SourceLocation l, std::string c)
        : Expr(Kind::Call, l), callee(std::move(c)) {}
};

struct Stmt {
    enum class Kind {
        ExprStmt, LetStmt, AssignStmt, ReturnStmt, IfStmt, WhileStmt, BlockStmt,
        BreakStmt, ContinueStmt, ForStmt,
    };
    Kind kind;
    SourceLocation loc;
    explicit Stmt(Kind k, SourceLocation l) : kind(k), loc(l) {}
    virtual ~Stmt() = default;
};

struct ExprStmt : Stmt {
    ExprPtr expr;
    ExprStmt(SourceLocation l, ExprPtr e)
        : Stmt(Kind::ExprStmt, l), expr(std::move(e)) {}
};

struct LetStmt : Stmt {
    std::string name;
    TypeRef type;
    ExprPtr init;
    LetStmt(SourceLocation l, std::string n, TypeRef t, ExprPtr e)
        : Stmt(Kind::LetStmt, l), name(std::move(n)), type(t), init(std::move(e)) {}
};

struct AssignStmt : Stmt {
    std::string name;
    ExprPtr value;
    AssignStmt(SourceLocation l, std::string n, ExprPtr v)
        : Stmt(Kind::AssignStmt, l), name(std::move(n)), value(std::move(v)) {}
};

struct ReturnStmt : Stmt {
    ExprPtr value;
    ReturnStmt(SourceLocation l, ExprPtr v)
        : Stmt(Kind::ReturnStmt, l), value(std::move(v)) {}
};

struct IfStmt : Stmt {
    ExprPtr cond;
    std::vector<StmtPtr> thenBody;
    std::vector<StmtPtr> elseBody;
    IfStmt(SourceLocation l) : Stmt(Kind::IfStmt, l) {}
};

struct WhileStmt : Stmt {
    ExprPtr cond;
    std::vector<StmtPtr> body;
    WhileStmt(SourceLocation l) : Stmt(Kind::WhileStmt, l) {}
};

struct BlockStmt : Stmt {
    std::vector<StmtPtr> body;
    BlockStmt(SourceLocation l) : Stmt(Kind::BlockStmt, l) {}
};

struct BreakStmt : Stmt {
    explicit BreakStmt(SourceLocation l) : Stmt(Kind::BreakStmt, l) {}
};

struct ContinueStmt : Stmt {
    explicit ContinueStmt(SourceLocation l) : Stmt(Kind::ContinueStmt, l) {}
};

struct ForStmt : Stmt {
    StmtPtr init;        // 可空：LetStmt 或 AssignStmt
    ExprPtr cond;        // 可空：空表示永真
    StmtPtr update;      // 可空：AssignStmt
    std::vector<StmtPtr> body;
    ForStmt(SourceLocation l) : Stmt(Kind::ForStmt, l) {}
};

struct Param {
    std::string name;
    TypeRef type;
    SourceLocation loc;
};

struct Decl {
    enum class Kind { Function, ExternFunction };
    Kind kind;
    SourceLocation loc;
    explicit Decl(Kind k, SourceLocation l) : kind(k), loc(l) {}
    virtual ~Decl() = default;
};

struct FunctionDecl : Decl {
    std::string name;
    std::vector<Param> params;
    TypeRef returnType;
    std::vector<StmtPtr> body;
    FunctionDecl(SourceLocation l, std::string n)
        : Decl(Kind::Function, l), name(std::move(n)) {}
};

struct ExternFunctionDecl : Decl {
    std::string name;
    std::vector<Param> params;
    TypeRef returnType;
    bool isVariadic = false;
    ExternFunctionDecl(SourceLocation l, std::string n)
        : Decl(Kind::ExternFunction, l), name(std::move(n)) {}
};

} // namespace myc