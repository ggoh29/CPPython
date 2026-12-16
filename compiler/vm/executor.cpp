#include "executor.hpp"
#include "../objects/object.hpp"

namespace cppython {

    void Executor::execute(const Module& mod) {
        const std::vector<StmtPtr>& stmts = mod.body;
        const std::vector<Object>& bytecode = new std::vector<Object>;
        for (auto& stmt : stmts) {
            if (auto* fn = dynamic_cast<const FuncDefStmt*>(stmt))

            stmt->print(); // Print the statement for debugging purposes
            // Here you would implement the logic to execute each statement.
            // This is a placeholder for demonstration purposes.
            // You would typically have a visitor pattern or similar to handle different statement types.
        }
    }



}