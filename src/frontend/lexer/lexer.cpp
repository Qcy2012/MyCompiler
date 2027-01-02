#include "frontend/lexer/lexer.h"

#include <cctype>
#include <cstdlib>
#include <unordered_map>

namespace myc {

const char* tokenKindName(TokenKind kind) {
    switch (kind) {
        case TokenKind::IntLit:    return "IntLit";
        case TokenKind::FloatLit:  return "FloatLit";
        case TokenKind::StringLit: return "StringLit";
        case TokenKind::Ident:     return "Ident";
        case TokenKind::KwFn:      return "kw_fn";
        case TokenKind::KwLet:     return "kw_let";
        case TokenKind::KwIf:      return "kw_if";
        case TokenKind::KwElse:    return "kw_else";
        case TokenKind::KwWhile:   return "kw_while";
        case TokenKind::KwReturn:  return "kw_return";
        case TokenKind::KwInt:     return "kw_int";
        case TokenKind::KwFloat:   return "kw_float";
        case TokenKind::KwBool:    return "kw_bool";
        case TokenKind::KwTrue:    return "kw_true";
        case TokenKind::KwFalse:   return "kw_false";
        case TokenKind::Plus:      return "+";
        case TokenKind::Minus:     return "-";
        case TokenKind::Star:      return "*";
        case TokenKind::Slash:     return "/";
        case TokenKind::Percent:   return "%";
        case TokenKind::Assign:    return "=";
        case TokenKind::Eq:        return "==";
        case TokenKind::Ne:        return "!=";
        case TokenKind::Lt:        return "<";
        case TokenKind::Le:        return "<=";
        case TokenKind::Gt:        return ">";
        case TokenKind::Ge:        return ">=";
        case TokenKind::AmpAmp:    return "&&";
        case TokenKind::PipePipe:  return "||";
        case TokenKind::LParen:    return "(";
        case TokenKind::RParen:    return ")";
        case TokenKind::LBrace:    return "{";
        case TokenKind::RBrace:    return "}";
        case TokenKind::Comma:     return ",";
        case TokenKind::Colon:     return ":";
        case TokenKind::Semicolon: return ";";
        case TokenKind::Arrow:     return "->";
        case TokenKind::KwString:  return "kw_string";
        case TokenKind::KwVoid:    return "kw_void";
        case TokenKind::KwExtern:  return "kw_extern";
        case TokenKind::KwBreak:   return "kw_break";
        case TokenKind::KwContinue: return "kw_continue";
        case TokenKind::KwFor:     return "kw_for";
        case TokenKind::Ellipsis:  return "...";
        case TokenKind::EndOfFile: return "<eof>";
        case TokenKind::Unknown:   return "<unknown>";
    }
    return "<unknown>";
}

Lexer::Lexer(uint32_t fileId, const std::string& source, Diagnostics& diag)
    : fileId_(fileId), src_(source), diag_(diag) {}

char Lexer::peek(size_t ahead) const {
    size_t i = pos_ + ahead;
    return i < src_.size() ? src_[i] : '\0';
}

char Lexer::advance() {
    if (pos_ >= src_.size()) return '\0';
    return src_[pos_++];
}

bool Lexer::atEnd() const { return pos_ >= src_.size(); }

bool Lexer::match(char expected) {
    if (atEnd() || src_[pos_] != expected) return false;
    ++pos_;
    return true;
}

SourceLocation Lexer::currentLoc() const {
    return SourceLocation{fileId_, static_cast<uint32_t>(pos_)};
}

Token Lexer::makeToken(TokenKind kind, SourceLocation loc, std::string text) {
    Token t;
    t.kind = kind;
    t.loc = loc;
    t.text = std::move(text);
    return t;
}

void Lexer::skipWhitespaceAndComments() {
    while (!atEnd()) {
        char c = peek();
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            advance();
        } else if (c == '/' && peek(1) == '/') {
            // 行注释
            while (!atEnd() && peek() != '\n') advance();
        } else if (c == '/' && peek(1) == '*') {
            // 块注释
            SourceLocation start = currentLoc();
            advance(); advance();  // 吃掉 /*
            bool closed = false;
            while (!atEnd()) {
                if (peek() == '*' && peek(1) == '/') {
                    advance(); advance();
                    closed = true;
                    break;
                }
                advance();
            }
            if (!closed) {
                diag_.report(DiagLevel::Error, start, "unterminated block comment");
            }
        } else {
            break;
        }
    }
}

void Lexer::scanIdentifierOrKeyword(Token& tok) {
    size_t start = pos_;
    while (!atEnd() && (std::isalnum(static_cast<unsigned char>(peek())) ||
                        peek() == '_')) {
        advance();
    }
    std::string text = src_.substr(start, pos_ - start);

    static const std::unordered_map<std::string, TokenKind> keywords = {
        {"fn",     TokenKind::KwFn},
        {"let",    TokenKind::KwLet},
        {"if",     TokenKind::KwIf},
        {"else",   TokenKind::KwElse},
        {"while",  TokenKind::KwWhile},
        {"return", TokenKind::KwReturn},
        {"int",    TokenKind::KwInt},
        {"float",  TokenKind::KwFloat},
        {"bool",   TokenKind::KwBool},
        {"true",   TokenKind::KwTrue},
        {"false",  TokenKind::KwFalse},
        {"string", TokenKind::KwString},
        {"void",   TokenKind::KwVoid},
        {"extern", TokenKind::KwExtern},
        {"break",    TokenKind::KwBreak},
        {"continue", TokenKind::KwContinue},
        {"for",    TokenKind::KwFor},
    };

    auto it = keywords.find(text);
    tok.kind = (it != keywords.end()) ? it->second : TokenKind::Ident;
    tok.text = std::move(text);
}

void Lexer::scanNumber(Token& tok) {
    size_t start = pos_;
    bool isFloat = false;

    while (!atEnd() && std::isdigit(static_cast<unsigned char>(peek()))) advance();

    // 小数点：后面必须跟数字，避免把 `1.foo` 误判为浮点
    if (peek() == '.' && std::isdigit(static_cast<unsigned char>(peek(1)))) {
        isFloat = true;
        advance();  // 吃掉 .
        while (!atEnd() && std::isdigit(static_cast<unsigned char>(peek()))) advance();
    }

    std::string text = src_.substr(start, pos_ - start);
    tok.text = text;
    if (isFloat) {
        tok.kind = TokenKind::FloatLit;
        tok.floatValue = std::strtod(text.c_str(), nullptr);
    } else {
        tok.kind = TokenKind::IntLit;
        tok.intValue = std::strtoll(text.c_str(), nullptr, 10);
    }
}

void Lexer::scanString(Token& tok) {
    SourceLocation start = tok.loc;
    advance();  // 吃掉开头的 "
    std::string value;
    while (!atEnd() && peek() != '"') {
        char c = advance();
        if (c == '\\') {
            char esc = advance();
            switch (esc) {
                case 'n': value += '\n'; break;
                case 't': value += '\t'; break;
                case 'r': value += '\r'; break;
                case '\\': value += '\\'; break;
                case '"': value += '"'; break;
                default:
                    diag_.report(DiagLevel::Warning, start,
                                 std::string("unknown escape sequence: \\") + esc);
                    value += esc;
            }
        } else {
            value += c;
        }
    }
    if (atEnd()) {
        diag_.report(DiagLevel::Error, start, "unterminated string literal");
    } else {
        advance();  // 吃掉结尾的 "
    }
    tok.kind = TokenKind::StringLit;
    tok.text = std::move(value);
}

void Lexer::scanOperatorOrPunct(Token& tok) {
    char c = advance();
    switch (c) {
        case '+': tok.kind = TokenKind::Plus; return;
        case '-':
            if (match('>')) { tok.kind = TokenKind::Arrow; return; }
            tok.kind = TokenKind::Minus; return;
        case '*': tok.kind = TokenKind::Star; return;
        case '/': tok.kind = TokenKind::Slash; return;
        case '%': tok.kind = TokenKind::Percent; return;
        case '=':
            if (match('=')) { tok.kind = TokenKind::Eq; return; }
            tok.kind = TokenKind::Assign; return;
        case '!':
            if (match('=')) { tok.kind = TokenKind::Ne; return; }
            // 单独 ! 不在当前语言集里，当错误处理
            diag_.report(DiagLevel::Error, tok.loc,
                         "unexpected character '!' (did you mean '!='?)");
            tok.kind = TokenKind::Unknown;
            return;
        case '<':
            if (match('=')) { tok.kind = TokenKind::Le; return; }
            tok.kind = TokenKind::Lt; return;
        case '>':
            if (match('=')) { tok.kind = TokenKind::Ge; return; }
            tok.kind = TokenKind::Gt; return;
        case '&':
            if (match('&')) { tok.kind = TokenKind::AmpAmp; return; }
            diag_.report(DiagLevel::Error, tok.loc,
                         "unexpected character '&' (did you mean '&&'?)");
            tok.kind = TokenKind::Unknown;
            return;
        case '|':
            if (match('|')) { tok.kind = TokenKind::PipePipe; return; }
            diag_.report(DiagLevel::Error, tok.loc,
                         "unexpected character '|' (did you mean '||'?)");
            tok.kind = TokenKind::Unknown;
            return;
        case '(': tok.kind = TokenKind::LParen; return;
        case ')': tok.kind = TokenKind::RParen; return;
        case '{': tok.kind = TokenKind::LBrace; return;
        case '}': tok.kind = TokenKind::RBrace; return;
        case ',': tok.kind = TokenKind::Comma; return;
        case ':': tok.kind = TokenKind::Colon; return;
        case ';': tok.kind = TokenKind::Semicolon; return;
        case '.':
            if (peek() == '.' && peek(1) == '.') {
                advance();
                advance();
                tok.kind = TokenKind::Ellipsis;
                return;
            }
            diag_.report(DiagLevel::Error, tok.loc,
                         "unexpected character '.'");
            tok.kind = TokenKind::Unknown;
            return;
        default:
            diag_.report(DiagLevel::Error, tok.loc,
                         std::string("unexpected character: '") + c + "'");
            tok.kind = TokenKind::Unknown;
            return;
    }
}

std::vector<Token> Lexer::tokenize() {
    std::vector<Token> tokens;
    while (true) {
        skipWhitespaceAndComments();
        if (atEnd()) {
            tokens.push_back(makeToken(TokenKind::EndOfFile, currentLoc()));
            break;
        }

        Token tok;
        tok.loc = currentLoc();
        char c = peek();

        if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') {
            scanIdentifierOrKeyword(tok);
        } else if (std::isdigit(static_cast<unsigned char>(c))) {
            scanNumber(tok);
        } else if (c == '"') {
            scanString(tok);
        } else {
            scanOperatorOrPunct(tok);
        }
        tokens.push_back(std::move(tok));
    }
    return tokens;
}

} // namespace myc