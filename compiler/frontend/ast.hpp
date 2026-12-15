#pragma once

#include "token.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace cppython {

struct Expr {
    SourceLocation loc;
    virtual ~Expr() = default;
};

struct Stmt {
    SourceLocation loc;
    virtual ~Stmt() = default;
};

using ExprPtr = std::unique_ptr<Expr>;
using StmtPtr = std::unique_ptr<Stmt>;

// --- Expressions ---

struct IntLiteral : Expr {
    std::int64_t value = 0;
};

struct FloatLiteral : Expr {
    double value = 0.0;
};

struct StringLiteral : Expr {
    std::string value;
};

struct BoolLiteral : Expr {
    bool value = false;
};

struct NoneLiteral : Expr {};

struct NameExpr : Expr {
    std::string name;
};

struct UnaryExpr : Expr {
    TokenKind op = TokenKind::Invalid;
    ExprPtr operand;
};

struct BinaryExpr : Expr {
    TokenKind op = TokenKind::Invalid;
    ExprPtr lhs;
    ExprPtr rhs;
};

struct CallExpr : Expr {
    ExprPtr callee;
    std::vector<ExprPtr> args;
};

struct AttrExpr : Expr {
    ExprPtr object;
    std::string attr;
};

struct SubscriptExpr : Expr {
    ExprPtr object;
    ExprPtr index;
};

struct ListExpr : Expr {
    std::vector<ExprPtr> elements;
};

struct TupleExpr : Expr {
    std::vector<ExprPtr> elements;
};

struct DictExpr : Expr {
    std::vector<std::pair<ExprPtr, ExprPtr>> entries;
};

struct SetExpr : Expr {
    std::vector<ExprPtr> elements;
};

// --- Statements ---

struct ExprStmt : Stmt {
    ExprPtr expr;
};

struct AssignStmt : Stmt {
    ExprPtr target;
    ExprPtr value;
};

struct AugAssignStmt : Stmt {
    TokenKind op = TokenKind::Invalid;
    ExprPtr target;
    ExprPtr value;
};

struct ReturnStmt : Stmt {
    ExprPtr value; // nullptr for bare `return`
};

struct BreakStmt : Stmt {};
struct ContinueStmt : Stmt {};
struct PassStmt : Stmt {};

struct RaiseStmt : Stmt {
    ExprPtr exc; // nullptr for bare `raise`
};

struct DelStmt : Stmt {
    ExprPtr target;
};

struct AssertStmt : Stmt {
    ExprPtr test;
    ExprPtr msg; // optional
};

struct ElifBranch {
    ExprPtr cond;
    std::vector<StmtPtr> body;
};

struct IfStmt : Stmt {
    ExprPtr cond;
    std::vector<StmtPtr> body;
    std::vector<ElifBranch> elifs;
    std::vector<StmtPtr> else_body;
};

struct WhileStmt : Stmt {
    ExprPtr cond;
    std::vector<StmtPtr> body;
    std::vector<StmtPtr> else_body;
};

struct ForStmt : Stmt {
    ExprPtr target;
    ExprPtr iter;
    std::vector<StmtPtr> body;
    std::vector<StmtPtr> else_body;
};

struct Param {
    std::string name;
    ExprPtr default_value; // optional
};

struct FuncDefStmt : Stmt {
    std::string name;
    std::vector<Param> params;
    std::vector<StmtPtr> body;
};

struct ClassDefStmt : Stmt {
    std::string name;
    std::vector<ExprPtr> bases;
    std::vector<StmtPtr> body;
};

struct ExceptHandler {
    ExprPtr type;            // nullptr for bare `except:`
    std::optional<std::string> name;
    std::vector<StmtPtr> body;
};

struct TryStmt : Stmt {
    std::vector<StmtPtr> body;
    std::vector<ExceptHandler> handlers;
    std::vector<StmtPtr> finally_body;
};

struct Module {
    std::vector<StmtPtr> body;
};

} // namespace cppython
