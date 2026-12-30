#pragma once

#include "bytecode.hpp"
#include "../ir/ir.hpp"

namespace cppython {

class BytecodeCompiler {
public:
    static ByteProgram compile(const LinearProgram& program);
};

} // namespace cppython
