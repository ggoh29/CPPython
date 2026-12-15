#pragma once

#include "token.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>
#include <iostream>

namespace cppython {

struct Expr {
    SourceLocation loc;
    virtual ~Expr() = default;
    virtual void print() const {}
};

struct Stmt {
    SourceLocation loc;
    virtual ~Stmt() = default;
    virtual void print() const {std::cout << "Stmt" << std::endl;}
};

using ExprPtr = std::unique_ptr<Expr>;
using StmtPtr = std::unique_ptr<Stmt>;

// --- Expressions ---

struct IntLiteral : Expr {
    std::int64_t value = 0;
    void print() const override {std::cout << "IntLiteral: " << value << std::endl;}
};

struct FloatLiteral : Expr {
    double value = 0.0;
    void print() const override {std::cout << "FloatLiteral: " << value << std::endl;}
};

struct StringLiteral : Expr {
    std::string value;
    void print() const override {std::cout << "StringLiteral: " << value << std::endl;}
};

struct BoolLiteral : Expr {
    bool value = false;
    void print() const override {std::cout << "BoolLiteral: " << value << std::endl;}
};

struct NoneLiteral : Expr {};

struct NameExpr : Expr {
    std::string name;
    void print() const override {std::cout << "NameExpr: " << name << std::endl;}
};

struct UnaryExpr : Expr {
    TokenKind op = TokenKind::Invalid;
    ExprPtr operand;
    void print() const override {
        std::cout << "UnaryExpr: " << token_kind_name(op) << std::endl;
        if (operand) {
            operand->print();
        }
    }
};

struct BinaryExpr : Expr {
    TokenKind op = TokenKind::Invalid;
    ExprPtr lhs;
    ExprPtr rhs;
    void print() const override {
        std::cout << "BinaryExpr: " << token_kind_name(op) << std::endl;
        if (lhs) {
            lhs->print();
        }
        if (rhs) {
            rhs->print();
        }
    }
};

struct CallExpr : Expr {
    ExprPtr callee;
    std::vector<ExprPtr> args;
    void print() const override {
        std::cout << "CallExpr" << std::endl;
        if (callee) {
            callee->print();
        }
        for (const auto& arg : args) {
            if (arg) {
                arg->print();
            }
        }
    }
};

struct AttrExpr : Expr {
    ExprPtr object;
    std::string attr;
    void print() const override {
        std::cout << "AttrExpr: " << attr << std::endl;
        if (object) {
            object->print();
        }
    }
};

struct SubscriptExpr : Expr {
    ExprPtr object;
    ExprPtr index;
    void print() const override {
        std::cout << "SubscriptExpr" << std::endl;
        if (object) {
            object->print();
        }
        if (index) {
            index->print();
        }
    }
};

struct ListExpr : Expr {
    std::vector<ExprPtr> elements;
    void print() const override{
        std::cout << "ListExpr" << std::endl;
        for (const auto& element : elements) {
            if (element) {
                element->print();
            }
        }
    }
};

struct TupleExpr : Expr {
    std::vector<ExprPtr> elements;
    void print() const override {
        std::cout << "TupleExpr" << std::endl;
        for (const auto& element : elements) {
            if (element) {
                element->print();
            }
        }
    }
};

struct DictExpr : Expr {
    std::vector<std::pair<ExprPtr, ExprPtr>> entries;
    void print() const override{
        std::cout << "DictExpr" << std::endl;
        for (const auto& entry : entries) {
            if (entry.first) {
                entry.first->print();
            }
            if (entry.second) {
                entry.second->print();
            }
        }
    }
};

struct SetExpr : Expr {
    std::vector<ExprPtr> elements;
    void print() const override {
        std::cout << "SetExpr" << std::endl;
        for (const auto& element : elements) {
            if (element) {
                element->print();
            }
        }
    }
};

// --- Statements ---

struct ExprStmt : Stmt {
    ExprPtr expr;
    void print() const override {
        std::cout << "ExprStmt" << std::endl;
        if (expr) {
            expr->print();
        }
    }
};

struct AssignStmt : Stmt {
    ExprPtr target;
    ExprPtr value;
    void print() const override {
        std::cout << "AssignStmt" << std::endl;
        if (target) {
            target->print();
        }
        if (value) {
            value->print();
        }
    }
};

struct AugAssignStmt : Stmt {
    TokenKind op = TokenKind::Invalid;
    ExprPtr target;
    ExprPtr value;
    void print() const override {
        std::cout << "AugAssignStmt" << std::endl;
        if (target) {
            target->print();
        }
        if (value) {
            value->print();
        }
    }
};

struct ReturnStmt : Stmt {
    ExprPtr value; // nullptr for bare `return`
    void print() const override {
        std::cout << "ReturnStmt" << std::endl;
        if (value) {
            value->print();
        }
    }
};

struct BreakStmt : Stmt {};
struct ContinueStmt : Stmt {};
struct PassStmt : Stmt {};

struct RaiseStmt : Stmt {
    ExprPtr exc; // nullptr for bare `raise`
    void print() const override {
        std::cout << "RaiseStmt" << std::endl;
        if (exc) {
            exc->print();
        }
    }
};

struct DelStmt : Stmt {
    ExprPtr target;
    void print() const override {
        std::cout << "DelStmt" << std::endl;
        if (target) {
            target->print();
        }
    }
};

struct AssertStmt : Stmt {
    ExprPtr test;
    ExprPtr msg; // optional
    void print() const override {
        std::cout << "AssertStmt" << std::endl;
        if (test) {
            test->print();
        }
        if (msg) {
            msg->print();
        }
    }
};

struct ElifBranch {
    ExprPtr cond;
    std::vector<StmtPtr> body;
    void print() const {
        std::cout << "ElifBranch" << std::endl;
        if (cond) {
            cond->print();
        }
        for (const auto& stmt : body) {
            if (stmt) {
                stmt->print();
            }
        }
    }
};

struct IfStmt : Stmt {
    ExprPtr cond;
    std::vector<StmtPtr> body;
    std::vector<ElifBranch> elifs;
    std::vector<StmtPtr> else_body;
    void print() const override {
        std::cout << "IfStmt" << std::endl;
        if (cond) {
            cond->print();
        }
        for (const auto& stmt : body) {
            if (stmt) {
                stmt->print();
            }
        }
        for (const auto& elif : elifs) {
            elif.print();
        }
        for (const auto& stmt : else_body) {
            if (stmt) {
                stmt->print();
            }
        }
    }
};

struct WhileStmt : Stmt {
    ExprPtr cond;
    std::vector<StmtPtr> body;
    std::vector<StmtPtr> else_body;
    void print() const override {
        std::cout << "WhileStmt" << std::endl;
        cond->print();
        for (const auto& stmt : body) {
            stmt->print();
            }

        for (const auto& stmt : else_body) {
            stmt->print();
        }
    }
};

struct ForStmt : Stmt {
    ExprPtr target;
    ExprPtr iter;
    std::vector<StmtPtr> body;
    std::vector<StmtPtr> else_body;
    void print() const override {
        std::cout << "ForStmt" << std::endl;
        if (target) {
            target->print();
        }
        if (iter) {
            iter->print();
        }
        for (const auto& stmt : body) {
            stmt->print();
        }
        for (const auto& stmt : else_body) {
            stmt->print();
        }
    }
};

struct Param {
    std::string name;
    ExprPtr default_value; // optional
};

struct FuncDefStmt : Stmt {
    std::string name;
    std::vector<Param> params;
    std::vector<StmtPtr> body;
    void print() const override {
        std::cout << "FuncDefStmt: " << name << std::endl;
        for (const auto& param : params) {
            std::cout << "Param: " << param.name;
            if (param.default_value) {
                std::cout << " = ";
                param.default_value->print();
            }
            std::cout << std::endl;
        }
        for (const auto& stmt : body) {
            stmt->print();
        }
    }
};

struct ClassDefStmt : Stmt {
    std::string name;
    std::vector<ExprPtr> bases;
    std::vector<StmtPtr> body;
    void print() const override {
        std::cout << "ClassDefStmt: " << name << std::endl;
        for (const auto& base : bases) {
            base->print();
        }
        for (const auto& stmt : body) {
            stmt->print();
        }
    }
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
    void print() const {
        std::cout << "Module" << std::endl;
        for (const auto& stmt : body) {
            stmt->print();
        }
    }
};

} // namespace cppython
