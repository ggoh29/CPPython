#pragma once

#include <unordered_map>
#include "../objects/object.hpp"
#include "../frontend/ast.hpp"
#include "../objects/env.hpp"
#include "../ir/linearizer.hpp"

namespace cppython {

    struct CallFrame {                                                                                                                                                                                                                                     
        std::size_t fn_id = 0; // which function's instructions we're running                                                                                                                                                                              
        std::size_t ip = 0;    // current instruction index in that function                                                                                                                                                                               
        Env* env = nullptr;          // THIS call's local scope
        bool discard_return = false; // drop return value (e.g. __init__, class body)
        std::size_t stack_base = 0;  // value_stack_ height on frame entry (for unwinding)                                                                                                                                                                                                  
    };  

    class Executor {
        public:
            Executor() = default;
            void execute(const LinearProgram& program);
    };

}
        