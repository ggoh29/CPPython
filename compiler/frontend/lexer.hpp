#pragma once

#include "token.hpp"

#include <cstddef>
#include <deque>
#include <string_view>
#include <vector>

namespace cppython {

class Lexer {
public:
    explicit Lexer(std::string_view source);

    // Tokenizes the entire source buffer up to and including Eof.
    std::vector<Token> tokenize();

    // Produces the next token (draining queued Indent/Dedent tokens first).
    Token next_token();

private:
    bool is_at_end() const;
    char peek(std::size_t offset = 0) const;
    char advance();

    void handle_indentation();
    void skip_whitespace_and_comments();
    Token lex_number();
    Token lex_identifier_or_keyword();
    Token lex_string();
    Token lex_operator_or_delimiter();

    std::string_view source_;
    std::size_t pos_ = 0;
    std::size_t line_ = 1;
    std::size_t col_ = 1;

    std::vector<int> indent_stack_ = {0};
    int bracket_depth_ = 0;
    bool at_line_start_ = true;
    bool line_has_tokens_ = false;
    std::deque<Token> pending_;
};

} // namespace cppython
