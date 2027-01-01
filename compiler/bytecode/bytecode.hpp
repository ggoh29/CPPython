#pragma once

#include "../ir/ir.hpp"
#include "../objects/value.hpp"

#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <string>
#include <string_view>
#include <vector>

namespace cppython {

struct Shape;

enum class AttrCacheKind : std::uint8_t {
    Empty,
    InstanceSlot,
    Transition,
    ClassMethod,
    ClassValue,
};

struct AttrCache {
    AttrCacheKind kind = AttrCacheKind::Empty;
    std::uint32_t name_idx = 0;   // index into ByteFunction::names
    std::uint32_t slot = 0;       // instance slot index (InstanceSlot)
    Shape* shape = nullptr;       // expected InstanceObject::shape
    Shape* next_shape = nullptr;  // target shape (StoreAttr Transition)
    std::uint64_t version = 0;    // expected g_class_version (ClassMethod / ClassValue)
    Value cached_val;             // FunctionObject* (ClassMethod) or Value (ClassValue)
};

enum class ByteOp : std::uint8_t {
    // Constants & stack
    LoadConst,
    Pop,

    // Variables (resolved to static slots at compile time)
    LoadFast,
    StoreFast,
    LoadGlobal,
    StoreGlobal,
    LoadClassVar,
    StoreClassVar,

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

    // Control flow & iteration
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

    // Termination
    Halt,
    Count,
};

inline std::string_view byte_op_name(ByteOp op) {
    switch (op) {
        case ByteOp::LoadConst:        return "LoadConst";
        case ByteOp::Pop:              return "Pop";
        case ByteOp::LoadFast:         return "LoadFast";
        case ByteOp::StoreFast:        return "StoreFast";
        case ByteOp::LoadGlobal:       return "LoadGlobal";
        case ByteOp::StoreGlobal:      return "StoreGlobal";
        case ByteOp::LoadClassVar:     return "LoadClassVar";
        case ByteOp::StoreClassVar:    return "StoreClassVar";
        case ByteOp::MakeFunc:         return "MakeFunc";
        case ByteOp::Call:             return "Call";
        case ByteOp::Return:           return "Return";
        case ByteOp::UnaryNeg:         return "UnaryNeg";
        case ByteOp::UnaryNot:         return "UnaryNot";
        case ByteOp::BinaryAdd:        return "BinaryAdd";
        case ByteOp::BinarySub:        return "BinarySub";
        case ByteOp::BinaryMul:        return "BinaryMul";
        case ByteOp::BinaryDiv:        return "BinaryDiv";
        case ByteOp::BinaryFloorDiv:   return "BinaryFloorDiv";
        case ByteOp::BinaryMod:        return "BinaryMod";
        case ByteOp::BinaryPow:        return "BinaryPow";
        case ByteOp::BinaryBitAnd:     return "BinaryBitAnd";
        case ByteOp::BinaryBitOr:      return "BinaryBitOr";
        case ByteOp::BinaryBitXor:     return "BinaryBitXor";
        case ByteOp::BinaryLShift:     return "BinaryLShift";
        case ByteOp::BinaryRShift:     return "BinaryRShift";
        case ByteOp::CompareEq:        return "CompareEq";
        case ByteOp::CompareNe:        return "CompareNe";
        case ByteOp::CompareLt:        return "CompareLt";
        case ByteOp::CompareLe:        return "CompareLe";
        case ByteOp::CompareGt:        return "CompareGt";
        case ByteOp::CompareGe:        return "CompareGe";
        case ByteOp::CompareIs:        return "CompareIs";
        case ByteOp::CompareIsNot:     return "CompareIsNot";
        case ByteOp::CompareIn:        return "CompareIn";
        case ByteOp::CompareNotIn:     return "CompareNotIn";
        case ByteOp::Jump:             return "Jump";
        case ByteOp::JumpIfFalse:      return "JumpIfFalse";
        case ByteOp::JumpIfFalseOrPop: return "JumpIfFalseOrPop";
        case ByteOp::JumpIfTrueOrPop:  return "JumpIfTrueOrPop";
        case ByteOp::GetIter:          return "GetIter";
        case ByteOp::ForIter:          return "ForIter";
        case ByteOp::BuildList:        return "BuildList";
        case ByteOp::BuildTuple:       return "BuildTuple";
        case ByteOp::BuildSet:         return "BuildSet";
        case ByteOp::BuildDict:        return "BuildDict";
        case ByteOp::BuildClass:       return "BuildClass";
        case ByteOp::UnpackSequence:   return "UnpackSequence";
        case ByteOp::LoadSubscript:    return "LoadSubscript";
        case ByteOp::StoreSubscript:   return "StoreSubscript";
        case ByteOp::DeleteSubscript:  return "DeleteSubscript";
        case ByteOp::LoadAttr:         return "LoadAttr";
        case ByteOp::StoreAttr:        return "StoreAttr";
        case ByteOp::Raise:            return "Raise";
        case ByteOp::MatchException:   return "MatchException";
        case ByteOp::Assert:           return "Assert";
        case ByteOp::Halt:             return "Halt";
        case ByteOp::Count:            return "Count";
    }
    return "UnknownByteOp";
}

struct ByteInst {
    ByteOp op = ByteOp::Pop;
    std::uint32_t arg = 0;
};

static_assert(sizeof(ByteInst) == 8, "ByteInst should stay compact at 8 bytes");

struct ByteFunction {
    std::string name;
    std::uint32_t param_count = 0;
    std::uint32_t num_locals = 0;
    bool is_class_body = false;
    std::vector<ByteInst> code;
    std::vector<Value> constants;
    std::vector<std::string> names;
    mutable std::vector<AttrCache> attr_caches;
    std::vector<ExceptionEntry> exception_table;
};

struct ByteProgram {
    std::vector<ByteFunction> functions;
    std::size_t entry_id = 0;
    std::vector<std::string> global_names;
};

void dump_bytecode(const ByteProgram& program, std::ostream& os);

} // namespace cppython
