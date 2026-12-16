#include <unordered_map>
#include "../objects/object.hpp"
#include "../frontend/ast.hpp"

namespace cppython {

    class Executor {
            std::unordered_map<std::string, Object*> symbol_table_;
            std::unordered_map<std::string, std::vector<Stmt> function_table_;
        public:
            Executor() = default;
            void execute(const Module& mod);
    };

}
        