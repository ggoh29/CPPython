#pragma once

#include "ir/ir.hpp"
#include "objects/object.hpp"

#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>

namespace cppython {

struct CallFrame {
    std::size_t fn_id = 0;
    std::size_t ip = 0;
    std::size_t stack_base = 0;
};

class Executor {
public:
    Executor() = default;

    void execute(const LinearProgram& program);

private:
    std::unordered_map<std::string, Object*> symbol_table_;
    std::vector<Object*> value_stack_;
    std::vector<CallFrame> call_stack_;
};

} // namespace cppython
