#include "lexer.hpp"

#include <cctype>
#include <stdexcept>
#include <string>
#include <unordered_map>

namespace cppython {

namespace {

bool is_digit(char c) {
    return std::isdigit(static_cast<unsigned char>(c)) != 0;
}

bool is_ident_start(char c) {
    return std::isalpha(static_cast<unsigned char>(c)) != 0 || c == '_';
}

bool is_ident_continue(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_';
}

[[noreturn]] void lex_error(const SourceLocation& loc, const std::string& msg) {
    throw std::runtime_error(
        "Lex error at line " + std::to_string(loc.line) +
        ", col " + std::to_string(loc.col) + ": " + msg
    );
}

const std::unordered_map<std::string_view, TokenKind>& keyword_map() {
    static const std::unordered_map<std::string_view, TokenKind> kKeywords = {
        {"def", TokenKind::KwDef},
        {"class", TokenKind::KwClass},
        {"return", TokenKind::KwReturn},
        {"if", TokenKind::KwIf},
        {"elif", TokenKind::KwElif},
        {"else", TokenKind::KwElse},
        {"while", TokenKind::KwWhile},
        {"for", TokenKind::KwFor},
        {"in", TokenKind::KwIn},
        {"break", TokenKind::KwBreak},
        {"continue", TokenKind::KwContinue},
        {"pass", TokenKind::KwPass},
        {"and", TokenKind::KwAnd},
        {"or", TokenKind::KwOr},
        {"not", TokenKind::KwNot},
        {"is", TokenKind::KwIs},
        {"None", TokenKind::KwNone},
        {"True", TokenKind::KwTrue},
        {"False", TokenKind::KwFalse},
        {"try", TokenKind::KwTry},
        {"except", TokenKind::KwExcept},
        {"finally", TokenKind::KwFinally},
        {"raise", TokenKind::KwRaise},
        {"del", TokenKind::KwDel},
        {"assert", TokenKind::KwAssert},
        {"as", TokenKind::KwAs},
        {"async", TokenKind::KwAsync},
        {"await", TokenKind::KwAwait},
        {"yield", TokenKind::KwYield},
    };
    return kKeywords;
}

} // namespace

Lexer::Lexer(std::string_view source) : source_(source) {}

std::vector<Token> Lexer::tokenize() {
    std::vector<Token> tokens;
    while (true) {
        Token tok = next_token();
        tokens.push_back(tok);
        if (tok.kind == TokenKind::Eof) {
            break;
        }
    }
    return tokens;
}

Token Lexer::next_token() {
    while (true) {
        if (!pending_.empty()) {
            Token tok = pending_.front();
            pending_.pop_front();
            return tok;
        }

        if (at_line_start_ && bracket_depth_ == 0) {
            handle_indentation();
            if (!pending_.empty()) {
                continue;
            }
        }

        skip_whitespace_and_comments();

        if (is_at_end()) {
            if (line_has_tokens_) {
                line_has_tokens_ = false;
                return Token{TokenKind::Newline, "", {line_, col_}};
            }
            if (indent_stack_.size() > 1) {
                indent_stack_.pop_back();
                return Token{TokenKind::Dedent, "", {line_, col_}};
            }
            return Token{TokenKind::Eof, "", {line_, col_}};
        }

        if (peek() == '\n') {
            SourceLocation loc{line_, col_};
            advance();
            if (bracket_depth_ > 0) {
                continue;
            }
            at_line_start_ = true;
            line_has_tokens_ = false;
            return Token{TokenKind::Newline, "\n", loc};
        }

        line_has_tokens_ = true;
        char c = peek();
        if (is_digit(c)) {
            return lex_number();
        }
        if (is_ident_start(c)) {
            return lex_identifier_or_keyword();
        }
        if (c == '\'' || c == '"') {
            return lex_string();
        }
        return lex_operator_or_delimiter();
    }
}

bool Lexer::is_at_end() const {
    return pos_ >= source_.size();
}

char Lexer::peek(std::size_t offset) const {
    if (pos_ + offset >= source_.size()) {
        return '\0';
    }
    return source_[pos_ + offset];
}

char Lexer::advance() {
    if (is_at_end()) {
        return '\0';
    }
    char c = source_[pos_++];
    if (c == '\n') {
        ++line_;
        col_ = 1;
    } else {
        ++col_;
    }
    return c;
}

void Lexer::handle_indentation() {
    while (at_line_start_) {
        int indent = 0;
        while (peek() == ' ') {
            advance();
            ++indent;
        }
        if (peek() == '\t') {
            lex_error({line_, col_}, "IndentationError: tabs are not supported");
        }
        if (peek() == '\r') {
            advance();
        }
        if (peek() == '#') {
            while (!is_at_end() && peek() != '\n') {
                advance();
            }
        }
        if (peek() == '\n') {
            advance();
            continue;
        }
        if (is_at_end()) {
            at_line_start_ = false;
            return;
        }

        at_line_start_ = false;
        SourceLocation loc{line_, col_};
        if (indent > indent_stack_.back()) {
            indent_stack_.push_back(indent);
            pending_.push_back(Token{TokenKind::Indent, "", loc});
        } else if (indent < indent_stack_.back()) {
            while (indent < indent_stack_.back()) {
                indent_stack_.pop_back();
                pending_.push_back(Token{TokenKind::Dedent, "", loc});
            }
            if (indent != indent_stack_.back()) {
                lex_error(loc, "IndentationError: unindent does not match any outer indentation level");
            }
        }
        return;
    }
}

void Lexer::skip_whitespace_and_comments() {
    while (!is_at_end()) {
        char c = peek();
        if (c == ' ' || c == '\r') {
            advance();
        } else if (c == '#') {
            while (!is_at_end() && peek() != '\n') {
                advance();
            }
        } else {
            break;
        }
    }
}

Token Lexer::lex_number() {
    std::size_t start = pos_;
    SourceLocation loc{line_, col_};
    bool is_float = false;

    while (is_digit(peek()) || peek() == '_') {
        advance();
    }

    if (peek() == '.' && is_digit(peek(1))) {
        is_float = true;
        advance(); // '.'
        while (is_digit(peek()) || peek() == '_') {
            advance();
        }
    }

    if (peek() == 'e' || peek() == 'E') {
        is_float = true;
        advance(); // 'e' or 'E'
        if (peek() == '+' || peek() == '-') {
            advance();
        }
        if (!is_digit(peek())) {
            lex_error({line_, col_}, "Invalid numeric exponent");
        }
        while (is_digit(peek()) || peek() == '_') {
            advance();
        }
    }

    return Token{
        is_float ? TokenKind::Float : TokenKind::Int,
        source_.substr(start, pos_ - start),
        loc
    };
}

Token Lexer::lex_identifier_or_keyword() {
    std::size_t start = pos_;
    SourceLocation loc{line_, col_};

    while (is_ident_continue(peek())) {
        advance();
    }

    std::string_view lexeme = source_.substr(start, pos_ - start);
    const auto& kws = keyword_map();
    auto it = kws.find(lexeme);
    TokenKind kind = (it != kws.end()) ? it->second : TokenKind::Ident;
    return Token{kind, lexeme, loc};
}

Token Lexer::lex_string() {
    std::size_t start = pos_;
    SourceLocation loc{line_, col_};
    char quote = advance();

    bool triple = false;
    if (peek() == quote && peek(1) == quote) {
        triple = true;
        advance();
        advance();
    }

    while (!is_at_end()) {
        char c = peek();
        if (c == '\\') {
            advance();
            if (is_at_end()) {
                lex_error(loc, "Unterminated string literal");
            }
            advance();
            continue;
        }
        if (triple) {
            if (c == quote && peek(1) == quote && peek(2) == quote) {
                advance();
                advance();
                advance();
                return Token{TokenKind::String, source_.substr(start, pos_ - start), loc};
            }
        } else {
            if (c == '\n' || c == '\r') {
                lex_error(loc, "Unterminated string literal");
            }
            if (c == quote) {
                advance();
                return Token{TokenKind::String, source_.substr(start, pos_ - start), loc};
            }
        }
        advance();
    }

    lex_error(loc, "Unterminated string literal");
}

Token Lexer::lex_operator_or_delimiter() {
    std::size_t start = pos_;
    SourceLocation loc{line_, col_};
    char c = advance();
    char next = peek();
    TokenKind kind = TokenKind::Invalid;

    switch (c) {
        case '+':
            if (next == '=') { advance(); kind = TokenKind::PlusEqual; }
            else { kind = TokenKind::Plus; }
            break;
        case '-':
            if (next == '=') { advance(); kind = TokenKind::MinusEqual; }
            else { kind = TokenKind::Minus; }
            break;
        case '*':
            if (next == '*') { advance(); kind = TokenKind::DoubleStar; }
            else if (next == '=') { advance(); kind = TokenKind::StarEqual; }
            else { kind = TokenKind::Star; }
            break;
        case '/':
            if (next == '/') {
                advance();
                if (peek() == '=') { advance(); kind = TokenKind::DoubleSlashEqual; }
                else { kind = TokenKind::DoubleSlash; }
            } else if (next == '=') {
                advance();
                kind = TokenKind::SlashEqual;
            } else {
                kind = TokenKind::Slash;
            }
            break;
        case '%':
            if (next == '=') { advance(); kind = TokenKind::PercentEqual; }
            else { kind = TokenKind::Percent; }
            break;
        case '=':
            if (next == '=') { advance(); kind = TokenKind::EqualEqual; }
            else { kind = TokenKind::Equal; }
            break;
        case '!':
            if (next == '=') { advance(); kind = TokenKind::BangEqual; }
            else { lex_error(loc, "Unexpected character '!'"); }
            break;
        case '<':
            if (next == '<') { advance(); kind = TokenKind::LeftShift; }
            else if (next == '=') { advance(); kind = TokenKind::LessEqual; }
            else { kind = TokenKind::Less; }
            break;
        case '>':
            if (next == '>') { advance(); kind = TokenKind::RightShift; }
            else if (next == '=') { advance(); kind = TokenKind::GreaterEqual; }
            else { kind = TokenKind::Greater; }
            break;
        case '&': kind = TokenKind::Amp; break;
        case '|': kind = TokenKind::Pipe; break;
        case '^': kind = TokenKind::Caret; break;
        case '~': kind = TokenKind::Tilde; break;
        case '(': ++bracket_depth_; kind = TokenKind::LParen; break;
        case '[': ++bracket_depth_; kind = TokenKind::LBracket; break;
        case '{': ++bracket_depth_; kind = TokenKind::LBrace; break;
        case ')':
            if (bracket_depth_ > 0) --bracket_depth_;
            kind = TokenKind::RParen;
            break;
        case ']':
            if (bracket_depth_ > 0) --bracket_depth_;
            kind = TokenKind::RBracket;
            break;
        case '}':
            if (bracket_depth_ > 0) --bracket_depth_;
            kind = TokenKind::RBrace;
            break;
        case ',': kind = TokenKind::Comma; break;
        case ':': kind = TokenKind::Colon; break;
        case '.': kind = TokenKind::Dot; break;
        case ';': kind = TokenKind::Semicolon; break;
        default:
            lex_error(loc, std::string("Unexpected character '") + c + "'");
    }

    return Token{kind, source_.substr(start, pos_ - start), loc};
}

} // namespace cppython
