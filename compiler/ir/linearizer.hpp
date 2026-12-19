#pragma once

#include "frontend/ast.hpp"
#include "ir/ir.hpp"

#include <cstddef>
#include <string>
#include <vector>
#include <unordered_map>

namespace cppython {

class Linearizer {
public:
    LinearProgram linearize(const Module& mod);

private:
    struct LoopContext {
        std::size_t fn_id = 0;
        std::vector<std::size_t> continue_jumps;
        std::vector<std::size_t> break_jumps;
    };

    std::size_t create_function(std::string name, std::vector<std::string> params);
    std::size_t emit(std::size_t fn_id, Instruction inst);

    // Note: pass fn_id (not LinearFunction&) so recursive FuncDefStmt calls that
    // push_back onto program_.functions never invalidate references.
    void emit_stmt(const Stmt* stmt, std::size_t fn_id);
    void emit_stmt_list(const std::vector<StmtPtr>& stmts, std::size_t fn_id);
    void emit_store_target(const Expr* target, std::size_t fn_id);
    void emit_expr(const Expr* expr, std::size_t fn_id);
    void emit_expr_list(const std::vector<ExprPtr>& exprs, std::size_t fn_id);
    void push_context(std::size_t fn_id);
    void patch_idx_to_jump_to_end(std::size_t fn_id, std::size_t idx);
    LinearProgram program_;
    std::vector<LoopContext> loop_stack_;
};

} // namespace cppython
