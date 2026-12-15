#pragma once

#include <cstddef>
#include <string_view>

namespace cppython {

struct SourceLocation {
    std::size_t line = 1;
    std::size_t col = 1;
};

enum class TokenKind {
    // Structural
    Eof,
    Newline,
    Indent,
    Dedent,
    Invalid,

    // Literals & Identifiers
    Int,
    Float,
    String,
    Ident,

    // Active keywords
    KwDef,
    KwClass,
    KwReturn,
    KwIf,
    KwElif,
    KwElse,
    KwWhile,
    KwFor,
    KwIn,
    KwBreak,
    KwContinue,
    KwPass,
    KwAnd,
    KwOr,
    KwNot,
    KwIs,
    NotIn,
    IsNot,
    KwNone,
    KwTrue,
    KwFalse,
    KwTry,
    KwExcept,
    KwFinally,
    KwRaise,
    KwDel,
    KwAssert,
    KwAs,

    // Reserved keywords (future coroutine / generator support)
    KwAsync,
    KwAwait,
    KwYield,

    // Operators
    Plus,
    Minus,
    Star,
    Slash,
    DoubleSlash,
    Percent,
    DoubleStar,
    Equal,
    PlusEqual,
    MinusEqual,
    StarEqual,
    SlashEqual,
    DoubleSlashEqual,
    PercentEqual,
    EqualEqual,
    BangEqual,
    Less,
    LessEqual,
    Greater,
    GreaterEqual,
    Amp,
    Pipe,
    Caret,
    Tilde,
    LeftShift,
    RightShift,

    // Delimiters
    LParen,
    RParen,
    LBracket,
    RBracket,
    LBrace,
    RBrace,
    Comma,
    Colon,
    Dot,
    Semicolon,
};

struct Token {
    TokenKind kind = TokenKind::Eof;
    std::string_view lexeme;
    SourceLocation loc;
};

inline std::string_view token_kind_name(TokenKind kind) {
    switch (kind) {
        case TokenKind::Eof:              return "EOF";
        case TokenKind::Newline:          return "NEWLINE";
        case TokenKind::Indent:           return "INDENT";
        case TokenKind::Dedent:           return "DEDENT";
        case TokenKind::Invalid:          return "INVALID";
        case TokenKind::Int:              return "INT";
        case TokenKind::Float:            return "FLOAT";
        case TokenKind::String:           return "STRING";
        case TokenKind::Ident:            return "IDENT";
        case TokenKind::KwDef:            return "def";
        case TokenKind::KwClass:          return "class";
        case TokenKind::KwReturn:         return "return";
        case TokenKind::KwIf:             return "if";
        case TokenKind::KwElif:           return "elif";
        case TokenKind::KwElse:           return "else";
        case TokenKind::KwWhile:          return "while";
        case TokenKind::KwFor:            return "for";
        case TokenKind::KwIn:             return "in";
        case TokenKind::KwBreak:          return "break";
        case TokenKind::KwContinue:       return "continue";
        case TokenKind::KwPass:           return "pass";
        case TokenKind::KwAnd:            return "and";
        case TokenKind::KwOr:             return "or";
        case TokenKind::KwNot:            return "not";
        case TokenKind::KwIs:             return "is";
        case TokenKind::NotIn:            return "not in";
        case TokenKind::IsNot:            return "is not";
        case TokenKind::KwNone:           return "None";
        case TokenKind::KwTrue:           return "True";
        case TokenKind::KwFalse:          return "False";
        case TokenKind::KwTry:            return "try";
        case TokenKind::KwExcept:         return "except";
        case TokenKind::KwFinally:        return "finally";
        case TokenKind::KwRaise:          return "raise";
        case TokenKind::KwDel:            return "del";
        case TokenKind::KwAssert:         return "assert";
        case TokenKind::KwAs:             return "as";
        case TokenKind::KwAsync:          return "async";
        case TokenKind::KwAwait:          return "await";
        case TokenKind::KwYield:          return "yield";
        case TokenKind::Plus:             return "+";
        case TokenKind::Minus:            return "-";
        case TokenKind::Star:             return "*";
        case TokenKind::Slash:            return "/";
        case TokenKind::DoubleSlash:      return "//";
        case TokenKind::Percent:          return "%";
        case TokenKind::DoubleStar:       return "**";
        case TokenKind::Equal:            return "=";
        case TokenKind::PlusEqual:        return "+=";
        case TokenKind::MinusEqual:       return "-=";
        case TokenKind::StarEqual:        return "*=";
        case TokenKind::SlashEqual:       return "/=";
        case TokenKind::DoubleSlashEqual: return "//=";
        case TokenKind::PercentEqual:     return "%=";
        case TokenKind::EqualEqual:       return "==";
        case TokenKind::BangEqual:        return "!=";
        case TokenKind::Less:             return "<";
        case TokenKind::LessEqual:        return "<=";
        case TokenKind::Greater:          return ">";
        case TokenKind::GreaterEqual:     return ">=";
        case TokenKind::Amp:              return "&";
        case TokenKind::Pipe:             return "|";
        case TokenKind::Caret:            return "^";
        case TokenKind::Tilde:            return "~";
        case TokenKind::LeftShift:        return "<<";
        case TokenKind::RightShift:       return ">>";
        case TokenKind::LParen:           return "(";
        case TokenKind::RParen:           return ")";
        case TokenKind::LBracket:         return "[";
        case TokenKind::RBracket:         return "]";
        case TokenKind::LBrace:           return "{";
        case TokenKind::RBrace:           return "}";
        case TokenKind::Comma:            return ",";
        case TokenKind::Colon:            return ":";
        case TokenKind::Dot:              return ".";
        case TokenKind::Semicolon:        return ";";
    }
    return "UNKNOWN";
}

} // namespace cppython
