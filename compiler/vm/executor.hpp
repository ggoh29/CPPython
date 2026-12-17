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
        Env* env = nullptr;    // THIS call's local scope                                                                                                                                                                                                  
    };  

    class Executor {
            std::unordered_map<std::string, Object*> symbol_table_;
            std::unordered_map<std::string, std::vector<Object>*> function_table_;
        public:
            Executor() = default;
            void execute(const LinearProgram& program);
    };

}
        