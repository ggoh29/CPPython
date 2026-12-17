#pragma once

#include "token.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace cppython {

enum class ExprKind {
    IntLiteral,
    FloatLiteral,
    StringLiteral,
    BoolLiteral,
    NoneLiteral,
    Name,
    Unary,
    Binary,
    Call,
    Attr,
    Subscript,
    List,
    Tuple,
    Dict,
    Set,
};

enum class StmtKind {
    Expr,
    Assign,
    AugAssign,
    Return,
    Break,
    Continue,
    Pass,
    Raise,
    Del,
    Assert,
    If,
    While,
    For,
    FuncDef,
    ClassDef,
    Try,
};

struct Expr {
    ExprKind kind;
    SourceLocation loc;

    explicit Expr(ExprKind k) : kind(k) {}
    virtual ~Expr() = default;
};

struct Stmt {
    StmtKind kind;
    SourceLocation loc;

    explicit Stmt(StmtKind k) : kind(k) {}
    virtual ~Stmt() = default;
};

using ExprPtr = std::unique_ptr<Expr>;
using StmtPtr = std::unique_ptr<Stmt>;

// --- Expressions ---

struct IntLiteral : Expr {
    std::int64_t value = 0;
    IntLiteral() : Expr(ExprKind::IntLiteral) {}
};

struct FloatLiteral : Expr {
    double value = 0.0;
    FloatLiteral() : Expr(ExprKind::FloatLiteral) {}
};

struct StringLiteral : Expr {
    std::string value;
    StringLiteral() : Expr(ExprKind::StringLiteral) {}
};

struct BoolLiteral : Expr {
    bool value = false;
    BoolLiteral() : Expr(ExprKind::BoolLiteral) {}
};

struct NoneLiteral : Expr {
    NoneLiteral() : Expr(ExprKind::NoneLiteral) {}
};

struct NameExpr : Expr {
    std::string name;
    NameExpr() : Expr(ExprKind::Name) {}
};

struct UnaryExpr : Expr {
    TokenKind op = TokenKind::Invalid;
    ExprPtr operand;
    UnaryExpr() : Expr(ExprKind::Unary) {}
};

struct BinaryExpr : Expr {
    TokenKind op = TokenKind::Invalid;
    ExprPtr lhs;
    ExprPtr rhs;
    BinaryExpr() : Expr(ExprKind::Binary) {}
};

struct CallExpr : Expr {
    ExprPtr callee;
    std::vector<ExprPtr> args;
    CallExpr() : Expr(ExprKind::Call) {}
};

struct AttrExpr : Expr {
    ExprPtr object;
    std::string attr;
    AttrExpr() : Expr(ExprKind::Attr) {}
};

struct SubscriptExpr : Expr {
    ExprPtr object;
    ExprPtr index;
    SubscriptExpr() : Expr(ExprKind::Subscript) {}
};

struct ListExpr : Expr {
    std::vector<ExprPtr> elements;
    ListExpr() : Expr(ExprKind::List) {}
};

struct TupleExpr : Expr {
    std::vector<ExprPtr> elements;
    TupleExpr() : Expr(ExprKind::Tuple) {}
};

struct DictExpr : Expr {
    std::vector<std::pair<ExprPtr, ExprPtr>> entries;
    DictExpr() : Expr(ExprKind::Dict) {}
};

struct SetExpr : Expr {
    std::vector<ExprPtr> elements;
    SetExpr() : Expr(ExprKind::Set) {}
};

// --- Statements ---

struct ExprStmt : Stmt {
    ExprPtr expr;
    ExprStmt() : Stmt(StmtKind::Expr) {}
};

struct AssignStmt : Stmt {
    ExprPtr target;
    ExprPtr value;
    AssignStmt() : Stmt(StmtKind::Assign) {}
};

struct AugAssignStmt : Stmt {
    TokenKind op = TokenKind::Invalid;
    ExprPtr target;
    ExprPtr value;
    AugAssignStmt() : Stmt(StmtKind::AugAssign) {}
};

struct ReturnStmt : Stmt {
    ExprPtr value; // nullptr for bare `return`
    ReturnStmt() : Stmt(StmtKind::Return) {}
};

struct BreakStmt : Stmt {
    BreakStmt() : Stmt(StmtKind::Break) {}
};

struct ContinueStmt : Stmt {
    ContinueStmt() : Stmt(StmtKind::Continue) {}
};

struct PassStmt : Stmt {
    PassStmt() : Stmt(StmtKind::Pass) {}
};

struct RaiseStmt : Stmt {
    ExprPtr exc; // nullptr for bare `raise`
    RaiseStmt() : Stmt(StmtKind::Raise) {}
};

struct DelStmt : Stmt {
    ExprPtr target;
    DelStmt() : Stmt(StmtKind::Del) {}
};

struct AssertStmt : Stmt {
    ExprPtr test;
    ExprPtr msg; // optional
    AssertStmt() : Stmt(StmtKind::Assert) {}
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
    IfStmt() : Stmt(StmtKind::If) {}
};

struct WhileStmt : Stmt {
    ExprPtr cond;
    std::vector<StmtPtr> body;
    std::vector<StmtPtr> else_body;
    WhileStmt() : Stmt(StmtKind::While) {}
};

struct ForStmt : Stmt {
    ExprPtr target;
    ExprPtr iter;
    std::vector<StmtPtr> body;
    std::vector<StmtPtr> else_body;
    ForStmt() : Stmt(StmtKind::For) {}
};

struct Param {
    std::string name;
    ExprPtr default_value; // optional
};

struct FuncDefStmt : Stmt {
    std::string name;
    std::vector<Param> params;
    std::vector<StmtPtr> body;
    FuncDefStmt() : Stmt(StmtKind::FuncDef) {}
};

struct ClassDefStmt : Stmt {
    std::string name;
    std::vector<ExprPtr> bases;
    std::vector<StmtPtr> body;
    ClassDefStmt() : Stmt(StmtKind::ClassDef) {}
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
    TryStmt() : Stmt(StmtKind::Try) {}
};

struct Module {
    std::vector<StmtPtr> body;
};

} // namespace cppython
