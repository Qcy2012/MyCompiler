#include "frontend/parser/parser.h"

namespace myc {

Parser::Parser(std::vector<Token> tokens, Diagnostics& diag)
    : tokens_(std::move(tokens)), diag_(diag) {}

const Token& Parser::peek(size_t ahead) const {
    size_t i = pos_ + ahead;
    if (i >= tokens_.size()) return tokens_.back();  // 一定是 EndOfFile
    return tokens_[i];
}

const Token& Parser::previous() const {
    return pos_ > 0 ? tokens_[pos_ - 1] : tokens_[0];
}

bool Parser::check(TokenKind k) const { return peek().kind == k; }

bool Parser::match(TokenKind k) {
    if (check(k)) { ++pos_; return true; }
    return false;
}

Token Parser::advance() {
    Token t = peek();
    if (pos_ + 1 < tokens_.size()) ++pos_;
    return t;
}

const Token& Parser::expect(TokenKind k, const char* what) {
    if (check(k)) { ++pos_; return previous(); }
    diag_.report(DiagLevel::Error, peek().loc,
                 std::string("expected ") + what + ", got '" +
                 tokenKindName(peek().kind) + "'");
    // 不前进，让调用方继续；错误恢复靠上层检查 diag_.hasError()
    return peek();
}

// ---------- 类型 ----------

TypeRef Parser::parseType() {
    TypeRef t;
    t.loc = peek().loc;
    switch (peek().kind) {
        case TokenKind::KwInt:   t.kind = TypeRef::Kind::Int;   break;
        case TokenKind::KwFloat: t.kind = TypeRef::Kind::Float; break;
        case TokenKind::KwBool:  t.kind = TypeRef::Kind::Bool;  break;
        default:
            diag_.report(DiagLevel::Error, peek().loc,
                         "expected type name (int/float/bool)");
            t.kind = TypeRef::Kind::Unknown;
            return t;
    }
    advance();
    return t;
}

// ---------- 声明 ----------

std::vector<DeclPtr> Parser::parseProgram() {
    std::vector<DeclPtr> decls;
    while (!check(TokenKind::EndOfFile)) {
        auto d = parseDecl();
        if (d) decls.push_back(std::move(d));
        else advance();  // 错误恢复：跳过无法识别的 token
    }
    return decls;
}

DeclPtr Parser::parseDecl() {
    if (check(TokenKind::KwFn)) return parseFunctionDecl();
    diag_.report(DiagLevel::Error, peek().loc,
                 "expected function declaration at top level");
    return nullptr;
}

DeclPtr Parser::parseFunctionDecl() {
    advance();  // 吃掉 'fn'
    if (!check(TokenKind::Ident)) {
        diag_.report(DiagLevel::Error, peek().loc,
                     "expected function name after 'fn'");
        return nullptr;
    }
    Token nameTok = advance();
    auto fn = std::make_unique<FunctionDecl>(nameTok.loc, nameTok.text);

    expect(TokenKind::LParen, "'('");
    if (!check(TokenKind::RParen)) {
        do {
            if (check(TokenKind::Ident)) {
                Token p = advance();
                Param param;
                param.loc = p.loc;
                param.name = p.text;
                param.type = TypeRef{TypeRef::Kind::Unknown, p.loc};
                if (match(TokenKind::Colon)) {
                    param.type = parseType();
                }
                fn->params.push_back(std::move(param));
            } else {
                diag_.report(DiagLevel::Error, peek().loc,
                             "expected parameter name");
                break;
            }
        } while (match(TokenKind::Comma));
    }
    expect(TokenKind::RParen, "')'");

    if (match(TokenKind::Arrow)) {
        fn->returnType = parseType();
    } else {
        fn->returnType = TypeRef{TypeRef::Kind::Void, nameTok.loc};
    }

    fn->body = parseBlock();
    return fn;
}

// ---------- 语句 ----------

std::vector<StmtPtr> Parser::parseBlock() {
    std::vector<StmtPtr> body;
    if (!check(TokenKind::LBrace)) {
        diag_.report(DiagLevel::Error, peek().loc, "expected '{'");
        return body;
    }
    advance();  // '{'
    while (!check(TokenKind::RBrace) && !check(TokenKind::EndOfFile)) {
        auto s = parseStmt();
        if (s) body.push_back(std::move(s));
        else advance();  // 恢复
    }
    expect(TokenKind::RBrace, "'}'");
    return body;
}

StmtPtr Parser::parseStmt() {
    switch (peek().kind) {
        case TokenKind::KwLet:    return parseLetStmt();
        case TokenKind::KwReturn: return parseReturnStmt();
        case TokenKind::KwIf:     return parseIfStmt();
        case TokenKind::KwWhile:  return parseWhileStmt();
        case TokenKind::LBrace: {
            auto loc = peek().loc;
            auto blk = std::make_unique<BlockStmt>(loc);
            blk->body = parseBlock();
            return blk;
        }
        default: return parseExprStmt();
    }
}

StmtPtr Parser::parseLetStmt() {
    Token kw = advance();  // 'let'
    if (!check(TokenKind::Ident)) {
        diag_.report(DiagLevel::Error, peek().loc, "expected variable name");
        return nullptr;
    }
    Token name = advance();
    TypeRef type{TypeRef::Kind::Unknown, name.loc};
    if (match(TokenKind::Colon)) {
        type = parseType();
    }
    expect(TokenKind::Assign, "'='");
    auto init = parseExpr();
    expect(TokenKind::Semicolon, "';'");
    return std::make_unique<LetStmt>(kw.loc, name.text, type, std::move(init));
}

StmtPtr Parser::parseReturnStmt() {
    Token kw = advance();  // 'return'
    ExprPtr value;
    if (!check(TokenKind::Semicolon)) value = parseExpr();
    expect(TokenKind::Semicolon, "';'");
    return std::make_unique<ReturnStmt>(kw.loc, std::move(value));
}

StmtPtr Parser::parseIfStmt() {
    Token kw = advance();  // 'if'
    auto s = std::make_unique<IfStmt>(kw.loc);
    expect(TokenKind::LParen, "'('");
    s->cond = parseExpr();
    expect(TokenKind::RParen, "')'");
    s->thenBody = parseBlock();
    if (match(TokenKind::KwElse)) s->elseBody = parseBlock();
    return s;
}

StmtPtr Parser::parseWhileStmt() {
    Token kw = advance();  // 'while'
    auto s = std::make_unique<WhileStmt>(kw.loc);
    expect(TokenKind::LParen, "'('");
    s->cond = parseExpr();
    expect(TokenKind::RParen, "')'");
    s->body = parseBlock();
    return s;
}

StmtPtr Parser::parseExprStmt() {
    auto loc = peek().loc;
    auto expr = parseExpr();
    expect(TokenKind::Semicolon, "';'");
    return std::make_unique<ExprStmt>(loc, std::move(expr));
}

} // namespace myc