#include "frontend/parser/parser.h"

#include <unordered_map>

namespace myc {

namespace {
// 二元运算符优先级（越大越紧）
int binaryPrecedence(TokenKind k) {
    switch (k) {
        case TokenKind::PipePipe: return 1;
        case TokenKind::AmpAmp:   return 2;
        case TokenKind::Eq:
        case TokenKind::Ne:       return 3;
        case TokenKind::Lt:
        case TokenKind::Le:
        case TokenKind::Gt:
        case TokenKind::Ge:       return 4;
        case TokenKind::Plus:
        case TokenKind::Minus:    return 5;
        case TokenKind::Star:
        case TokenKind::Slash:
        case TokenKind::Percent:  return 6;
        default:                  return 0;
    }
}
} // namespace

ExprPtr Parser::parseExpr(int minPrec) {
    ExprPtr lhs = parseUnary();
    if (!lhs) return nullptr;

    while (true) {
        int prec = binaryPrecedence(peek().kind);
        if (prec == 0 || prec < minPrec) break;
        Token op = advance();
        // 左结合：右侧用 prec+1；若要右结合改成 prec
        ExprPtr rhs = parseExpr(prec + 1);
        lhs = std::make_unique<BinaryExpr>(op.loc, op.kind,
                                           std::move(lhs), std::move(rhs));
    }
    return lhs;
}

ExprPtr Parser::parseUnary() {
    if (check(TokenKind::Minus)) {
        Token op = advance();
        auto operand = parseUnary();
        return std::make_unique<UnaryExpr>(op.loc, op.kind, std::move(operand));
    }
    return parsePrimary();
}

ExprPtr Parser::parsePrimary() {
    Token t = peek();
    switch (t.kind) {
        case TokenKind::IntLit: {
            advance();
            return std::make_unique<IntLitExpr>(t.loc, t.intValue);
        }
        case TokenKind::FloatLit: {
            advance();
            return std::make_unique<FloatLitExpr>(t.loc, t.floatValue);
        }
        case TokenKind::StringLit: {
            advance();
            return std::make_unique<StringLitExpr>(t.loc, t.text);
        }
        case TokenKind::KwTrue: {
            advance();
            return std::make_unique<BoolLitExpr>(t.loc, true);
        }
        case TokenKind::KwFalse: {
            advance();
            return std::make_unique<BoolLitExpr>(t.loc, false);
        }
        case TokenKind::Ident: {
            advance();
            auto id = std::make_unique<IdentExpr>(t.loc, t.text);
            return parseCallSuffix(std::move(id));
        }
        case TokenKind::LParen: {
            advance();
            auto e = parseExpr();
            expect(TokenKind::RParen, "')'");
            return e;
        }
        default:
            diag_.report(DiagLevel::Error, t.loc,
                         "expected expression, got '" +
                         std::string(tokenKindName(t.kind)) + "'");
            return nullptr;
    }
}

ExprPtr Parser::parseCallSuffix(ExprPtr base) {
    // 只支持简单标识符后接调用：foo(a, b)
    if (base->kind != Expr::Kind::Ident) return base;
    if (!check(TokenKind::LParen)) return base;

    auto* id = static_cast<IdentExpr*>(base.get());
    auto call = std::make_unique<CallExpr>(id->loc, id->name);
    advance();  // '('
    if (!check(TokenKind::RParen)) {
        do {
            auto arg = parseExpr();
            if (arg) call->args.push_back(std::move(arg));
            else break;
        } while (match(TokenKind::Comma));
    }
    expect(TokenKind::RParen, "')'");
    return call;
}

} // namespace myc