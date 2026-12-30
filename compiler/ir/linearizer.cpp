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
        case TokenKind::Amp:          return Op::BinaryBitAnd;
        case TokenKind::Pipe:         return Op::BinaryBitOr;
        case TokenKind::Caret:        return Op::BinaryBitXor;
        case TokenKind::LeftShift:    return Op::BinaryLShift;
        case TokenKind::RightShift:   return Op::BinaryRShift;
        case TokenKind::EqualEqual:   return Op::CompareEq;
        case TokenKind::BangEqual:    return Op::CompareNe;
        case TokenKind::Less:         return Op::CompareLt;
        case TokenKind::LessEqual:    return Op::CompareLe;
        case TokenKind::Greater:      return Op::CompareGt;
        case TokenKind::GreaterEqual: return Op::CompareGe;
        case TokenKind::KwIs:         return Op::CompareIs;
        case TokenKind::IsNot:        return Op::CompareIsNot;
        case TokenKind::KwIn:         return Op::CompareIn;
        case TokenKind::NotIn:        return Op::CompareNotIn;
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

void Linearizer::emit_store_target(const Expr* target, std::size_t fn_id) {
    if (target->kind == ExprKind::Name) {
        const auto* tgt = static_cast<const NameExpr*>(target);
        emit(fn_id, Instruction{Op::StoreVar, tgt->name});
    } 
    else if (target->kind == ExprKind::Subscript) {
        const auto* sub = static_cast<const SubscriptExpr*>(target);
        emit_expr(sub->object.get(), fn_id);
        emit_expr(sub->index.get(), fn_id);
        emit(fn_id, Instruction{Op::StoreSubscript});
    } 
    else if (target->kind == ExprKind::Tuple) {
        const auto* tple = static_cast<const TupleExpr*>(target);
        emit(fn_id, Instruction{Op::UnpackSequence, tple->elements.size()});
        for (const auto& element : tple->elements){
            emit_store_target(element.get(), fn_id);
        }
    }
    else if (target->kind == ExprKind::Attr) {
        const auto* attr = static_cast<const AttrExpr*>(target);
        emit_expr(attr->object.get(), fn_id);
        emit(fn_id, Instruction{Op::StoreAttr, attr->attr});
    }
    else {
        throw std::runtime_error("TODO: non-name target in AugAssignStmt");
    }
}

void Linearizer::emit_stmt(const Stmt* stmt, std::size_t fn_id) {
    switch (stmt->kind) {
        case StmtKind::Expr: {
            const auto* es = static_cast<const ExprStmt*>(stmt);
            emit_expr(es->expr.get(), fn_id);
            emit(fn_id, Instruction{Op::Pop});
            break;
        }
        case StmtKind::Assign: {
            const auto* as = static_cast<const AssignStmt*>(stmt);
            emit_expr(as->value.get(), fn_id);
            emit_store_target(as->target.get(), fn_id);
            break;
        }
        case StmtKind::AugAssign: {
            const auto* aug = static_cast<const AugAssignStmt*>(stmt);
            emit_expr(aug->target.get(), fn_id);
            emit_expr(aug->value.get(), fn_id);
            emit(fn_id, Instruction{aug_assign_token_to_op(aug->op)});
            emit_store_target(aug->target.get(), fn_id);
            break;
        }
        case StmtKind::Return: {
            const auto* ret = static_cast<const ReturnStmt*>(stmt);
            if (ret->value) {
                emit_expr(ret->value.get(), fn_id);
            } else {
                emit(fn_id, Instruction{Op::PushNone});
            }
            emit(fn_id, Instruction{Op::Return});
            break;
        }
        case StmtKind::Break: {
            LoopContext& context = loop_stack_.back();
            context.break_jumps.push_back(emit(fn_id, Instruction{Op::Jump, 0}));
            break;
        }
        case StmtKind::Continue: {
            LoopContext& context = loop_stack_.back();
            context.continue_jumps.push_back(emit(fn_id, Instruction{Op::Jump, 0}));
            break;
        }
        case StmtKind::Pass: {
            break;
        }
        case StmtKind::Raise: {
            throw std::runtime_error("TODO: StmtKind::Raise");
        }
        case StmtKind::Del: {
            const auto* del = static_cast<const DelStmt*>(stmt);
            if (del->target->kind == ExprKind::Subscript) {
                const auto* sub = static_cast<const SubscriptExpr*>(del->target.get());
                emit_expr(sub->object.get(), fn_id);
                emit_expr(sub->index.get(), fn_id);
                emit(fn_id, Instruction{Op::DeleteSubscript});
            } else {
                throw std::runtime_error("TODO: non-subscript target in DelStmt");
            }
            break;
        }
        case StmtKind::Assert: {
            const auto* ast = static_cast<const AssertStmt*>(stmt);
            emit_expr(ast->test.get(), fn_id);
            emit(fn_id, Instruction{Op::Assert});
            // TODO, add lazy msg evaluation
            // if (ast->msg) {
            //     dump_expr(ast->msg.get(), os, depth + 1);
            // }
            break;
        }
        case StmtKind::If: {
            const auto* ifs = static_cast<const IfStmt*>(stmt);
            std::vector<size_t> end_jumps = std::vector<size_t>{};
            emit_expr(ifs->cond.get(), fn_id);
            std::size_t miss = emit(fn_id, Instruction{Op::JumpIfFalse, 0});
            emit_stmt_list(ifs->body, fn_id);
            if ((!(ifs->else_body.empty())) | (!(ifs->elifs.empty()))) {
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
            for (std::size_t idx : end_jumps) {
                program_.functions[fn_id].code[idx].operand = end_idx;
            }
            break;
        }
        case StmtKind::While: {
            const auto* wh = static_cast<const WhileStmt*>(stmt);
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
            for (std::size_t idx : context.continue_jumps) {
                program_.functions[fn_id].code[idx].operand = start;
            }
            std::size_t end = program_.functions[fn_id].code.size();
            for (std::size_t idx : context.break_jumps) {
                program_.functions[fn_id].code[idx].operand = end;
            }
            break;
        }
        case StmtKind::For: {
            const auto* fs = static_cast<const ForStmt*>(stmt);
            emit_expr(fs->iter.get(), fn_id);
            emit(fn_id, Instruction{Op::GetIter});

            std::size_t loop_start = program_.functions[fn_id].code.size();
            std::size_t loop_exit = emit(fn_id, Instruction{Op::ForIter, 0});

            emit_store_target(fs->target.get(), fn_id); 

            push_context(fn_id);
            emit_stmt_list(fs->body, fn_id);
            emit(fn_id, Instruction{Op::Jump, loop_start});

            LoopContext context = std::move(loop_stack_.back());
            loop_stack_.pop_back();
            for (std::size_t idx : context.continue_jumps) {
                program_.functions[fn_id].code[idx].operand = loop_start;
            }

            patch_idx_to_jump_to_end(fn_id, loop_exit);
            emit_stmt_list(fs->else_body, fn_id);

            if (context.break_jumps.size() != 0) {
                // This first one means I finished the loop normally, no cleanup, so we jump past these pops
                std::size_t skip = emit(fn_id, Instruction{Op::Jump, 0});
                std::size_t break_target = program_.functions[fn_id].code.size();
                emit(fn_id, Instruction{Op::Pop});
                for (std::size_t idx : context.break_jumps) {
                    program_.functions[fn_id].code[idx].operand = break_target;
                }
                patch_idx_to_jump_to_end(fn_id, skip);
            }
            break;
        }
        case StmtKind::FuncDef: {
            const auto* fnc = static_cast<const FuncDefStmt*>(stmt);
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
            break;
        }
        case StmtKind::ClassDef: {
            const auto* cls = static_cast<const ClassDefStmt*>(stmt);
            std::size_t id = create_function(cls->name, {});
            program_.functions[id].is_class_body = true;
            emit_stmt_list(cls->body, id);
            emit(id, Instruction{Op::PushNone});
            emit(id, Instruction{Op::Return});

            emit(fn_id, Instruction{Op::PushString, cls->name});
            emit(fn_id, Instruction{Op::MakeFunc, id});
            emit_expr_list(cls->bases, fn_id); 
            emit(fn_id, Instruction{Op::BuildClass, cls->bases.size()});
            emit(fn_id, Instruction{Op::StoreVar, cls->name});
            
            break;
        }
        case StmtKind::Try: {
            throw std::runtime_error("TODO: StmtKind::Try");
        }
    }
}

void Linearizer::emit_expr_list(const std::vector<ExprPtr>& exprs, std::size_t fn_id){
    for (const auto& expr : exprs) {
        emit_expr(expr.get(), fn_id);
    }
}

void Linearizer::emit_expr(const Expr* expr, std::size_t fn_id) {
    switch (expr->kind) {
        case ExprKind::IntLiteral: {
            const auto* n = static_cast<const IntLiteral*>(expr);
            emit(fn_id, Instruction{Op::PushInt, n->value});
            break;
        }
        case ExprKind::FloatLiteral: {
            const auto* f = static_cast<const FloatLiteral*>(expr);
            emit(fn_id, Instruction{Op::PushFloat, f->value});
            break;
        }
        case ExprKind::StringLiteral: {
            const auto* str = static_cast<const StringLiteral*>(expr);
            emit(fn_id, Instruction{Op::PushString, str->value});
            break;
        }
        case ExprKind::BoolLiteral: {
            const auto* b = static_cast<const BoolLiteral*>(expr);
            emit(fn_id, Instruction{Op::PushBool, b->value});
            break;
        }
        case ExprKind::NoneLiteral: {
            emit(fn_id, Instruction{Op::PushNone});
            break;
        }
        case ExprKind::Name: {
            const auto* v = static_cast<const NameExpr*>(expr);
            emit(fn_id, Instruction{Op::LoadVar, v->name});
            break;
        }
        case ExprKind::Unary: {
            const auto* u = static_cast<const UnaryExpr*>(expr);
            emit_expr(u->operand.get(), fn_id);
            emit(fn_id, Instruction{unary_token_to_op(u->op)});
            break;
        }
        case ExprKind::Binary: {
            const auto* bin = static_cast<const BinaryExpr*>(expr);
            if (!(bin->op == TokenKind::KwAnd) && !(bin->op == TokenKind::KwOr)) {
                emit_expr(bin->lhs.get(), fn_id);
                emit_expr(bin->rhs.get(), fn_id);
                emit(fn_id, Instruction{binary_token_to_op(bin->op)});
            } else if (bin->op == TokenKind::KwAnd) {
                emit_expr(bin->lhs.get(), fn_id);
                std::size_t end = emit(fn_id, Instruction{Op::JumpIfFalseOrPop, 0});
                emit_expr(bin->rhs.get(), fn_id);
                patch_idx_to_jump_to_end(fn_id, end);
            } else {
                emit_expr(bin->lhs.get(), fn_id);
                std::size_t end = emit(fn_id, Instruction{Op::JumpIfTrueOrPop, 0});
                emit_expr(bin->rhs.get(), fn_id);
                patch_idx_to_jump_to_end(fn_id, end);
            }
            break;
        }
        case ExprKind::Call: {
            const auto* c = static_cast<const CallExpr*>(expr);
            emit_expr(c->callee.get(), fn_id);
            emit_expr_list(c->args, fn_id);
            emit(fn_id, Instruction{Op::Call, c->args.size()});
            break;
        }
        case ExprKind::Attr: {
            const auto* attr = static_cast<const AttrExpr*>(expr);
            emit_expr(attr->object.get(), fn_id );
            emit(fn_id, Instruction{Op::LoadAttr, attr->attr});
            break;
            // throw std::runtime_error("TODO: ExprKind::Attr");
        }
        case ExprKind::Subscript: {
            const auto* sub = static_cast<const SubscriptExpr*>(expr);
            emit_expr(sub->object.get(), fn_id);
            emit_expr(sub->index.get(), fn_id);
            emit(fn_id, Instruction{Op::LoadSubscript});
            break;
        }
        case ExprKind::List: {
            const auto* lst = static_cast<const ListExpr*>(expr);
            emit_expr_list(lst->elements, fn_id);
            emit(fn_id, Instruction{Op::BuildList, lst->elements.size()});
            break;
        }
        case ExprKind::Tuple: {
            const auto* tple = static_cast<const TupleExpr*>(expr);
            emit_expr_list(tple->elements, fn_id);
            emit(fn_id, Instruction{Op::BuildTuple, tple->elements.size()});
            break;
        }
        case ExprKind::Dict: {
            const auto* dict = static_cast<const DictExpr*>(expr);
            for (const auto& [key, value] : dict->entries){
                emit_expr(key.get(), fn_id);
                emit_expr(value.get(), fn_id);
            }
            emit(fn_id, Instruction{Op::BuildDict, dict->entries.size()});
            break;
        }
        case ExprKind::Set: {
            const auto* set = static_cast<const SetExpr*>(expr);
            emit_expr_list(set->elements, fn_id);
            emit(fn_id, Instruction{Op::BuildSet, set->elements.size()});
            break;
        }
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
