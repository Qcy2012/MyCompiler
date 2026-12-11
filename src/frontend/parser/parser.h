#pragma once
#include "ast.h"
#include "lexer/token.h"
#include "support/diagnostics.h"
#include <vector>

namespace myc {

class Parser {
public:
    Parser(std::vector<Token> tokens, Diagnostics& diag);
    std::vector<DeclPtr> parseProgram();
private:
    const Token& peek(int ahead = 0) const;
    bool check(TokenKind k) const;
    bool match(TokenKind k);
    Token advance();
    void expect(TokenKind k, const char* what);

    // 声明/语句
    DeclPtr parseDecl();
    StmtPtr parseStmt();
    StmtPtr parseBlock();
    // 表达式（Pratt）
    ExprPtr parseExpr(int minPrec = 0);
    ExprPtr parsePrimary();
    ExprPtr parseUnary();

    std::vector<Token> tokens_;
    size_t pos_ = 0;
    Diagnostics& diag_;
};

} // namespace myc