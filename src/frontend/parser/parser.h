#pragma once

#include "frontend/lexer/token.h"
#include "frontend/parser/ast.h"
#include "support/diagnostics.h"

#include <vector>

namespace myc {

class Parser {
public:
    Parser(std::vector<Token> tokens, Diagnostics& diag);

    // 解析整个程序：一串顶层声明
    std::vector<DeclPtr> parseProgram();

private:
    // token 游标操作
    const Token& peek(size_t ahead = 0) const;
    const Token& previous() const;
    bool check(TokenKind k) const;
    bool match(TokenKind k);
    Token advance();
    const Token& expect(TokenKind k, const char* what);

    // 声明
    DeclPtr parseDecl();
    DeclPtr parseFunctionDecl();
    TypeRef parseType();

    // 语句
    StmtPtr parseStmt();
    std::vector<StmtPtr> parseBlock();
    StmtPtr parseLetStmt();
    StmtPtr parseReturnStmt();
    StmtPtr parseIfStmt();
    StmtPtr parseWhileStmt();
    StmtPtr parseExprStmt();

    // 表达式（Pratt，在 expr_parser.cpp 中实现）
    ExprPtr parseExpr(int minPrec = 0);
    ExprPtr parseUnary();
    ExprPtr parsePrimary();
    ExprPtr parseCallSuffix(ExprPtr base);

    std::vector<Token> tokens_;
    size_t pos_ = 0;
    Diagnostics& diag_;
};

} // namespace myc