#include "vm/executor.hpp"

namespace cppython {

void Executor::execute(const LinearProgram& program) {
    // TODO:
    // 1. Reset value_stack_ / call_stack_ and push the entry frame:
    //    call_stack_.push_back(CallFrame{program.entry_id, 0, 0});
    // 2. While !call_stack_.empty():
    //    - Fetch current CallFrame& frame and const LinearFunction& fn = program.functions[frame.fn_id]
    //    - If frame.ip >= fn.code.size(), pop frame (implicit return) and continue
    //    - Fetch const Instruction& inst = fn.code[frame.ip++]
    //    - Switch on inst.op:
    //      * MakeFunc: allocate a FunctionObject wrapping fn_id and push onto value_stack_
    //      * StoreVar: pop Object* and bind name in symbol_table_ (or local frame)
    //      * LoadVar: look up name in locals / symbol_table_ and push Object*
    //      * PushInt: allocate Integer and push onto value_stack_
    //      * BinaryAdd: pop rhs, pop lhs, compute result Object*, push onto value_stack_
    //      * Call: pop argc args + callee FunctionObject, push new CallFrame
    //      * Return: pop return value, unwind frame's stack slice, pop frame, push result
    //      * Pop: discard top of value_stack_
    (void)program;
}

} // namespace cppython
