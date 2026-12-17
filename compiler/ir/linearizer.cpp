#include "ir/linearizer.hpp"

#include <ostream>
#include <stdexcept>
#include <utility>

namespace cppython {

namespace {

Op binary_token_to_op(TokenKind op) {
    switch (op) {
        case TokenKind::Plus:         return Op::BinaryAdd;
        case TokenKind::Minus:        return Op::BinarySub;
        case TokenKind::Star:         return Op::BinaryMul;
        case TokenKind::Slash:        return Op::BinaryDiv;
        case TokenKind::DoubleSlash:  return Op::BinaryFloorDiv;
        case TokenKind::Percent:      return Op::BinaryMod;
        case TokenKind::DoubleStar:   return Op::BinaryPow;
        case TokenKind::EqualEqual:   return Op::CompareEq;
        case TokenKind::BangEqual:    return Op::CompareNe;
        case TokenKind::Less:         return Op::CompareLt;
        case TokenKind::LessEqual:    return Op::CompareLe;
        case TokenKind::Greater:      return Op::CompareGt;
        case TokenKind::GreaterEqual: return Op::CompareGe;
        case TokenKind::KwIs:         return Op::CompareIs;
        case TokenKind::IsNot:        return Op::CompareIsNot;
        default:
            throw std::runtime_error(
                "Unsupported binary operator: " + std::string(token_kind_name(op))
            );
    }
}

Op unary_token_to_op(TokenKind op) {
    switch (op) {
        case TokenKind::Minus: return Op::UnaryNeg;
        case TokenKind::KwNot: return Op::UnaryNot;
        default:
            throw std::runtime_error(
                "Unsupported unary operator: " + std::string(token_kind_name(op))
            );
    }
}

[[maybe_unused]] Op aug_assign_token_to_op(TokenKind op) {
    switch (op) {
        case TokenKind::PlusEqual:        return Op::BinaryAdd;
        case TokenKind::MinusEqual:       return Op::BinarySub;
        case TokenKind::StarEqual:        return Op::BinaryMul;
        case TokenKind::SlashEqual:       return Op::BinaryDiv;
        case TokenKind::DoubleSlashEqual: return Op::BinaryFloorDiv;
        case TokenKind::PercentEqual:     return Op::BinaryMod;
        default:
            throw std::runtime_error(
                "Unsupported augmented assignment operator: " + std::string(token_kind_name(op))
            );
    }
}

} // namespace

LinearProgram Linearizer::linearize(const Module& mod) {
    program_ = LinearProgram{};
    program_.function_entry_id = create_function("<module>", {});

    for (const auto& stmt : mod.body) {
        emit_stmt(stmt.get(), program_.function_entry_id);
    }
    return std::move(program_);
}

std::size_t Linearizer::create_function(std::string name, std::vector<std::string> params) {
    std::size_t id = program_.functions.size();
    LinearFunction fn;
    fn.name = std::move(name);
    fn.params = std::move(params);
    program_.functions.push_back(std::move(fn));
    return id;
}

void Linearizer::emit(std::size_t fn_id, Instruction inst) {
    program_.functions[fn_id].code.push_back(std::move(inst));
}

void Linearizer::emit_stmt_list(const std::vector<StmtPtr>& stmts, std::size_t fn_id){
    for (const auto& stmt : stmts) {
        emit_stmt(stmt.get(), fn_id);
    }
}

void Linearizer::emit_stmt(const Stmt* stmt, std::size_t fn_id) {
    if (auto* es = dynamic_cast<const ExprStmt*>(stmt)) {
        emit_expr(es->expr.get(), fn_id);
        emit(program_.function_entry_id, Instruction{Op::Pop});
    } 
    else if (auto* fnc = dynamic_cast<const FuncDefStmt*>(stmt)) {
        std::vector<std::string> param_names;
        param_names.reserve(fnc->params.size());
        for (const auto& p : fnc->params) {
            param_names.push_back(p.name);
        }
        std::size_t id = create_function(fnc->name, std::move(param_names));

        emit_stmt_list(fnc->body, id);
        emit(id, Instruction{Op::PushNone});
        emit(id, Instruction{Op::Return});
        emit(fn_id, Instruction{Op::MakeFunc, id});
        emit(fn_id, Instruction{Op::StoreVar, fnc->name});
    }
    else if (auto* ret = dynamic_cast<const ReturnStmt*>(stmt)) {
        if (ret->value) {
            emit_expr(ret->value.get(), fn_id);
        }
        emit(fn_id, Instruction{Op::Return});
    }
    else if (auto* ast = dynamic_cast<const AssertStmt*>(stmt)) {
        emit_expr(ast->test.get(), fn_id);
        emit(fn_id, Instruction{Op::Assert});
        // TODO, add lazy msg evaluation
        // if (ast->msg) {
        //     dump_expr(ast->msg.get(), os, depth + 1);
        // }
    }
    // TODO: switch (stmt->kind) and static_cast<const ...Stmt*>(stmt):
    // - StmtKind::FuncDef: create_function(fn->name, param_names), emit fn->body into the new
    //   fn_id (plus fallback PushNone + Return), then emit MakeFunc(new_fn_id) + StoreVar(fn->name)
    //   into the enclosing fn_id.
    // - StmtKind::Return: emit_expr(ret->value) or PushNone, then emit Return.
    // - StmtKind::Expr: emit_expr(es->expr), then emit Pop to keep the stack balanced.
    // - StmtKind::Assign: emit_expr(as->value), then emit StoreVar(target_name).ss
    // - StmtKind::If / StmtKind::While: emit JumpIfFalse / Jump placeholders and patch jump targets.
    // - StmtKind::Assert: emit_expr(test), then emit Assert.
}

void Linearizer::emit_expr_list(const std::vector<ExprPtr>& exprs, std::size_t fn_id){
    for (const auto& expr : exprs) {
        emit_expr(expr.get(), fn_id);
    }
}

void Linearizer::emit_expr(const Expr* expr, std::size_t fn_id) {
    if (auto* n = dynamic_cast<const IntLiteral*>(expr)) {
        emit(fn_id, Instruction{Op::PushInt, n->value});
    } 
    else if (auto* f = dynamic_cast<const FloatLiteral*>(expr)) {
        emit(fn_id, Instruction{Op::PushFloat, f->value});
    } 
    // else if (auto* s = dynamic_cast<const StringLiteral*>(expr)) {
    //     emit(fn_id, Instruction{Op::PushFloat, n->value});
    // } 
    else if (auto* b = dynamic_cast<const BoolLiteral*>(expr)) {
        emit(fn_id, Instruction{Op::PushBool, b->value});
    }
    else if (dynamic_cast<const NoneLiteral*>(expr)) {
        emit(fn_id, Instruction{Op::PushNone});
    }
    else if (auto* u = dynamic_cast<const UnaryExpr*>(expr)) {
        emit_expr(u->operand.get(), fn_id);
        emit(fn_id, Instruction{unary_token_to_op(u->op)});
    }
    else if (auto* bin = dynamic_cast<const BinaryExpr*>(expr)) {
        emit_expr(bin->lhs.get(), fn_id);
        emit_expr(bin->rhs.get(), fn_id);
        emit(fn_id, Instruction{binary_token_to_op(bin->op)});
    }
    else if (auto* c = dynamic_cast<const CallExpr*>(expr)) {
        emit_expr(c->callee.get(), fn_id);
        emit_expr_list(c->args, fn_id);
        emit(fn_id, Instruction{Op::Call, c->args.size()});
    }
    else if (auto* v = dynamic_cast<const NameExpr*>(expr)) {
        emit(fn_id, Instruction{Op::LoadVar, v->name});
    }

}

void dump_program(const LinearProgram& program, std::ostream& os) {
    for (std::size_t fn_id = 0; fn_id < program.functions.size(); ++fn_id) {
        const auto& fn = program.functions[fn_id];
        os << "function [" << fn_id << "] " << fn.name << "(";
        for (std::size_t i = 0; i < fn.params.size(); ++i) {
            if (i > 0) os << ", ";
            os << fn.params[i];
        }
        os << "):\n";

        for (std::size_t ip = 0; ip < fn.code.size(); ++ip) {
            const auto& inst = fn.code[ip];
            os << "  " << ip << ": " << op_name(inst.op);
            std::visit([&](const auto& val) {
                using T = std::decay_t<decltype(val)>;
                if constexpr (std::is_same_v<T, std::monostate>) {
                    // no operand
                } else if constexpr (std::is_same_v<T, bool>) {
                    os << " " << (val ? "True" : "False");
                } else if constexpr (std::is_same_v<T, std::string>) {
                    os << " \"" << val << "\"";
                } else if constexpr (std::is_same_v<T, std::size_t>) {
                    os << " " << val;
                    if (inst.op == Op::MakeFunc && val < program.functions.size()) {
                        os << " (" << program.functions[val].name << ")";
                    }
                } else {
                    os << " " << val;
                }
            }, inst.operand);
            os << "\n";
        }
        os << "\n";
    }
}

} // namespace cppython
