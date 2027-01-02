#pragma once

#include "frontend/lexer/token.h"
#include "frontend/parser/ast.h"
#include "support/diagnostics.h"

#include <vector>

namespace myc {

class Parser {
public:
    Parser(std::vector<Token> tokens, Diagnostics& diag);
    std::vector<DeclPtr> parseProgram();

private:
    const Token& peek(size_t ahead = 0) const;
    const Token& previous() const;
    bool check(TokenKind k) const;
    bool match(TokenKind k);
    Token advance();
    const Token& expect(TokenKind k, const char* what);

    DeclPtr parseDecl();
    DeclPtr parseFunctionDecl();
    DeclPtr parseExternDecl();
    TypeRef parseType();

    StmtPtr parseStmt();
    std::vector<StmtPtr> parseBlock();
    StmtPtr parseLetStmt();
    StmtPtr parseAssignStmt();
    StmtPtr parseReturnStmt();
    StmtPtr parseIfStmt();
    StmtPtr parseWhileStmt();
    StmtPtr parseExprStmt();
    StmtPtr parseForStmt();

    ExprPtr parseExpr(int minPrec = 0);
    ExprPtr parseUnary();
    ExprPtr parsePrimary();
    ExprPtr parseCallSuffix(ExprPtr base);

    std::vector<Token> tokens_;
    size_t pos_ = 0;
    Diagnostics& diag_;
};

} // namespace myc