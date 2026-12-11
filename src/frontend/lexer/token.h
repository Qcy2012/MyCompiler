#pragma once

#include "support/source_manager.h"

#include <cstdint>
#include <string>

namespace myc {

enum class TokenKind {
    // 字面量与标识符
    IntLit,
    FloatLit,
    StringLit,
    Ident,

    // 关键字
    KwFn,
    KwLet,
    KwIf,
    KwElse,
    KwWhile,
    KwReturn,
    KwInt,
    KwFloat,
    KwBool,
    KwTrue,
    KwFalse,

    // 运算符
    Plus,      // +
    Minus,     // -
    Star,      // *
    Slash,     // /
    Percent,   // %
    Assign,    // =
    Eq,        // ==
    Ne,        // !=
    Lt,        // <
    Le,        // <=
    Gt,        // >
    Ge,        // >=
    AmpAmp,    // &&
    PipePipe,  // ||

    // 标点
    LParen,    // (
    RParen,    // )
    LBrace,    // {
    RBrace,    // }
    Comma,     // ,
    Colon,     // :
    Semicolon, // ;
    Arrow,     // ->

    // 特殊
    EndOfFile,
    Unknown,
};

struct Token {
    TokenKind kind = TokenKind::Unknown;
    std::string text;      // 原始文本（标识符/字面量保留原文）
    SourceLocation loc;

    // 数值字面量的解析结果（仅 IntLit/FloatLit 有效）
    int64_t intValue = 0;
    double floatValue = 0.0;

    bool is(TokenKind k) const { return kind == k; }
};

const char* tokenKindName(TokenKind kind);

} // namespace myc