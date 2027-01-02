#include "frontend/parser/parser.h"

namespace myc {

Parser::Parser(std::vector<Token> tokens, Diagnostics& diag)
    : tokens_(std::move(tokens)), diag_(diag) {}

const Token& Parser::peek(size_t ahead) const {
    size_t i = pos_ + ahead;
    if (i >= tokens_.size()) return tokens_.back();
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
    return peek();
}

TypeRef Parser::parseType() {
    TypeRef t;
    t.loc = peek().loc;
    switch (peek().kind) {
        case TokenKind::KwInt:    t.kind = TypeRef::Kind::Int;    break;
        case TokenKind::KwFloat:  t.kind = TypeRef::Kind::Float;  break;
        case TokenKind::KwBool:   t.kind = TypeRef::Kind::Bool;   break;
        case TokenKind::KwString: t.kind = TypeRef::Kind::String; break;
        case TokenKind::KwVoid:   t.kind = TypeRef::Kind::Void;   break;
        default:
            diag_.report(DiagLevel::Error, peek().loc,
                         "expected type name (int/float/bool/string/void)");
            t.kind = TypeRef::Kind::Unknown;
            return t;
    }
    advance();
    return t;
}

std::vector<DeclPtr> Parser::parseProgram() {
    std::vector<DeclPtr> decls;
    while (!check(TokenKind::EndOfFile)) {
        auto d = parseDecl();
        if (d) decls.push_back(std::move(d));
        else advance();
    }
    return decls;
}

DeclPtr Parser::parseDecl() {
    if (check(TokenKind::KwFn)) return parseFunctionDecl();
    if (check(TokenKind::KwExtern)) return parseExternDecl();
    diag_.report(DiagLevel::Error, peek().loc,
                 "expected 'fn' or 'extern' at top level");
    return nullptr;
}

DeclPtr Parser::parseFunctionDecl() {
    advance();  // fn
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
                if (match(TokenKind::Colon)) param.type = parseType();
                fn->params.push_back(std::move(param));
            } else {
                diag_.report(DiagLevel::Error, peek().loc, "expected parameter name");
                break;
            }
        } while (match(TokenKind::Comma));
    }
    expect(TokenKind::RParen, "')'");

    if (match(TokenKind::Arrow)) fn->returnType = parseType();
    else fn->returnType = TypeRef{TypeRef::Kind::Void, nameTok.loc};

    fn->body = parseBlock();
    return fn;
}

DeclPtr Parser::parseExternDecl() {
    advance();  // extern
    if (!check(TokenKind::KwFn)) {
        diag_.report(DiagLevel::Error, peek().loc,
                     "expected 'fn' after 'extern'");
        return nullptr;
    }
    advance();  // fn
    if (!check(TokenKind::Ident)) {
        diag_.report(DiagLevel::Error, peek().loc, "expected function name");
        return nullptr;
    }
    Token nameTok = advance();
    auto fn = std::make_unique<ExternFunctionDecl>(nameTok.loc, nameTok.text);

    expect(TokenKind::LParen, "'('");
    if (!check(TokenKind::RParen)) {
        while (true) {
            if (match(TokenKind::Ellipsis)) {
                fn->isVariadic = true;
                break;
            }
            if (check(TokenKind::Ident)) {
                Token p = advance();
                Param param;
                param.loc = p.loc;
                param.name = p.text;
                param.type = TypeRef{TypeRef::Kind::Unknown, p.loc};
                if (match(TokenKind::Colon)) param.type = parseType();
                fn->params.push_back(std::move(param));
            } else {
                diag_.report(DiagLevel::Error, peek().loc, "expected parameter name");
                break;
            }
            if (!match(TokenKind::Comma)) break;
        }
    }
    expect(TokenKind::RParen, "')'");

    if (match(TokenKind::Arrow)) fn->returnType = parseType();
    else fn->returnType = TypeRef{TypeRef::Kind::Void, nameTok.loc};

    expect(TokenKind::Semicolon, "';'");
    return fn;
}

std::vector<StmtPtr> Parser::parseBlock() {
    std::vector<StmtPtr> body;
    if (!check(TokenKind::LBrace)) {
        diag_.report(DiagLevel::Error, peek().loc, "expected '{'");
        return body;
    }
    advance();
    while (!check(TokenKind::RBrace) && !check(TokenKind::EndOfFile)) {
        auto s = parseStmt();
        if (s) body.push_back(std::move(s));
        else advance();
    }
    expect(TokenKind::RBrace, "'}'");
    return body;
}

StmtPtr Parser::parseStmt() {
    switch (peek().kind) {
        case TokenKind::KwLet:      return parseLetStmt();
        case TokenKind::KwReturn:   return parseReturnStmt();
        case TokenKind::KwIf:       return parseIfStmt();
        case TokenKind::KwWhile:    return parseWhileStmt();
        case TokenKind::KwFor:      return parseForStmt();
        case TokenKind::KwBreak: {
            Token kw = advance();
            expect(TokenKind::Semicolon, "';'");
            return std::make_unique<BreakStmt>(kw.loc);
        }
        case TokenKind::KwContinue: {
            Token kw = advance();
            expect(TokenKind::Semicolon, "';'");
            return std::make_unique<ContinueStmt>(kw.loc);
        }
        case TokenKind::LBrace: {
            auto loc = peek().loc;
            auto blk = std::make_unique<BlockStmt>(loc);
            blk->body = parseBlock();
            return blk;
        }
        default:
            if (check(TokenKind::Ident) && peek(1).kind == TokenKind::Assign)
                return parseAssignStmt();
            return parseExprStmt();
    }
}

StmtPtr Parser::parseLetStmt() {
    Token kw = advance();
    if (!check(TokenKind::Ident)) {
        diag_.report(DiagLevel::Error, peek().loc, "expected variable name");
        return nullptr;
    }
    Token name = advance();
    TypeRef type{TypeRef::Kind::Unknown, name.loc};
    if (match(TokenKind::Colon)) type = parseType();
    expect(TokenKind::Assign, "'='");
    auto init = parseExpr();
    expect(TokenKind::Semicolon, "';'");
    return std::make_unique<LetStmt>(kw.loc, name.text, type, std::move(init));
}

StmtPtr Parser::parseAssignStmt() {
    Token name = advance();
    Token op = advance();
    auto value = parseExpr();
    expect(TokenKind::Semicolon, "';'");
    return std::make_unique<AssignStmt>(op.loc, name.text, std::move(value));
}

StmtPtr Parser::parseReturnStmt() {
    Token kw = advance();
    ExprPtr value;
    if (!check(TokenKind::Semicolon)) value = parseExpr();
    expect(TokenKind::Semicolon, "';'");
    return std::make_unique<ReturnStmt>(kw.loc, std::move(value));
}

StmtPtr Parser::parseIfStmt() {
    Token kw = advance();
    auto s = std::make_unique<IfStmt>(kw.loc);
    expect(TokenKind::LParen, "'('");
    s->cond = parseExpr();
    expect(TokenKind::RParen, "')'");
    s->thenBody = parseBlock();
    if (match(TokenKind::KwElse)) s->elseBody = parseBlock();
    return s;
}

StmtPtr Parser::parseWhileStmt() {
    Token kw = advance();
    auto s = std::make_unique<WhileStmt>(kw.loc);
    expect(TokenKind::LParen, "'('");
    s->cond = parseExpr();
    expect(TokenKind::RParen, "')'");
    s->body = parseBlock();
    return s;
}

StmtPtr Parser::parseForStmt() {
    Token kw = advance();  // for
    auto s = std::make_unique<ForStmt>(kw.loc);
    expect(TokenKind::LParen, "'('");

    // init
    if (!check(TokenKind::Semicolon)) {
        if (check(TokenKind::KwLet)) {
            Token letKw = advance();
            if (!check(TokenKind::Ident)) {
                diag_.report(DiagLevel::Error, peek().loc, "expected variable name");
            } else {
                Token name = advance();
                TypeRef type{TypeRef::Kind::Unknown, name.loc};
                if (match(TokenKind::Colon)) type = parseType();
                expect(TokenKind::Assign, "'='");
                auto init = parseExpr();
                s->init = std::make_unique<LetStmt>(letKw.loc, name.text, type, std::move(init));
            }
        } else if (check(TokenKind::Ident) && peek(1).kind == TokenKind::Assign) {
            Token name = advance();
            Token op = advance();
            auto value = parseExpr();
            s->init = std::make_unique<AssignStmt>(op.loc, name.text, std::move(value));
        }
    }
    expect(TokenKind::Semicolon, "';'");

    // cond
    if (!check(TokenKind::Semicolon)) {
        s->cond = parseExpr();
    }
    expect(TokenKind::Semicolon, "';'");

    // update
    if (!check(TokenKind::RParen)) {
        if (check(TokenKind::Ident) && peek(1).kind == TokenKind::Assign) {
            Token name = advance();
            Token op = advance();
            auto value = parseExpr();
            s->update = std::make_unique<AssignStmt>(op.loc, name.text, std::move(value));
        } else {
            diag_.report(DiagLevel::Error, peek().loc, "expected assignment in for-update");
        }
    }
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