#include "parser.hpp"

#include <ostream>
#include <stdexcept>
#include <string>

namespace cppython {

namespace {

[[noreturn]] void parse_error(const SourceLocation& loc, const std::string& msg) {
    throw std::runtime_error(
        "Parse error at line " + std::to_string(loc.line) +
        ", col " + std::to_string(loc.col) + ": " + msg
    );
}

std::string strip_underscores(std::string_view sv) {
    std::string out;
    out.reserve(sv.size());
    for (char c : sv) {
        if (c != '_') {
            out.push_back(c);
        }
    }
    return out;
}

void write_indent(std::ostream& os, int depth) {
    for (int i = 0; i < depth; ++i) {
        os << "  ";
    }
}

void dump_expr(const Expr* expr, std::ostream& os, int depth);
void dump_stmt(const Stmt* stmt, std::ostream& os, int depth);

void dump_stmt_list(const std::vector<StmtPtr>& stmts, std::ostream& os, int depth) {
    for (const auto& s : stmts) {
        dump_stmt(s.get(), os, depth);
    }
}

void dump_expr(const Expr* expr, std::ostream& os, int depth) {
    write_indent(os, depth);
    if (!expr) {
        os << "<null>\n";
        return;
    }

    if (auto* n = dynamic_cast<const IntLiteral*>(expr)) {
        os << "Int(" << n->value << ")\n";
    } else if (auto* f = dynamic_cast<const FloatLiteral*>(expr)) {
        os << "Float(" << f->value << ")\n";
    } else if (auto* s = dynamic_cast<const StringLiteral*>(expr)) {
        os << "String(\"" << s->value << "\")\n";
    } else if (auto* b = dynamic_cast<const BoolLiteral*>(expr)) {
        os << "Bool(" << (b->value ? "True" : "False") << ")\n";
    } else if (dynamic_cast<const NoneLiteral*>(expr)) {
        os << "None\n";
    } else if (auto* v = dynamic_cast<const NameExpr*>(expr)) {
        os << "Name(" << v->name << ")\n";
    } else if (auto* u = dynamic_cast<const UnaryExpr*>(expr)) {
        os << "Unary(" << token_kind_name(u->op) << ")\n";
        dump_expr(u->operand.get(), os, depth + 1);
    } else if (auto* bin = dynamic_cast<const BinaryExpr*>(expr)) {
        os << "Binary(" << token_kind_name(bin->op) << ")\n";
        dump_expr(bin->lhs.get(), os, depth + 1);
        dump_expr(bin->rhs.get(), os, depth + 1);
    } else if (auto* c = dynamic_cast<const CallExpr*>(expr)) {
        os << "Call\n";
        write_indent(os, depth + 1);
        os << "callee:\n";
        dump_expr(c->callee.get(), os, depth + 2);
        write_indent(os, depth + 1);
        os << "args:\n";
        for (const auto& arg : c->args) {
            dump_expr(arg.get(), os, depth + 2);
        }
    } else if (auto* a = dynamic_cast<const AttrExpr*>(expr)) {
        os << "Attr(." << a->attr << ")\n";
        dump_expr(a->object.get(), os, depth + 1);
    } else if (auto* sub = dynamic_cast<const SubscriptExpr*>(expr)) {
        os << "Subscript\n";
        dump_expr(sub->object.get(), os, depth + 1);
        dump_expr(sub->index.get(), os, depth + 1);
    } else if (auto* lst = dynamic_cast<const ListExpr*>(expr)) {
        os << "List\n";
        for (const auto& el : lst->elements) {
            dump_expr(el.get(), os, depth + 1);
        }
    } else if (auto* tup = dynamic_cast<const TupleExpr*>(expr)) {
        os << "Tuple\n";
        for (const auto& el : tup->elements) {
            dump_expr(el.get(), os, depth + 1);
        }
    } else if (auto* d = dynamic_cast<const DictExpr*>(expr)) {
        os << "Dict\n";
        for (const auto& [k, v] : d->entries) {
            write_indent(os, depth + 1);
            os << "entry:\n";
            dump_expr(k.get(), os, depth + 2);
            dump_expr(v.get(), os, depth + 2);
        }
    } else if (auto* st = dynamic_cast<const SetExpr*>(expr)) {
        os << "Set\n";
        for (const auto& el : st->elements) {
            dump_expr(el.get(), os, depth + 1);
        }
    } else {
        os << "<unknown expr>\n";
    }
}

void dump_stmt(const Stmt* stmt, std::ostream& os, int depth) {
    write_indent(os, depth);
    if (!stmt) {
        os << "<null stmt>\n";
        return;
    }

    if (auto* es = dynamic_cast<const ExprStmt*>(stmt)) {
        os << "ExprStmt\n";
        dump_expr(es->expr.get(), os, depth + 1);
    } else if (auto* as = dynamic_cast<const AssignStmt*>(stmt)) {
        os << "Assign\n";
        dump_expr(as->target.get(), os, depth + 1);
        dump_expr(as->value.get(), os, depth + 1);
    } else if (auto* aug = dynamic_cast<const AugAssignStmt*>(stmt)) {
        os << "AugAssign(" << token_kind_name(aug->op) << ")\n";
        dump_expr(aug->target.get(), os, depth + 1);
        dump_expr(aug->value.get(), os, depth + 1);
    } else if (auto* ret = dynamic_cast<const ReturnStmt*>(stmt)) {
        os << "Return\n";
        if (ret->value) {
            dump_expr(ret->value.get(), os, depth + 1);
        }
    } else if (dynamic_cast<const BreakStmt*>(stmt)) {
        os << "Break\n";
    } else if (dynamic_cast<const ContinueStmt*>(stmt)) {
        os << "Continue\n";
    } else if (dynamic_cast<const PassStmt*>(stmt)) {
        os << "Pass\n";
    } else if (auto* r = dynamic_cast<const RaiseStmt*>(stmt)) {
        os << "Raise\n";
        if (r->exc) {
            dump_expr(r->exc.get(), os, depth + 1);
        }
    } else if (auto* del = dynamic_cast<const DelStmt*>(stmt)) {
        os << "Del\n";
        dump_expr(del->target.get(), os, depth + 1);
    } else if (auto* ast = dynamic_cast<const AssertStmt*>(stmt)) {
        os << "Assert\n";
        dump_expr(ast->test.get(), os, depth + 1);
        if (ast->msg) {
            dump_expr(ast->msg.get(), os, depth + 1);
        }
    } else if (auto* ifs = dynamic_cast<const IfStmt*>(stmt)) {
        os << "If\n";
        write_indent(os, depth + 1);
        os << "cond:\n";
        dump_expr(ifs->cond.get(), os, depth + 2);
        write_indent(os, depth + 1);
        os << "body:\n";
        dump_stmt_list(ifs->body, os, depth + 2);
        for (const auto& br : ifs->elifs) {
            write_indent(os, depth + 1);
            os << "elif_cond:\n";
            dump_expr(br.cond.get(), os, depth + 2);
            write_indent(os, depth + 1);
            os << "elif_body:\n";
            dump_stmt_list(br.body, os, depth + 2);
        }
        if (!ifs->else_body.empty()) {
            write_indent(os, depth + 1);
            os << "else:\n";
            dump_stmt_list(ifs->else_body, os, depth + 2);
        }
    } else if (auto* wh = dynamic_cast<const WhileStmt*>(stmt)) {
        os << "While\n";
        dump_expr(wh->cond.get(), os, depth + 1);
        dump_stmt_list(wh->body, os, depth + 1);
        if (!wh->else_body.empty()) {
            write_indent(os, depth + 1);
            os << "else:\n";
            dump_stmt_list(wh->else_body, os, depth + 2);
        }
    } else if (auto* fs = dynamic_cast<const ForStmt*>(stmt)) {
        os << "For\n";
        write_indent(os, depth + 1);
        os << "target:\n";
        dump_expr(fs->target.get(), os, depth + 2);
        write_indent(os, depth + 1);
        os << "iter:\n";
        dump_expr(fs->iter.get(), os, depth + 2);
        write_indent(os, depth + 1);
        os << "body:\n";
        dump_stmt_list(fs->body, os, depth + 2);
        if (!fs->else_body.empty()) {
            write_indent(os, depth + 1);
            os << "else:\n";
            dump_stmt_list(fs->else_body, os, depth + 2);
        }
    } else if (auto* fn = dynamic_cast<const FuncDefStmt*>(stmt)) {
        os << "FuncDef(" << fn->name << "(";
        for (std::size_t i = 0; i < fn->params.size(); ++i) {
            if (i > 0) os << ", ";
            os << fn->params[i].name;
            if (fn->params[i].default_value) os << "=...";
        }
        os << "))\n";
        dump_stmt_list(fn->body, os, depth + 1);
    } else if (auto* cls = dynamic_cast<const ClassDefStmt*>(stmt)) {
        os << "ClassDef(" << cls->name << ")\n";
        if (!cls->bases.empty()) {
            write_indent(os, depth + 1);
            os << "bases:\n";
            for (const auto& b : cls->bases) {
                dump_expr(b.get(), os, depth + 2);
            }
        }
        write_indent(os, depth + 1);
        os << "body:\n";
        dump_stmt_list(cls->body, os, depth + 2);
    } else if (auto* ts = dynamic_cast<const TryStmt*>(stmt)) {
        os << "Try\n";
        dump_stmt_list(ts->body, os, depth + 1);
        for (const auto& h : ts->handlers) {
            write_indent(os, depth + 1);
            os << "Except";
            if (h.name) os << " as " << *h.name;
            os << "\n";
            if (h.type) dump_expr(h.type.get(), os, depth + 2);
            dump_stmt_list(h.body, os, depth + 2);
        }
        if (!ts->finally_body.empty()) {
            write_indent(os, depth + 1);
            os << "Finally\n";
            dump_stmt_list(ts->finally_body, os, depth + 2);
        }
    } else {
        os << "<unknown stmt>\n";
    }
}

} // namespace

Parser::Parser(std::vector<Token> tokens) : tokens_(std::move(tokens)) {}

Module Parser::parse_module() {
    Module mod;
    while (!is_at_end()) {
        if (match(TokenKind::Newline)) {
            continue;
        }
        StmtPtr stmt = parse_stmt();
        if (stmt) {
            mod.body.push_back(std::move(stmt));
        }
    }
    return mod;
}

const Token& Parser::peek(std::size_t offset) const {
    if (tokens_.empty()) {
        static const Token kEmptyEof{TokenKind::Eof, "", {1, 1}};
        return kEmptyEof;
    }
    if (pos_ + offset >= tokens_.size()) {
        return tokens_.back();
    }
    return tokens_[pos_ + offset];
}

const Token& Parser::advance() {
    const Token& current = peek();
    if (!is_at_end()) {
        ++pos_;
    }
    return current;
}

bool Parser::check(TokenKind kind) const {
    return peek().kind == kind;
}

bool Parser::match(TokenKind kind) {
    if (check(kind)) {
        advance();
        return true;
    }
    return false;
}

const Token& Parser::expect(TokenKind kind, std::string_view msg) {
    if (check(kind)) {
        return advance();
    }
    parse_error(peek().loc, std::string(msg) + " (got " + std::string(token_kind_name(peek().kind)) + ")");
}

bool Parser::is_at_end() const {
    return tokens_.empty() || peek().kind == TokenKind::Eof;
}

// --- Statements ---

StmtPtr Parser::parse_stmt() {
    switch (peek().kind) {
        case TokenKind::KwIf:
        case TokenKind::KwWhile:
        case TokenKind::KwFor:
        case TokenKind::KwDef:
        case TokenKind::KwClass:
        case TokenKind::KwTry:
            return parse_compound_stmt();
        default:
            return parse_simple_stmt();
    }
}

StmtPtr Parser::parse_simple_stmt() {
    StmtPtr stmt = parse_small_stmt();

    if (match(TokenKind::Semicolon)) {
        if (check(TokenKind::Newline) || check(TokenKind::Dedent) || is_at_end()) {
            match(TokenKind::Newline);
        }
        return stmt;
    }

    if (!check(TokenKind::Dedent) && !is_at_end()) {
        expect(TokenKind::Newline, "Expected newline after statement");
    }
    return stmt;
}

StmtPtr Parser::parse_small_stmt() {
    SourceLocation loc = peek().loc;

    if (match(TokenKind::KwReturn)) {
        auto node = std::make_unique<ReturnStmt>();
        node->loc = loc;
        if (!check(TokenKind::Newline) && !check(TokenKind::Semicolon) &&
            !check(TokenKind::Dedent) && !is_at_end()) {
            node->value = parse_expr_or_tuple();
        }
        return node;
    }

    if (match(TokenKind::KwBreak)) {
        auto node = std::make_unique<BreakStmt>();
        node->loc = loc;
        return node;
    }

    if (match(TokenKind::KwContinue)) {
        auto node = std::make_unique<ContinueStmt>();
        node->loc = loc;
        return node;
    }

    if (match(TokenKind::KwPass)) {
        auto node = std::make_unique<PassStmt>();
        node->loc = loc;
        return node;
    }

    if (match(TokenKind::KwRaise)) {
        auto node = std::make_unique<RaiseStmt>();
        node->loc = loc;
        if (!check(TokenKind::Newline) && !check(TokenKind::Semicolon) &&
            !check(TokenKind::Dedent) && !is_at_end()) {
            node->exc = parse_expr();
        }
        return node;
    }

    if (match(TokenKind::KwDel)) {
        auto node = std::make_unique<DelStmt>();
        node->loc = loc;
        node->target = parse_expr_or_tuple(/*allow_in=*/false);
        validate_assign_target(node->target.get(), true);
        return node;
    }

    if (match(TokenKind::KwAssert)) {
        auto node = std::make_unique<AssertStmt>();
        node->loc = loc;
        node->test = parse_expr();
        if (match(TokenKind::Comma)) {
            node->msg = parse_expr();
        }
        return node;
    }

    ExprPtr lhs = parse_expr_or_tuple();

    if (match(TokenKind::Equal)) {
        validate_assign_target(lhs.get(), true);
        auto node = std::make_unique<AssignStmt>();
        node->loc = loc;
        node->target = std::move(lhs);
        node->value = parse_expr_or_tuple();
        return node;
    }

    if (is_aug_assign(peek().kind)) {
        validate_assign_target(lhs.get(), false);
        TokenKind op = advance().kind;
        auto node = std::make_unique<AugAssignStmt>();
        node->loc = loc;
        node->op = op;
        node->target = std::move(lhs);
        node->value = parse_expr();
        return node;
    }

    auto node = std::make_unique<ExprStmt>();
    node->loc = loc;
    node->expr = std::move(lhs);
    return node;
}

StmtPtr Parser::parse_compound_stmt() {
    switch (peek().kind) {
        case TokenKind::KwIf:    return parse_if_stmt();
        case TokenKind::KwWhile: return parse_while_stmt();
        case TokenKind::KwFor:   return parse_for_stmt();
        case TokenKind::KwDef:   return parse_funcdef();
        case TokenKind::KwClass: return parse_classdef();
        case TokenKind::KwTry:   return parse_try_stmt();
        default:
            parse_error(peek().loc, "Expected compound statement");
    }
}

StmtPtr Parser::parse_if_stmt() {
    SourceLocation loc = expect(TokenKind::KwIf, "Expected 'if'").loc;
    auto node = std::make_unique<IfStmt>();
    node->loc = loc;
    node->cond = parse_expr();
    expect(TokenKind::Colon, "Expected ':' after if condition");
    node->body = parse_block();

    while (match(TokenKind::KwElif)) {
        ElifBranch br;
        br.cond = parse_expr();
        expect(TokenKind::Colon, "Expected ':' after elif condition");
        br.body = parse_block();
        node->elifs.push_back(std::move(br));
    }

    if (match(TokenKind::KwElse)) {
        expect(TokenKind::Colon, "Expected ':' after else");
        node->else_body = parse_block();
    }

    return node;
}

StmtPtr Parser::parse_while_stmt() {
    SourceLocation loc = expect(TokenKind::KwWhile, "Expected 'while'").loc;
    auto node = std::make_unique<WhileStmt>();
    node->loc = loc;
    node->cond = parse_expr();
    expect(TokenKind::Colon, "Expected ':' after while condition");
    node->body = parse_block();

    if (match(TokenKind::KwElse)) {
        expect(TokenKind::Colon, "Expected ':' after else");
        node->else_body = parse_block();
    }

    return node;
}

StmtPtr Parser::parse_for_stmt() {
    SourceLocation loc = expect(TokenKind::KwFor, "Expected 'for'").loc;
    auto node = std::make_unique<ForStmt>();
    node->loc = loc;
    node->target = parse_expr_or_tuple(/*allow_in=*/false);
    validate_assign_target(node->target.get(), true);
    expect(TokenKind::KwIn, "Expected 'in' in for loop");
    node->iter = parse_expr_or_tuple();
    expect(TokenKind::Colon, "Expected ':' after for header");
    node->body = parse_block();

    if (match(TokenKind::KwElse)) {
        expect(TokenKind::Colon, "Expected ':' after else");
        node->else_body = parse_block();
    }

    return node;
}

StmtPtr Parser::parse_funcdef() {
    SourceLocation loc = expect(TokenKind::KwDef, "Expected 'def'").loc;
    auto node = std::make_unique<FuncDefStmt>();
    node->loc = loc;
    node->name = std::string(expect(TokenKind::Ident, "Expected function name").lexeme);

    expect(TokenKind::LParen, "Expected '(' after function name");
    if (!check(TokenKind::RParen)) {
        while (true) {
            Param param;
            param.name = std::string(expect(TokenKind::Ident, "Expected parameter name").lexeme);
            if (match(TokenKind::Equal)) {
                param.default_value = parse_expr();
            }
            node->params.push_back(std::move(param));
            if (!match(TokenKind::Comma)) {
                break;
            }
            if (check(TokenKind::RParen)) {
                break;
            }
        }
    }
    expect(TokenKind::RParen, "Expected ')' after parameter list");
    expect(TokenKind::Colon, "Expected ':' after function signature");
    node->body = parse_block();
    return node;
}

StmtPtr Parser::parse_classdef() {
    SourceLocation loc = expect(TokenKind::KwClass, "Expected 'class'").loc;
    auto node = std::make_unique<ClassDefStmt>();
    node->loc = loc;
    node->name = std::string(expect(TokenKind::Ident, "Expected class name").lexeme);

    if (match(TokenKind::LParen)) {
        if (!check(TokenKind::RParen)) {
            while (true) {
                node->bases.push_back(parse_expr());
                if (!match(TokenKind::Comma)) {
                    break;
                }
                if (check(TokenKind::RParen)) {
                    break;
                }
            }
        }
        expect(TokenKind::RParen, "Expected ')' after base classes");
    }

    expect(TokenKind::Colon, "Expected ':' after class header");
    node->body = parse_block();
    return node;
}

StmtPtr Parser::parse_try_stmt() {
    SourceLocation loc = expect(TokenKind::KwTry, "Expected 'try'").loc;
    auto node = std::make_unique<TryStmt>();
    node->loc = loc;
    expect(TokenKind::Colon, "Expected ':' after try");
    node->body = parse_block();

    while (match(TokenKind::KwExcept)) {
        ExceptHandler handler;
        if (!check(TokenKind::Colon)) {
            handler.type = parse_expr();
            if (match(TokenKind::KwAs)) {
                handler.name = std::string(expect(TokenKind::Ident, "Expected exception alias").lexeme);
            }
        }
        expect(TokenKind::Colon, "Expected ':' after except clause");
        handler.body = parse_block();
        node->handlers.push_back(std::move(handler));
    }

    if (match(TokenKind::KwFinally)) {
        expect(TokenKind::Colon, "Expected ':' after finally");
        node->finally_body = parse_block();
    }

    if (node->handlers.empty() && node->finally_body.empty()) {
        parse_error(loc, "'try' statement requires at least one 'except' or 'finally' clause");
    }

    return node;
}

std::vector<StmtPtr> Parser::parse_block() {
    std::vector<StmtPtr> body;
    if (match(TokenKind::Newline)) {
        expect(TokenKind::Indent, "Expected indented block");
        while (!check(TokenKind::Dedent) && !is_at_end()) {
            if (match(TokenKind::Newline)) {
                continue;
            }
            body.push_back(parse_stmt());
        }
        if (body.empty()) {
            parse_error(peek().loc, "Expected at least one statement in indented block");
        }
        expect(TokenKind::Dedent, "Expected dedent after block");
        return body;
    }

    body.push_back(parse_simple_stmt());
    return body;
}

// --- Pratt Expression Parser ---

ExprPtr Parser::parse_expr_or_tuple(bool allow_in) {
    SourceLocation loc = peek().loc;
    ExprPtr first = parse_expr(0, allow_in);
    if (!match(TokenKind::Comma)) {
        return first;
    }

    auto tup = std::make_unique<TupleExpr>();
    tup->loc = loc;
    tup->elements.push_back(std::move(first));

    while (!check(TokenKind::Equal) && !check(TokenKind::Newline) &&
           !check(TokenKind::Semicolon) && !check(TokenKind::Colon) &&
           !check(TokenKind::KwIn) && !check(TokenKind::Dedent) &&
           !is_at_end()) {
        tup->elements.push_back(parse_expr(0, allow_in));
        if (!match(TokenKind::Comma)) {
            break;
        }
    }
    return tup;
}

ExprPtr Parser::parse_expr(int min_bp, bool allow_in) {
    ExprPtr lhs = parse_prefix();

    while (true) {
        TokenKind op = peek().kind;
        bool two_tokens = false;

        if (op == TokenKind::KwNot && peek(1).kind == TokenKind::KwIn) {
            op = TokenKind::NotIn;
            two_tokens = true;
        } else if (op == TokenKind::KwIs && peek(1).kind == TokenKind::KwNot) {
            op = TokenKind::IsNot;
            two_tokens = true;
        }

        if (!allow_in && (op == TokenKind::KwIn || op == TokenKind::NotIn)) {
            break;
        }

        auto [left_bp, right_bp] = infix_bp(op);
        if (left_bp < min_bp) {
            break;
        }

        SourceLocation op_loc = peek().loc;
        advance();
        if (two_tokens) {
            advance();
        }

        ExprPtr rhs = parse_expr(right_bp);
        auto bin = std::make_unique<BinaryExpr>();
        bin->loc = op_loc;
        bin->op = op;
        bin->lhs = std::move(lhs);
        bin->rhs = std::move(rhs);
        lhs = std::move(bin);
    }

    return lhs;
}

ExprPtr Parser::parse_prefix() {
    SourceLocation loc = peek().loc;

    if (match(TokenKind::KwNot)) {
        auto node = std::make_unique<UnaryExpr>();
        node->loc = loc;
        node->op = TokenKind::KwNot;
        node->operand = parse_expr(6);
        return node;
    }

    if (check(TokenKind::Plus) || check(TokenKind::Minus) || check(TokenKind::Tilde)) {
        TokenKind op = advance().kind;
        auto node = std::make_unique<UnaryExpr>();
        node->loc = loc;
        node->op = op;
        node->operand = parse_expr(22);
        return node;
    }

    return parse_postfix(parse_atom());
}

ExprPtr Parser::parse_postfix(ExprPtr lhs) {
    while (true) {
        if (match(TokenKind::Dot)) {
            const Token& attr = expect(TokenKind::Ident, "Expected attribute name after '.'");
            auto node = std::make_unique<AttrExpr>();
            node->loc = attr.loc;
            node->object = std::move(lhs);
            node->attr = std::string(attr.lexeme);
            lhs = std::move(node);
        } else if (check(TokenKind::LParen)) {
            SourceLocation loc = advance().loc;
            auto node = std::make_unique<CallExpr>();
            node->loc = loc;
            node->callee = std::move(lhs);
            if (!check(TokenKind::RParen)) {
                while (true) {
                    node->args.push_back(parse_expr());
                    if (!match(TokenKind::Comma)) {
                        break;
                    }
                    if (check(TokenKind::RParen)) {
                        break;
                    }
                }
            }
            expect(TokenKind::RParen, "Expected ')' after call arguments");
            lhs = std::move(node);
        } else if (check(TokenKind::LBracket)) {
            SourceLocation loc = advance().loc;
            auto node = std::make_unique<SubscriptExpr>();
            node->loc = loc;
            node->object = std::move(lhs);
            node->index = parse_expr();
            expect(TokenKind::RBracket, "Expected ']' after subscript index");
            lhs = std::move(node);
        } else {
            break;
        }
    }
    return lhs;
}

ExprPtr Parser::parse_atom() {
    const Token& tok = peek();
    SourceLocation loc = tok.loc;

    if (match(TokenKind::Int)) {
        auto node = std::make_unique<IntLiteral>();
        node->loc = loc;
        try {
            node->value = std::stoll(strip_underscores(tok.lexeme));
        } catch (const std::exception&) {
            parse_error(loc, "Invalid 64-bit integer literal: " + std::string(tok.lexeme));
        }
        return node;
    }

    if (match(TokenKind::Float)) {
        auto node = std::make_unique<FloatLiteral>();
        node->loc = loc;
        try {
            node->value = std::stod(strip_underscores(tok.lexeme));
        } catch (const std::exception&) {
            parse_error(loc, "Invalid float literal: " + std::string(tok.lexeme));
        }
        return node;
    }

    if (match(TokenKind::String)) {
        auto node = std::make_unique<StringLiteral>();
        node->loc = loc;
        node->value = unescape_string(tok.lexeme, loc);
        return node;
    }

    if (match(TokenKind::KwTrue)) {
        auto node = std::make_unique<BoolLiteral>();
        node->loc = loc;
        node->value = true;
        return node;
    }

    if (match(TokenKind::KwFalse)) {
        auto node = std::make_unique<BoolLiteral>();
        node->loc = loc;
        node->value = false;
        return node;
    }

    if (match(TokenKind::KwNone)) {
        auto node = std::make_unique<NoneLiteral>();
        node->loc = loc;
        return node;
    }

    if (match(TokenKind::Ident)) {
        auto node = std::make_unique<NameExpr>();
        node->loc = loc;
        node->name = std::string(tok.lexeme);
        return node;
    }

    if (match(TokenKind::LParen)) {
        if (match(TokenKind::RParen)) {
            auto node = std::make_unique<TupleExpr>();
            node->loc = loc;
            return node;
        }

        ExprPtr first = parse_expr();
        if (match(TokenKind::Comma)) {
            auto tup = std::make_unique<TupleExpr>();
            tup->loc = loc;
            tup->elements.push_back(std::move(first));
            while (!check(TokenKind::RParen)) {
                tup->elements.push_back(parse_expr());
                if (!match(TokenKind::Comma)) {
                    break;
                }
            }
            expect(TokenKind::RParen, "Expected ')' after tuple");
            return tup;
        }

        expect(TokenKind::RParen, "Expected ')'");
        return first;
    }

    if (match(TokenKind::LBracket)) {
        auto lst = std::make_unique<ListExpr>();
        lst->loc = loc;
        if (!check(TokenKind::RBracket)) {
            while (true) {
                lst->elements.push_back(parse_expr());
                if (!match(TokenKind::Comma)) {
                    break;
                }
                if (check(TokenKind::RBracket)) {
                    break;
                }
            }
        }
        expect(TokenKind::RBracket, "Expected ']' after list literal");
        return lst;
    }

    if (match(TokenKind::LBrace)) {
        if (match(TokenKind::RBrace)) {
            auto dict = std::make_unique<DictExpr>();
            dict->loc = loc;
            return dict;
        }

        ExprPtr first = parse_expr();
        if (match(TokenKind::Colon)) {
            auto dict = std::make_unique<DictExpr>();
            dict->loc = loc;
            ExprPtr first_val = parse_expr();
            dict->entries.emplace_back(std::move(first), std::move(first_val));
            while (match(TokenKind::Comma)) {
                if (check(TokenKind::RBrace)) {
                    break;
                }
                ExprPtr k = parse_expr();
                expect(TokenKind::Colon, "Expected ':' in dict literal");
                ExprPtr v = parse_expr();
                dict->entries.emplace_back(std::move(k), std::move(v));
            }
            expect(TokenKind::RBrace, "Expected '}' after dict literal");
            return dict;
        }

        auto set = std::make_unique<SetExpr>();
        set->loc = loc;
        set->elements.push_back(std::move(first));
        while (match(TokenKind::Comma)) {
            if (check(TokenKind::RBrace)) {
                break;
            }
            set->elements.push_back(parse_expr());
        }
        expect(TokenKind::RBrace, "Expected '}' after set literal");
        return set;
    }

    parse_error(loc, "Unexpected token '" + std::string(token_kind_name(tok.kind)) + "' in expression");
}

std::pair<int, int> Parser::infix_bp(TokenKind kind) {
    switch (kind) {
        case TokenKind::KwOr:
            return {2, 3};
        case TokenKind::KwAnd:
            return {4, 5};
        case TokenKind::EqualEqual:
        case TokenKind::BangEqual:
        case TokenKind::Less:
        case TokenKind::LessEqual:
        case TokenKind::Greater:
        case TokenKind::GreaterEqual:
        case TokenKind::KwIn:
        case TokenKind::NotIn:
        case TokenKind::KwIs:
        case TokenKind::IsNot:
            return {8, 9};
        case TokenKind::Pipe:
            return {10, 11};
        case TokenKind::Caret:
            return {12, 13};
        case TokenKind::Amp:
            return {14, 15};
        case TokenKind::LeftShift:
        case TokenKind::RightShift:
            return {16, 17};
        case TokenKind::Plus:
        case TokenKind::Minus:
            return {18, 19};
        case TokenKind::Star:
        case TokenKind::Slash:
        case TokenKind::DoubleSlash:
        case TokenKind::Percent:
            return {20, 21};
        case TokenKind::DoubleStar:
            // Right-associative and tighter than unary +/-/~ (right BP 22)
            return {24, 23};
        default:
            return {-1, -1};
    }
}

// --- Helpers ---

bool Parser::is_aug_assign(TokenKind kind) {
    switch (kind) {
        case TokenKind::PlusEqual:
        case TokenKind::MinusEqual:
        case TokenKind::StarEqual:
        case TokenKind::SlashEqual:
        case TokenKind::DoubleSlashEqual:
        case TokenKind::PercentEqual:
            return true;
        default:
            return false;
    }
}

void Parser::validate_assign_target(const Expr* expr, bool allow_unpacking) {
    if (dynamic_cast<const NameExpr*>(expr) ||
        dynamic_cast<const AttrExpr*>(expr) ||
        dynamic_cast<const SubscriptExpr*>(expr)) {
        return;
    }

    if (allow_unpacking) {
        if (auto* tup = dynamic_cast<const TupleExpr*>(expr)) {
            if (tup->elements.empty()) {
                parse_error(expr->loc, "Cannot assign to empty tuple");
            }
            for (const auto& el : tup->elements) {
                validate_assign_target(el.get(), true);
            }
            return;
        }
        if (auto* lst = dynamic_cast<const ListExpr*>(expr)) {
            if (lst->elements.empty()) {
                parse_error(expr->loc, "Cannot assign to empty list");
            }
            for (const auto& el : lst->elements) {
                validate_assign_target(el.get(), true);
            }
            return;
        }
    }

    parse_error(expr->loc, "Invalid assignment target");
}

std::string Parser::unescape_string(std::string_view raw, const SourceLocation& loc) {
    std::size_t quote_len = 1;
    if (raw.size() >= 6 &&
        raw[0] == raw[1] && raw[1] == raw[2] &&
        raw[raw.size() - 1] == raw[0] &&
        raw[raw.size() - 2] == raw[0] &&
        raw[raw.size() - 3] == raw[0]) {
        quote_len = 3;
    }

    if (raw.size() < quote_len * 2) {
        parse_error(loc, "Malformed string literal");
    }

    std::string_view inner = raw.substr(quote_len, raw.size() - quote_len * 2);
    std::string out;
    out.reserve(inner.size());

    for (std::size_t i = 0; i < inner.size(); ++i) {
        if (inner[i] == '\\' && i + 1 < inner.size()) {
            char esc = inner[++i];
            switch (esc) {
                case 'n':  out.push_back('\n'); break;
                case 't':  out.push_back('\t'); break;
                case 'r':  out.push_back('\r'); break;
                case '\\': out.push_back('\\'); break;
                case '\'': out.push_back('\''); break;
                case '"':  out.push_back('"');  break;
                case '0':  out.push_back('\0'); break;
                default:
                    out.push_back('\\');
                    out.push_back(esc);
                    break;
            }
        } else {
            out.push_back(inner[i]);
        }
    }
    return out;
}

void dump_ast(const Module& mod, std::ostream& os) {
    os << "Module\n";
    dump_stmt_list(mod.body, os, 1);
}

} // namespace cppython
