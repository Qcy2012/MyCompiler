#pragma once

#include "frontend/lexer/token.h"
#include "support/diagnostics.h"
#include "support/source_manager.h"

#include <string>
#include <vector>

namespace myc {

class Lexer {
public:
    Lexer(uint32_t fileId, const std::string& source,
          Diagnostics& diag);

    // 一次性扫描完，返回 token 流（末尾一定有一个 EndOfFile）
    std::vector<Token> tokenize();

private:
    char peek(size_t ahead = 0) const;
    char advance();
    bool atEnd() const;
    bool match(char expected);

    void skipWhitespaceAndComments();
    Token makeToken(TokenKind kind, SourceLocation loc, std::string text = "");

    void scanIdentifierOrKeyword(Token& tok);
    void scanNumber(Token& tok);
    void scanString(Token& tok);
    void scanOperatorOrPunct(Token& tok);

    SourceLocation currentLoc() const;

    uint32_t fileId_;
    const std::string& src_;
    Diagnostics& diag_;
    size_t pos_ = 0;
};

} // namespace myc