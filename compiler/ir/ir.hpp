#pragma once

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace cppython {

enum class Op {
    // Stack & constants
    PushInt,
    PushFloat,
    PushBool,
    PushString,
    PushNone,
    Pop,

    // Variables
    LoadVar,
    StoreVar,

    // Functions & calls
    MakeFunc,
    Call,
    Return,

    // Unary & binary operators
    UnaryNeg,
    UnaryNot,
    BinaryAdd,
    BinarySub,
    BinaryMul,
    BinaryDiv,
    BinaryFloorDiv,
    BinaryMod,
    BinaryPow,
    BinaryBitAnd,
    BinaryBitOr,
    BinaryBitXor,
    BinaryLShift,
    BinaryRShift,

    // Comparisons
    CompareEq,
    CompareNe,
    CompareLt,
    CompareLe,
    CompareGt,
    CompareGe,
    CompareIs,
    CompareIsNot,
    CompareIn,
    CompareNotIn,

    // Control flow & checks
    Jump,
    JumpIfFalse,
    JumpIfFalseOrPop,
    JumpIfTrueOrPop,

    GetIter,
    ForIter,

    // Containers & attributes
    BuildList,
    BuildTuple,
    BuildSet,
    BuildDict,
    BuildClass,
    UnpackSequence,
    LoadSubscript,
    StoreSubscript,
    DeleteSubscript,
    LoadAttr,
    StoreAttr,

    // Exceptions & checks
    Raise,
    MatchException,
    Assert,
};

using Operand = std::variant<
    std::monostate,
    std::int64_t,
    double,
    bool,
    std::string,
    std::size_t
>;

struct Instruction {
    Op op = Op::Pop;
    Operand operand = std::monostate{};
};

struct ExceptionEntry {
    std::size_t start_ip = 0;   // inclusive start of try body
    std::size_t end_ip = 0;     // exclusive end of try body
    std::size_t handler_ip = 0; // first instruction of except handler chain
};

struct LinearFunction {
    std::string name;
    std::vector<std::string> params;
    std::vector<Instruction> code;
    std::vector<ExceptionEntry> exception_table;
    bool is_class_body = false;
};

struct LinearProgram {
    std::vector<LinearFunction> functions;
    std::size_t function_entry_id = 0;
};

inline std::string_view op_name(Op op) {
    switch (op) {
        case Op::PushInt:           return "PushInt";
        case Op::PushFloat:         return "PushFloat";
        case Op::PushBool:          return "PushBool";
        case Op::PushString:        return "PushString";
        case Op::PushNone:          return "PushNone";
        case Op::Pop:               return "Pop";
        case Op::LoadVar:           return "LoadVar";
        case Op::StoreVar:          return "StoreVar";
        case Op::MakeFunc:          return "MakeFunc";
        case Op::Call:              return "Call";
        case Op::Return:            return "Return";
        case Op::UnaryNeg:          return "UnaryNeg";
        case Op::UnaryNot:          return "UnaryNot";
        case Op::BinaryAdd:         return "BinaryAdd";
        case Op::BinarySub:         return "BinarySub";
        case Op::BinaryMul:         return "BinaryMul";
        case Op::BinaryDiv:         return "BinaryDiv";
        case Op::BinaryFloorDiv:    return "BinaryFloorDiv";
        case Op::BinaryMod:         return "BinaryMod";
        case Op::BinaryPow:         return "BinaryPow";
        case Op::BinaryBitAnd:      return "BinaryBitAnd";
        case Op::BinaryBitOr:       return "BinaryBitOr";
        case Op::BinaryBitXor:      return "BinaryBitXor";
        case Op::BinaryLShift:      return "BinaryLShift";
        case Op::BinaryRShift:      return "BinaryRShift";
        case Op::CompareEq:         return "CompareEq";
        case Op::CompareNe:         return "CompareNe";
        case Op::CompareLt:         return "CompareLt";
        case Op::CompareLe:         return "CompareLe";
        case Op::CompareGt:         return "CompareGt";
        case Op::CompareGe:         return "CompareGe";
        case Op::CompareIs:         return "CompareIs";
        case Op::CompareIsNot:      return "CompareIsNot";
        case Op::CompareIn:         return "CompareIn";
        case Op::CompareNotIn:      return "CompareNotIn";
        case Op::Jump:              return "Jump";
        case Op::JumpIfFalse:       return "JumpIfFalse";
        case Op::JumpIfTrueOrPop:   return "JumpIfTrueOrPop";
        case Op::JumpIfFalseOrPop:  return "JumpIfFalseOrPop";
        case Op::GetIter:           return "GetIter";
        case Op::ForIter:           return "ForIter";
        case Op::BuildList:         return "BuildList";
        case Op::BuildTuple:        return "BuildTuple";
        case Op::BuildSet:          return "BuildSet";
        case Op::BuildDict:         return "BuildDict";
        case Op::BuildClass:        return "BuildClass";
        case Op::UnpackSequence:    return "UnpackSequence";
        case Op::LoadSubscript:     return "LoadSubscript";
        case Op::StoreSubscript:    return "StoreSubscript";
        case Op::DeleteSubscript:   return "DeleteSubscript";
        case Op::LoadAttr:          return "LoadAttr";
        case Op::StoreAttr:         return "StoreAttr";
        case Op::Raise:             return "Raise";
        case Op::MatchException:    return "MatchException";
        case Op::Assert:            return "Assert";
    }
    return "UnknownOp";
}

void dump_program(const LinearProgram& program, std::ostream& os);

} // namespace cppython
