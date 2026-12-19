#include "ir/linearizer.hpp"

#include <ostream>
#include <stdexcept>
#include <utility>
#include <iostream>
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

Op aug_assign_token_to_op(TokenKind op) {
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
    loop_stack_ = std::vector<LoopContext>{};

    for (const auto& stmt : mod.body) {
        emit_stmt(stmt.get(), program_.function_entry_id);
    }
    return std::move(program_);
}

void Linearizer::push_context(std::size_t fn_id){
    loop_stack_.push_back(LoopContext{fn_id, std::vector<std::size_t>{}, std::vector<std::size_t>{}});
}

void Linearizer::patch_idx_to_jump_to_end(std::size_t fn_id, std::size_t idx){
    program_.functions[fn_id].code[idx].operand = program_.functions[fn_id].code.size();
}


std::size_t Linearizer::create_function(std::string name, std::vector<std::string> params) {
    std::size_t id = program_.functions.size();
    LinearFunction fn;
    fn.name = std::move(name);
    fn.params = std::move(params);
    program_.functions.push_back(std::move(fn));
    return id;
}

std::size_t Linearizer::emit(std::size_t fn_id, Instruction inst) {
    std::size_t instruction_idx = program_.functions[fn_id].code.size();
    program_.functions[fn_id].code.push_back(std::move(inst));
    return instruction_idx;
}

void Linearizer::emit_stmt_list(const std::vector<StmtPtr>& stmts, std::size_t fn_id){
    for (const auto& stmt : stmts) {
        emit_stmt(stmt.get(), fn_id);
    }
}

void Linearizer::emit_stmt(const Stmt* stmt, std::size_t fn_id) {
    if (auto* es = dynamic_cast<const ExprStmt*>(stmt)) {
        emit_expr(es->expr.get(), fn_id);
        emit(fn_id, Instruction{Op::Pop});
    }
    else if (dynamic_cast<const BreakStmt*>(stmt)) {
        LoopContext& context = loop_stack_.back();
        context.break_jumps.push_back(emit(fn_id, Instruction{Op::Jump, 0}));
    } 
    else if (dynamic_cast<const ContinueStmt*>(stmt)) {
        LoopContext& context = loop_stack_.back();
        context.continue_jumps.push_back(emit(fn_id, Instruction{Op::Jump, 0}));
    }
    else if (auto* as = dynamic_cast<const AssignStmt*>(stmt)) {
        emit_expr(as->value.get(), fn_id);
        auto* target = dynamic_cast<const NameExpr*>(as->target.get());
        emit(fn_id, Instruction{Op::StoreVar, target->name});
    }
    else if (auto* aug = dynamic_cast<const AugAssignStmt*>(stmt)) {
        auto* target = dynamic_cast<const NameExpr*>(aug->target.get());
        emit(fn_id, Instruction{Op::LoadVar, target->name});
        emit_expr(aug->value.get(), fn_id);
        emit(fn_id, Instruction{aug_assign_token_to_op(aug->op)});
        emit(fn_id, Instruction{Op::StoreVar, target->name});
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
        } else {
            emit(fn_id, Instruction{Op::PushNone});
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
    else if (auto* ifs = dynamic_cast<const IfStmt*>(stmt)) {
        std::vector<size_t> end_jumps = std::vector<size_t>{}; 
        emit_expr(ifs->cond.get(), fn_id);
        std::size_t miss = emit(fn_id, Instruction{Op::JumpIfFalse, 0});
        emit_stmt_list(ifs->body, fn_id);
        if ((!(ifs->else_body.empty())) | (!(ifs->elifs.empty()))){
            end_jumps.push_back(emit(fn_id, Instruction{Op::Jump, 0}));
        }
        program_.functions[fn_id].code[miss].operand = program_.functions[fn_id].code.size();

        for (const auto& br : ifs->elifs) {
            emit_expr(br.cond.get(), fn_id);
            miss = emit(fn_id, Instruction{Op::JumpIfFalse, 0});
            emit_stmt_list(br.body, fn_id);
            end_jumps.push_back(emit(fn_id, Instruction{Op::Jump, 0}));
            program_.functions[fn_id].code[miss].operand = program_.functions[fn_id].code.size();
        }

        if (!ifs->else_body.empty()) {
            emit_stmt_list(ifs->else_body, fn_id);
        }

        std::size_t end_idx = program_.functions[fn_id].code.size();
        for (std::size_t idx : end_jumps){
            program_.functions[fn_id].code[idx].operand = end_idx;
        }
    }
    else if (auto* wh = dynamic_cast<const WhileStmt*>(stmt)) {
        push_context(fn_id);
        std::size_t start = program_.functions[fn_id].code.size();
        emit_expr(wh->cond.get(), fn_id);
        std::size_t cond_false = emit(fn_id, Instruction{Op::JumpIfFalse, 0});
        emit_stmt_list(wh->body, fn_id);
        emit(fn_id, Instruction{Op::Jump, start});
        patch_idx_to_jump_to_end(fn_id, cond_false);
        LoopContext context = std::move(loop_stack_.back());
        loop_stack_.pop_back();
        emit_stmt_list(wh->else_body, fn_id);
        for (std::size_t idx : context.continue_jumps){
            program_.functions[fn_id].code[idx].operand = start;
        }
        std::size_t end = program_.functions[fn_id].code.size();
        for (std::size_t idx : context.break_jumps){
            program_.functions[fn_id].code[idx].operand = end;
        }
    }
    else if (auto* fs = dynamic_cast<const ForStmt*>(stmt)) {
        emit_expr(fs->iter.get(), fn_id);
        emit(fn_id, Instruction(Op::GetIter));

        std::size_t loop_start = program_.functions[fn_id].code.size();
        std::size_t loop_exit = emit(fn_id, Instruction(Op::ForIter, 0));

        auto* target = dynamic_cast<const NameExpr*>(fs->target.get());
        emit(fn_id, Instruction{Op::StoreVar, target->name});

        push_context(fn_id);
        emit_stmt_list(fs->body, fn_id);
        emit(fn_id, Instruction(Op::Jump, loop_start));

        LoopContext context = std::move(loop_stack_.back());
        loop_stack_.pop_back();
        for (std::size_t idx : context.continue_jumps){
            program_.functions[fn_id].code[idx].operand = loop_start;
        }
        
        patch_idx_to_jump_to_end(fn_id, loop_exit);
        emit_stmt_list(fs->else_body, fn_id);

        if (context.break_jumps.size() != 0){
            // This first one means I finished the loop normally, no cleanup, so we jump past these pops
            std::size_t skip = emit(fn_id, Instruction{Op::Jump, 0});
            std::size_t break_target = program_.functions[fn_id].code.size();
            emit(fn_id, Instruction{Op::Pop});
            for (std::size_t idx : context.break_jumps){
                program_.functions[fn_id].code[idx].operand = break_target;
            }
            patch_idx_to_jump_to_end(fn_id, skip);
        }
    }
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
        if (!(bin->op == TokenKind::KwAnd ) && !(bin->op == TokenKind::KwOr ) )
        {
            emit_expr(bin->lhs.get(), fn_id);
            emit_expr(bin->rhs.get(), fn_id);
            emit(fn_id, Instruction{binary_token_to_op(bin->op)});
        }
        else if (bin->op == TokenKind::KwAnd){
            emit_expr(bin->lhs.get(), fn_id);
            std::size_t end = emit(fn_id, Instruction{Op::JumpIfFalseOrPop, 0});
            emit_expr(bin->rhs.get(), fn_id);
            program_.functions[fn_id].code[end].operand = program_.functions[fn_id].code.size();
        }
        else {
            emit_expr(bin->lhs.get(), fn_id);
            std::size_t end = emit(fn_id, Instruction{Op::JumpIfTrueOrPop, 0});
            emit_expr(bin->rhs.get(), fn_id);
            program_.functions[fn_id].code[end].operand = program_.functions[fn_id].code.size();
        }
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
