#pragma once

#include "support/source_manager.h"

#include <cstdint>
#include <string>

namespace myc {

enum class TokenKind {
    IntLit, FloatLit, StringLit, Ident,

    KwFn, KwLet, KwIf, KwElse, KwWhile, KwFor, KwReturn,
    KwBreak, KwContinue,
    KwInt, KwFloat, KwBool, KwTrue, KwFalse,
    KwString, KwVoid, KwExtern,

    Plus, Minus, Star, Slash, Percent,
    Assign, Eq, Ne, Lt, Le, Gt, Ge,
    AmpAmp, PipePipe,

    LParen, RParen, LBrace, RBrace,
    Comma, Colon, Semicolon, Arrow,
    Ellipsis,   // ...

    EndOfFile, Unknown,
};

struct Token {
    TokenKind kind = TokenKind::Unknown;
    std::string text;
    SourceLocation loc;
    int64_t intValue = 0;
    double floatValue = 0.0;
    bool is(TokenKind k) const { return kind == k; }
};

const char* tokenKindName(TokenKind kind);

} // namespace myc