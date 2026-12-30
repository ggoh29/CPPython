#pragma once

#include <unordered_map>
#include "../objects/object.hpp"
#include "../frontend/ast.hpp"
#include "../objects/env.hpp"
#include "../ir/linearizer.hpp"
#include "../bytecode/bytecode.hpp"

namespace cppython {

    struct CallFrame {                                                                                                                                                                                                                                     
        std::size_t fn_id = 0; // which function's instructions we're running                                                                                                                                                                              
        std::size_t ip = 0;    // current instruction index in that function                                                                                                                                                                               
        Env* env = nullptr;          // THIS call's local scope
        bool discard_return = false; // drop return value (e.g. __init__, class body)
        std::size_t stack_base = 0;  // value_stack_ height on frame entry (for unwinding)                                                                                                                                                                                                  
    };

    struct ByteCallFrame {
        std::size_t fn_id = 0;       // which ByteFunction we're running
        std::size_t ip = 0;          // current instruction index
        std::size_t base = 0;        // value_stack_ index of local slot 0
        std::size_t return_slot = 0; // value_stack_ size to restore on Return
        Env* class_env = nullptr;    // non-null only while executing a class body
        bool discard_return = false; // drop return value (e.g. __init__, class body)
    };

    class Executor {
        public:
            Executor() = default;
            void execute(const LinearProgram& program);
            void execute(const ByteProgram& program);
    };

}
        