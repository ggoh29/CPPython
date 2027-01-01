#include "bytecode/compiler.hpp"

#include "objects/string.hpp"

#include <ostream>
#include <stdexcept>
#include <unordered_map>

namespace cppython {

ByteProgram BytecodeCompiler::compile(const LinearProgram& program) {
    ByteProgram out;
    out.entry_id = program.function_entry_id;
    out.functions.reserve(program.functions.size());

    std::unordered_map<std::string, std::uint32_t> global_map;
    auto get_or_add_global = [&](const std::string& name) -> std::uint32_t {
        auto it = global_map.find(name);
        if (it != global_map.end()) {
            return it->second;
        }
        auto slot = static_cast<std::uint32_t>(out.global_names.size());
        out.global_names.push_back(name);
        global_map.emplace(name, slot);
        return slot;
    };
    for (std::size_t fn_id = 0; fn_id < program.functions.size(); ++fn_id) {
        const auto& fn = program.functions[fn_id];
        bool is_module = (fn_id == program.function_entry_id);
        std::unordered_map<std::string, std::uint32_t> local_map;
        for( const std::string& param : fn.params ){
            local_map.emplace(param, static_cast<std::uint32_t>(local_map.size()));
        }
        ByteFunction bfn =  ByteFunction{
            fn.name,
            static_cast<std::uint32_t>(fn.params.size()),
            0,
            fn.is_class_body,
            std::vector<ByteInst>{},
            std::vector<Value>{},
            std::vector<std::string>{},
            std::vector<AttrCache>{},
            fn.exception_table,
        };
        if (!is_module && !fn.is_class_body){
            for (const auto& instruction: fn.code ){
                if( instruction.op == Op::StoreVar){
                    const auto& name = std::get<std::string>(instruction.operand);
                    local_map.emplace(name, static_cast<std::uint32_t>(local_map.size()) );
                }
            }
        }
        bfn.num_locals = local_map.size();

        bfn.code.reserve(fn.code.size() + (is_module ? 1 : 0));
        std::unordered_map<std::string, std::uint32_t> name_map;
        auto get_or_add_name = [&](const std::string& name) -> std::uint32_t {
            auto it = name_map.find(name);
            if (it != name_map.end()) {
                return it->second;
            }
            auto idx = static_cast<std::uint32_t>(bfn.names.size());
            bfn.names.push_back(name);
            name_map.emplace(name, idx);
            return idx;
        };
        auto emit = [&](ByteOp op, std::uint32_t arg = 0) {
            bfn.code.push_back(ByteInst{op, arg});
        };
        auto add_const = [&](Value v) -> std::uint32_t {
            auto idx = static_cast<std::uint32_t>(bfn.constants.size());
            bfn.constants.push_back(v);
            return idx;
        };
        auto add_attr_cache = [&](const std::string& name) -> std::uint32_t {
            auto idx = static_cast<std::uint32_t>(bfn.attr_caches.size());
            AttrCache cache;
            cache.name_idx = get_or_add_name(name);
            bfn.attr_caches.push_back(cache);
            return idx;
        };

        for (const auto& inst : fn.code) {
            auto u32_arg = [&]() {
                return static_cast<std::uint32_t>(std::get<std::size_t>(inst.operand));
            };

            switch (inst.op) {
                case Op::PushInt:    emit(ByteOp::LoadConst, add_const(Value::from_int(std::get<std::int64_t>(inst.operand)))); break;
                case Op::PushFloat:  emit(ByteOp::LoadConst, add_const(Value::from_float(std::get<double>(inst.operand)))); break;
                case Op::PushBool:   emit(ByteOp::LoadConst, add_const(Value::from_bool(std::get<bool>(inst.operand)))); break;
                case Op::PushString: emit(ByteOp::LoadConst, add_const(Value::from_obj(new StringObject(std::get<std::string>(inst.operand))))); break;
                case Op::PushNone:   emit(ByteOp::LoadConst, add_const(Value::none())); break;
                case Op::LoadVar: {
                    const auto& name = std::get<std::string>(inst.operand);
                    if (is_module){
                        emit(ByteOp::LoadGlobal, get_or_add_global(name));
                    }
                    else if (fn.is_class_body) {
                        emit(ByteOp::LoadClassVar, get_or_add_name(name));
                    } else {
                        auto it = local_map.find(name);
                        if (it != local_map.end() ){
                            emit(ByteOp::LoadFast, it->second);
                        } else {
                            emit(ByteOp::LoadGlobal, get_or_add_global(name));
                        }
                    }
                    break;
                }
                case Op::StoreVar: {
                    const auto& name = std::get<std::string>(inst.operand);
                    if (is_module){
                        emit(ByteOp::StoreGlobal, get_or_add_global(name));
                    }
                    else if (fn.is_class_body) {
                        emit(ByteOp::StoreClassVar, get_or_add_name(name));
                    }
                    else {
                        emit(ByteOp::StoreFast, local_map.at(name));
                    }
                    break;
                }
                case Op::LoadAttr: {
                    emit(ByteOp::LoadAttr, add_attr_cache(std::get<std::string>(inst.operand)));
                    break;
                }
                case Op::StoreAttr: {
                    emit(ByteOp::StoreAttr, add_attr_cache(std::get<std::string>(inst.operand)));
                    break;
                }

                // --- 0-operand 1-to-1 ops ---
                case Op::Pop:              emit(ByteOp::Pop); break;
                case Op::Return:           emit(ByteOp::Return); break;
                case Op::UnaryNeg:         emit(ByteOp::UnaryNeg); break;
                case Op::UnaryNot:         emit(ByteOp::UnaryNot); break;
                case Op::BinaryAdd:        emit(ByteOp::BinaryAdd); break;
                case Op::BinarySub:        emit(ByteOp::BinarySub); break;
                case Op::BinaryMul:        emit(ByteOp::BinaryMul); break;
                case Op::BinaryDiv:        emit(ByteOp::BinaryDiv); break;
                case Op::BinaryFloorDiv:   emit(ByteOp::BinaryFloorDiv); break;
                case Op::BinaryMod:        emit(ByteOp::BinaryMod); break;
                case Op::BinaryPow:        emit(ByteOp::BinaryPow); break;
                case Op::BinaryBitAnd:     emit(ByteOp::BinaryBitAnd); break;
                case Op::BinaryBitOr:      emit(ByteOp::BinaryBitOr); break;
                case Op::BinaryBitXor:     emit(ByteOp::BinaryBitXor); break;
                case Op::BinaryLShift:     emit(ByteOp::BinaryLShift); break;
                case Op::BinaryRShift:     emit(ByteOp::BinaryRShift); break;
                case Op::CompareEq:        emit(ByteOp::CompareEq); break;
                case Op::CompareNe:        emit(ByteOp::CompareNe); break;
                case Op::CompareLt:        emit(ByteOp::CompareLt); break;
                case Op::CompareLe:        emit(ByteOp::CompareLe); break;
                case Op::CompareGt:        emit(ByteOp::CompareGt); break;
                case Op::CompareGe:        emit(ByteOp::CompareGe); break;
                case Op::CompareIs:        emit(ByteOp::CompareIs); break;
                case Op::CompareIsNot:     emit(ByteOp::CompareIsNot); break;
                case Op::CompareIn:        emit(ByteOp::CompareIn); break;
                case Op::CompareNotIn:     emit(ByteOp::CompareNotIn); break;
                case Op::GetIter:          emit(ByteOp::GetIter); break;
                case Op::LoadSubscript:    emit(ByteOp::LoadSubscript); break;
                case Op::StoreSubscript:   emit(ByteOp::StoreSubscript); break;
                case Op::DeleteSubscript:  emit(ByteOp::DeleteSubscript); break;
                case Op::Raise:            emit(ByteOp::Raise); break;
                case Op::MatchException:   emit(ByteOp::MatchException); break;
                case Op::Assert:           emit(ByteOp::Assert); break;

                // --- size_t-operand 1-to-1 ops ---
                case Op::MakeFunc:         emit(ByteOp::MakeFunc, u32_arg()); break;
                case Op::Call:             emit(ByteOp::Call, u32_arg()); break;
                case Op::Jump:             emit(ByteOp::Jump, u32_arg()); break;
                case Op::JumpIfFalse:      emit(ByteOp::JumpIfFalse, u32_arg()); break;
                case Op::JumpIfFalseOrPop: emit(ByteOp::JumpIfFalseOrPop, u32_arg()); break;
                case Op::JumpIfTrueOrPop:  emit(ByteOp::JumpIfTrueOrPop, u32_arg()); break;
                case Op::ForIter:          emit(ByteOp::ForIter, u32_arg()); break;
                case Op::BuildList:        emit(ByteOp::BuildList, u32_arg()); break;
                case Op::BuildTuple:       emit(ByteOp::BuildTuple, u32_arg()); break;
                case Op::BuildSet:         emit(ByteOp::BuildSet, u32_arg()); break;
                case Op::BuildDict:        emit(ByteOp::BuildDict, u32_arg()); break;
                case Op::BuildClass:       emit(ByteOp::BuildClass, u32_arg()); break;
                case Op::UnpackSequence:   emit(ByteOp::UnpackSequence, u32_arg()); break;
            }
        }

        if (is_module) {
            emit(ByteOp::Halt);
        }

        (void)get_or_add_name;
        out.functions.push_back(std::move(bfn));
    }

    (void)get_or_add_global;
    return out;
}

namespace {

void print_const(const Value& v, std::ostream& os) {
    switch (v.tag) {
        case ValueTag::Unbound: os << "<unbound>"; break;
        case ValueTag::None:    os << "None"; break;
        case ValueTag::Bool:    os << (v.as_bool() ? "True" : "False"); break;
        case ValueTag::Int:     os << v.as_int(); break;
        case ValueTag::Float:   os << v.as_float(); break;
        case ValueTag::Obj: {
            Object* o = v.as_obj();
            if (o != nullptr && o->type == ObjectType::String) {
                os << "\"" << static_cast<const StringObject*>(o)->view() << "\"";
            } else {
                os << "<object " << o << ">";
            }
            break;
        }
    }
}

} // namespace

void dump_bytecode(const ByteProgram& program, std::ostream& os) {
    os << "globals (" << program.global_names.size() << "): [";
    for (std::size_t i = 0; i < program.global_names.size(); ++i) {
        if (i > 0) os << ", ";
        os << i << ":" << program.global_names[i];
    }
    os << "]\n\n";

    for (std::size_t fn_id = 0; fn_id < program.functions.size(); ++fn_id) {
        const auto& fn = program.functions[fn_id];
        os << "function [" << fn_id << "] " << fn.name
           << " (params=" << fn.param_count
           << ", locals=" << fn.num_locals
           << (fn.is_class_body ? ", class_body" : "")
           << "):\n";

        if (!fn.constants.empty()) {
            os << "  consts: [";
            for (std::size_t i = 0; i < fn.constants.size(); ++i) {
                if (i > 0) os << ", ";
                os << i << ":";
                print_const(fn.constants[i], os);
            }
            os << "]\n";
        }
        if (!fn.names.empty()) {
            os << "  names: [";
            for (std::size_t i = 0; i < fn.names.size(); ++i) {
                if (i > 0) os << ", ";
                os << i << ":\"" << fn.names[i] << "\"";
            }
            os << "]\n";
        }

        for (std::size_t ip = 0; ip < fn.code.size(); ++ip) {
            const ByteInst inst = fn.code[ip];
            os << "  " << ip << ": " << byte_op_name(inst.op) << " " << inst.arg;
            if (inst.op == ByteOp::LoadConst && inst.arg < fn.constants.size()) {
                os << " (";
                print_const(fn.constants[inst.arg], os);
                os << ")";
            } else if ((inst.op == ByteOp::LoadGlobal || inst.op == ByteOp::StoreGlobal) &&
                       inst.arg < program.global_names.size()) {
                os << " (" << program.global_names[inst.arg] << ")";
            } else if ((inst.op == ByteOp::LoadAttr || inst.op == ByteOp::StoreAttr) &&
                       inst.arg < fn.attr_caches.size() &&
                       fn.attr_caches[inst.arg].name_idx < fn.names.size()) {
                os << " (\"" << fn.names[fn.attr_caches[inst.arg].name_idx] << "\")";
            } else if ((inst.op == ByteOp::LoadClassVar || inst.op == ByteOp::StoreClassVar) &&
                       inst.arg < fn.names.size()) {
                os << " (\"" << fn.names[inst.arg] << "\")";
            } else if (inst.op == ByteOp::MakeFunc && inst.arg < program.functions.size()) {
                os << " (" << program.functions[inst.arg].name << ")";
            }
            os << "\n";
        }
        os << "\n";
    }
}

} // namespace cppython
