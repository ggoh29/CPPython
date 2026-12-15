#pragma once

#include "ast.hpp"
#include "token.hpp"

#include <cstddef>
#include <iosfwd>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace cppython {

class Parser {
public:
    explicit Parser(std::vector<Token> tokens);

    Module parse_module();

private:
    const Token& peek(std::size_t offset = 0) const;
    const Token& advance();
    bool check(TokenKind kind) const;
    bool match(TokenKind kind);
    const Token& expect(TokenKind kind, std::string_view msg);
    bool is_at_end() const;

    // Statement parsing (see docs/grammar.md)
    StmtPtr parse_stmt();
    StmtPtr parse_simple_stmt();
    StmtPtr parse_small_stmt();
    StmtPtr parse_compound_stmt();
    StmtPtr parse_if_stmt();
    StmtPtr parse_while_stmt();
    StmtPtr parse_for_stmt();
    StmtPtr parse_funcdef();
    StmtPtr parse_classdef();
    StmtPtr parse_try_stmt();
    std::vector<StmtPtr> parse_block();

    // Pratt expression parsing (see docs/grammar.md precedence table)
    ExprPtr parse_expr_or_tuple(bool allow_in = true);
    ExprPtr parse_expr(int min_bp = 0, bool allow_in = true);
    ExprPtr parse_prefix();
    ExprPtr parse_postfix(ExprPtr lhs);
    ExprPtr parse_atom();
    static std::pair<int, int> infix_bp(TokenKind kind);

    // Helpers
    static bool is_aug_assign(TokenKind kind);
    static void validate_assign_target(const Expr* expr, bool allow_unpacking);
    static std::string unescape_string(std::string_view raw, const SourceLocation& loc);

    std::vector<Token> tokens_;
    std::size_t pos_ = 0;
};

void dump_ast(const Module& mod, std::ostream& os);

} // namespace cppython
