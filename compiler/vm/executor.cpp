#include "executor.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>
#include "../ir/ir.hpp"
#include "../ir/linearizer.hpp"
#include "../objects/env.hpp"
#include "../objects/value.hpp"
#include "../objects/function.hpp"
#include "../objects/range.hpp"
#include "../objects/builtins.hpp"
#include "../vm/builtins.hpp"
#include "../objects/list.hpp"
#include "../objects/tuple.hpp"
#include "../objects/string.hpp"
#include "../objects/set.hpp"
#include "../objects/dict.hpp"
#include "../objects/class.hpp"

namespace cppython {

    Value lookup(Env* env, const std::string& name) {
        for (Env* cur = env; cur != nullptr; cur = cur->parent) {
            auto it = cur->vars.find(name);
            if (it != cur->vars.end()) {
                return it->second; 
            }
        }
        throw std::runtime_error("NameError: name '" + name + "' is not defined");
    }

    void print_value(const Value& v) {
        switch (v.tag) {
            case ValueTag::Unbound: std::cout << "<unbound>"; break;
            case ValueTag::None:    std::cout << "None"; break;
            case ValueTag::Bool:  std::cout << (v.as_bool() ? "True" : "False"); break;
            case ValueTag::Int:   std::cout << v.as_int(); break;
            case ValueTag::Float: std::cout << v.as_float(); break;
            case ValueTag::Obj:   std::cout << "<object " << v.as_obj() << ">"; break;
        }
    }

    namespace {

    bool is_numeric(const Value& v) {
        return v.is_int() || v.is_float() || v.is_bool();
    }

    std::int64_t to_int(const Value& v) {
        return v.is_bool() ? (v.as_bool() ? 1 : 0) : v.as_int();
    }

    double to_float(const Value& v) {
        return v.is_float() ? v.as_float() : static_cast<double>(to_int(v));
    }

    Value int_op(Op op, std::int64_t a, std::int64_t b) {
        switch (op) {
            case Op::BinaryAdd: return Value::from_int(a + b);
            case Op::BinarySub: return Value::from_int(a - b);
            case Op::BinaryMul: return Value::from_int(a * b);
            case Op::BinaryDiv: {
                if (b == 0) {
                    throw PyRaise("ZeroDivisionError", "division by zero");
                }
                return Value::from_float(static_cast<double>(a) / static_cast<double>(b));
            }
            case Op::BinaryFloorDiv: {
                if (b == 0) {
                    throw PyRaise("ZeroDivisionError", "integer division or modulo by zero");
                }
                std::int64_t q = a / b;
                std::int64_t r = a % b;
                if (r != 0 && ((r < 0) != (b < 0))) {
                    --q;
                }
                return Value::from_int(q);
            }
            case Op::BinaryMod: {
                if (b == 0) {
                    throw PyRaise("ZeroDivisionError", "integer division or modulo by zero");
                }
                std::int64_t r = a % b;
                if (r != 0 && ((r < 0) != (b < 0))) {
                    r += b;
                }
                return Value::from_int(r);
            }
            case Op::BinaryPow: {
                if (b < 0) {
                    if (a == 0) {
                        throw PyRaise("ZeroDivisionError", "0.0 cannot be raised to a negative power");
                    }
                    return Value::from_float(std::pow(static_cast<double>(a), static_cast<double>(b)));
                }
                std::int64_t res = 1;
                std::int64_t base = a;
                std::int64_t exp = b;
                while (exp > 0) {
                    if (exp & 1) {
                        res *= base;
                    }
                    exp >>= 1;
                    if (exp > 0) {
                        base *= base;
                    }
                }
                return Value::from_int(res);
            }
            case Op::BinaryBitAnd: return Value::from_int(a & b);
            case Op::BinaryBitOr:  return Value::from_int(a | b);
            case Op::BinaryBitXor: return Value::from_int(a ^ b);
            case Op::BinaryLShift: {
                if (b < 0) {
                    throw std::runtime_error("ValueError: negative shift count");
                }
                if (b >= 64) {
                    return Value::from_int(0);
                }
                return Value::from_int(static_cast<std::int64_t>(
                    static_cast<std::uint64_t>(a) << static_cast<unsigned>(b)
                ));
            }
            case Op::BinaryRShift: {
                if (b < 0) {
                    throw std::runtime_error("ValueError: negative shift count");
                }
                if (b >= 64) {
                    return Value::from_int(a < 0 ? -1 : 0);
                }
                return Value::from_int(a >> static_cast<unsigned>(b));
            }
            case Op::CompareEq: return Value::from_bool(a == b);
            case Op::CompareNe: return Value::from_bool(a != b);
            case Op::CompareLt: return Value::from_bool(a < b);
            case Op::CompareLe: return Value::from_bool(a <= b);
            case Op::CompareGt: return Value::from_bool(a > b);
            case Op::CompareGe: return Value::from_bool(a >= b);
            default:
                throw std::runtime_error("Unsupported integer op: " + std::string(op_name(op)));
        }
    }

    Value float_op(Op op, double a, double b) {
        switch (op) {
            case Op::BinaryAdd: return Value::from_float(a + b);
            case Op::BinarySub: return Value::from_float(a - b);
            case Op::BinaryMul: return Value::from_float(a * b);
            case Op::BinaryDiv: {
                if (b == 0.0) {
                    throw std::runtime_error("ZeroDivisionError: float division by zero");
                }
                return Value::from_float(a / b);
            }
            case Op::BinaryFloorDiv: {
                if (b == 0.0) {
                    throw std::runtime_error("ZeroDivisionError: float floor division by zero");
                }
                return Value::from_float(std::floor(a / b));
            }
            case Op::BinaryMod: {
                if (b == 0.0) {
                    throw std::runtime_error("ZeroDivisionError: float modulo by zero");
                }
                double r = std::fmod(a, b);
                if (r != 0.0 && ((r < 0.0) != (b < 0.0))) {
                    r += b;
                }
                return Value::from_float(r);
            }
            case Op::BinaryPow: return Value::from_float(std::pow(a, b));
            case Op::CompareEq: return Value::from_bool(a == b);
            case Op::CompareNe: return Value::from_bool(a != b);
            case Op::CompareLt: return Value::from_bool(a < b);
            case Op::CompareLe: return Value::from_bool(a <= b);
            case Op::CompareGt: return Value::from_bool(a > b);
            case Op::CompareGe: return Value::from_bool(a >= b);
            default:
                throw std::runtime_error("Unsupported float op: " + std::string(op_name(op)));
        }
    }

    Value exec_binary_numeric(Op op, const Value& lhs, const Value& rhs) {
        if (is_numeric(lhs) && is_numeric(rhs)) {
            if (!lhs.is_float() && !rhs.is_float()) {
                return int_op(op, to_int(lhs), to_int(rhs));
            }
            return float_op(op, to_float(lhs), to_float(rhs));
        }
        if (op == Op::BinaryAdd && lhs.is_obj() && rhs.is_obj() &&
            lhs.as_obj() != nullptr && rhs.as_obj() != nullptr &&
            lhs.as_obj()->type == rhs.as_obj()->type) {
            switch (lhs.as_obj()->type) {
                case ObjectType::String: {
                    const auto* a = static_cast<const StringObject*>(lhs.as_obj());
                    const auto* b = static_cast<const StringObject*>(rhs.as_obj());
                    return Value::from_obj(a->concat(b));
                }
                case ObjectType::List: {
                    const auto* a = static_cast<const ListObject*>(lhs.as_obj());
                    const auto* b = static_cast<const ListObject*>(rhs.as_obj());
                    return Value::from_obj(a->concat(b));
                }
                case ObjectType::Tuple: {
                    const auto* a = static_cast<const TupleObject*>(lhs.as_obj());
                    const auto* b = static_cast<const TupleObject*>(rhs.as_obj());
                    return Value::from_obj(a->concat(b));
                }
                default:
                    break;
            }
        }
        throw std::runtime_error(
            "TypeError: unsupported operand types for " + std::string(op_name(op))
        );
    }

    bool is_identical(const Value& lhs, const Value& rhs){
        if (lhs.tag != rhs.tag){
            return false;
        }
        switch (lhs.tag){
            case ValueTag::Unbound: return true;
            case ValueTag::None:    return true;                            
            case ValueTag::Bool:  return lhs.as_bool() == rhs.as_bool();  
            case ValueTag::Obj:   return lhs.as_obj() == rhs.as_obj();
            case ValueTag::Int:   return lhs.as_int() == rhs.as_int(); 
            case ValueTag::Float: return lhs.as_float() == rhs.as_float();
        }
        return false;
    }

    bool is_truthy(const Value& v) {
        switch (v.tag) {
            case ValueTag::Unbound: return false;
            case ValueTag::None:    return false;
            case ValueTag::Bool:  return v.as_bool();
            case ValueTag::Int:   return v.as_int() != 0;
            case ValueTag::Float: return v.as_float() != 0.0;
            case ValueTag::Obj:   return v.as_obj()->is_truthy(); // later: delegate to virtual Object::is_truthy()
        }
        return false;
    }
    } // namespace
  


    void Executor::execute(const LinearProgram& program) {
        Env* env = new Env();
        register_builtins(env);
        std::vector<CallFrame> call_stack_ = std::vector<CallFrame>{CallFrame{0, 0, env}};
        std::vector<Value> value_stack_{};
        
        while (!call_stack_.empty()) {
            CallFrame& last_frame = call_stack_.back();
            const LinearFunction &lf = program.functions[last_frame.fn_id];
            Env* cur_env = last_frame.env;
            if (last_frame.ip >= lf.code.size()){
                call_stack_.pop_back();
                continue;
            }
            const Instruction& instruction = lf.code[last_frame.ip++];

            // std::cout << op_name(instruction.op) << " " << lf.name << " " << last_frame.fn_id << " " <<  last_frame.ip << std::endl;
            
            // std::cout << "stack = [";
            // for (auto& v : value_stack_){
            //     print_value(v); 
            //     std::cout << ",";
            // };
            // std::cout << "]" << std::endl;
            // std::cout << "env_vars = {";
            // for (const auto& [name, val] : cur_env->vars) {
            //     std::cout << name << ": "; 
            //     print_value(val); 
            //     std::cout << ",";
            // }
            // std::cout << "}\n" << std::endl;

            switch (instruction.op) {
                case Op::PushInt: {
                    std::int64_t int_value = std::get<std::int64_t>(instruction.operand);
                    value_stack_.push_back(Value::from_int(int_value));
                    break;
                }
                case Op::PushFloat: {
                    double float_value = std::get<double>(instruction.operand);
                    value_stack_.push_back(Value::from_float(float_value));
                    break;
                }
                case Op::PushBool: {
                    bool bool_value = std::get<bool>(instruction.operand);
                    value_stack_.push_back(Value::from_bool(bool_value));
                    break;
                }
                case Op::PushString: {
                    std::string string_value = std::get<std::string>(instruction.operand);
                    value_stack_.push_back(Value::from_obj(new StringObject(string_value)));
                    break;
                }
                case Op::PushNone: {
                    value_stack_.push_back(Value::none());
                    break;
                }
                case Op::Pop: {
                    if (value_stack_.size() == 0) {
                        throw std::runtime_error("Tried to pop an empty stack in line " + std::to_string(last_frame.ip)  + " of function " + lf.name );
                    }
                    value_stack_.pop_back();
                    break;
                }
                case Op::LoadVar: {
                    const auto& name = std::get<std::string>(instruction.operand);
                    value_stack_.push_back(lookup(cur_env, name));
                    break;
                }
                case Op::StoreVar: {
                    const auto& name = std::get<std::string>(instruction.operand);
                    Value val = value_stack_.back();
                    value_stack_.pop_back();
                    cur_env->vars[name] = val;
                    break;
                }
                case Op::MakeFunc: {
                    std::size_t fn_id = std::get<std::size_t>(instruction.operand);
                    value_stack_.push_back(Value::from_obj(new FunctionObject(fn_id, cur_env)));
                    break;
                }
                case Op::Call: {
                    std::size_t arg_size = std::get<std::size_t>(instruction.operand);
                    std::size_t callee_idx = value_stack_.size() - arg_size - 1;
                    Object* obj = value_stack_[callee_idx].as_obj();
                    if ( auto* fn_obj = dynamic_cast<FunctionObject*>(obj) ){
                        const LinearFunction& next_fn = program.functions[fn_obj->fn_id];

                        Env* new_env = new Env();
                        new_env->parent = fn_obj->captured_env;
                        for (std::size_t i = 0; i < arg_size; ++i) {
                            new_env->vars[next_fn.params[i]] = value_stack_[callee_idx + 1 + i];
                        }

                        value_stack_.resize(callee_idx); // pops callee + all args in one O(1) step
                        call_stack_.push_back(CallFrame{fn_obj->fn_id, 0, new_env});
                    }
                    else if ( auto* builtin_obj = dynamic_cast<BuiltinObject*>(obj) ){
                        std::vector<Value> args = std::vector<Value>{};
                        for (std::size_t i = callee_idx + 1; i < value_stack_.size(); ++i) {
                            args.push_back(value_stack_[i]);
                        };
                        Value v = builtin_obj->fn(args);
                        value_stack_.resize(callee_idx);
                        value_stack_.push_back(v);
                    }
                    else if ( auto* bound_obj = dynamic_cast<BoundMethodObject*>(obj) ){
                        FunctionObject* fn = bound_obj->fn;
                        const LinearFunction &next_fn = program.functions[fn->fn_id];
                        Env* new_env = new Env();
                        new_env->parent = fn->captured_env;
                        new_env->vars[next_fn.params[0]] = Value::from_obj(bound_obj->self);
                        for (std::size_t i = 0; i < arg_size; ++i) {
                            new_env->vars[next_fn.params[i + 1]] = value_stack_[callee_idx + 1 + i];
                        }
                        value_stack_.resize(callee_idx);
                        call_stack_.push_back(CallFrame{fn->fn_id, 0, new_env});
                    }
                    else if ( auto* cls_obj = dynamic_cast<ClassObject*>(obj) ){
                        InstanceObject* inst = new InstanceObject(cls_obj);
                        Value init_val;
                        bool has_init = cls_obj->lookup_attr("__init__", init_val);
                        if (has_init && init_val.is_obj()){
                            if (init_val.as_obj()->type == ObjectType::Builtin) {
                                auto* init_builtin = static_cast<BuiltinObject*>(init_val.as_obj());
                                std::vector<Value> init_args;
                                init_args.reserve(arg_size + 1);
                                init_args.push_back(Value::from_obj(inst));
                                for (std::size_t i = 0; i < arg_size; ++i) {
                                    init_args.push_back(value_stack_[callee_idx + 1 + i]);
                                }
                                init_builtin->fn(init_args);
                                value_stack_.resize(callee_idx);
                                value_stack_.push_back(Value::from_obj(inst));
                            } else if (init_val.as_obj()->type == ObjectType::Function) {
                                FunctionObject* init_fn = static_cast<FunctionObject*>(init_val.as_obj());
                                const LinearFunction &next_fn = program.functions[init_fn->fn_id];
                                Env* new_env = new Env();
                                new_env->parent = init_fn->captured_env;
                                new_env->vars[next_fn.params[0]] = Value::from_obj(inst);
                                for (std::size_t i = 0; i < arg_size; ++i) {
                                    new_env->vars[next_fn.params[i + 1]] = value_stack_[callee_idx + 1 + i];
                                }
                                value_stack_.resize(callee_idx);
                                value_stack_.push_back(Value::from_obj(inst));
                                call_stack_.push_back(CallFrame{init_fn->fn_id, 0, new_env, true});
                            } else {
                                throw std::runtime_error("TypeError: expected a function");
                            }
                        } else {
                            value_stack_.resize(callee_idx);
                            value_stack_.push_back(Value::from_obj(inst));
                        }
                    }
                    break;
                }
                case Op::Return: {
                    bool discard = call_stack_.back().discard_return; 
                    call_stack_.pop_back();
                    if (discard){
                        value_stack_.pop_back();
                    }
                    break;
                }
                case Op::UnaryNeg: {
                    Value v = value_stack_.back();
                    value_stack_.pop_back();
                    switch (v.tag) {
                        case ValueTag::Int: {
                            value_stack_.push_back(Value::from_int(-(v.as_int())));
                            break;
                        }
                        case ValueTag::Float: {
                            value_stack_.push_back(Value::from_float(-(v.as_float())));
                            break;
                        }
                        case ValueTag::Bool: {
                            value_stack_.push_back(Value::from_int(-(v.as_bool())));
                            break;
                        }
                        case ValueTag::Unbound:
                        case ValueTag::None:
                        case ValueTag::Obj: {
                            break;
                        }
                    }
                    break;
                }
                case Op::UnaryNot: {
                    Value v = value_stack_.back();
                    value_stack_.pop_back();
                    value_stack_.push_back(Value::from_bool(!is_truthy(v)));
                    break;
                }
                case Op::BinaryAdd:
                case Op::BinarySub:
                case Op::BinaryMul:
                case Op::BinaryDiv:
                case Op::BinaryFloorDiv:
                case Op::BinaryMod:
                case Op::BinaryPow:
                case Op::BinaryBitAnd:
                case Op::BinaryBitOr:
                case Op::BinaryBitXor:
                case Op::BinaryLShift:
                case Op::BinaryRShift:
                case Op::CompareLt:
                case Op::CompareLe:
                case Op::CompareGt:
                case Op::CompareGe: {
                    Value rhs = value_stack_.back();
                    value_stack_.pop_back();
                    Value lhs = value_stack_.back();
                    value_stack_.pop_back();
                    value_stack_.push_back(exec_binary_numeric(instruction.op, lhs, rhs));
                    break;
                }
                case Op::CompareEq:
                case Op::CompareNe: {
                    Value rhs = value_stack_.back();
                    value_stack_.pop_back();
                    Value lhs = value_stack_.back();
                    value_stack_.pop_back();
                    bool eq = values_equal(lhs, rhs);
                    value_stack_.push_back(Value::from_bool(
                        instruction.op == Op::CompareEq ? eq : !eq
                    ));
                    break;
                }
                case Op::CompareIs: 
                case Op::CompareIsNot: {
                    Value rhs = value_stack_.back();
                    value_stack_.pop_back();
                    Value lhs = value_stack_.back();
                    value_stack_.pop_back();
                    bool eq = is_identical(lhs, rhs);
                    value_stack_.push_back(Value::from_bool(
                        instruction.op == Op::CompareIs ? eq : !eq
                    ));
                    break;
                }
                case Op::CompareIn:
                case Op::CompareNotIn: {
                    Value rhs = value_stack_.back();
                    value_stack_.pop_back();
                    if (!rhs.is_obj()){
                        throw std::runtime_error("Trying to check membership of a non object.");
                    }
                    Value lhs = value_stack_.back();
                    value_stack_.pop_back();
                    bool eq = rhs.as_obj()->contains(lhs);
                    value_stack_.push_back(Value::from_bool(
                        instruction.op == Op::CompareIn ? eq : !eq
                    ));
                    break;
                }
                case Op::Jump: {
                    const std::size_t index = std::get<std::size_t>(instruction.operand);
                    last_frame.ip = index;
                    break;
                }
                case Op::JumpIfFalse: {
                    Value cond = value_stack_.back();
                    value_stack_.pop_back();
                    if (!is_truthy(cond)){
                        const std::size_t index = std::get<std::size_t>(instruction.operand);
                        last_frame.ip = index;
                    }
                    break;
                }
                case Op::JumpIfFalseOrPop: {
                    Value cond = value_stack_.back();
                    if (!is_truthy(cond)){
                        const std::size_t index = std::get<std::size_t>(instruction.operand);
                        last_frame.ip = index;
                    } else {
                        value_stack_.pop_back();
                    }
                    break;
                }
                case Op::JumpIfTrueOrPop: {
                    Value cond = value_stack_.back();
                    if (is_truthy(cond)){
                        const std::size_t index = std::get<std::size_t>(instruction.operand);
                        last_frame.ip = index;
                    }else {
                        value_stack_.pop_back();
                    }
                    break;
                }
                case Op::GetIter: {
                    Object* iter = value_stack_.back().as_obj();
                    Value new_iter = Value::from_obj(iter->make_iter());
                    value_stack_.pop_back();
                    value_stack_.push_back(new_iter);
                    break;
                }
                case Op::ForIter: {
                    Object* iter = value_stack_.back().as_obj();
                    Value v;
                    switch (iter->type){
                        case ObjectType::Iterator : 
                        case ObjectType::List : {
                            auto* r_obj = static_cast<IterObject*>(iter);
                            if (r_obj->next(v)){
                                value_stack_.push_back(v);
                            } else {
                                value_stack_.pop_back();
                                const std::size_t index = std::get<std::size_t>(instruction.operand);
                                last_frame.ip = index;
                            }
                            break;
                        }
                        case ObjectType::Env :
                        case ObjectType::Function :
                        case ObjectType::Builtin :
                        case ObjectType::Range :
                        case ObjectType::Tuple :
                        case ObjectType::String :
                        case ObjectType::Set :
                        case ObjectType::Dict :
                        case ObjectType::Class :
                        case ObjectType::Instance :
                        case ObjectType::BoundMethod :
                        case ObjectType::Object :
                        {
                            throw std::runtime_error("TODO: running ForIter against ObjectType that is not currently handled");
                        }
                    }
                    break;
                }
                case Op::BuildList: {
                    std::size_t arg_size = std::get<std::size_t>(instruction.operand);
                    ListObject* l = new ListObject(arg_size);
                    std::size_t start_idx = value_stack_.size() - arg_size;

                    for (std::size_t i = start_idx; i < value_stack_.size(); ++i) {
                        l->append(std::move(value_stack_[i]));
                    }
                    value_stack_.resize(start_idx);
                    value_stack_.push_back(Value::from_obj(l));
                    break;
                }
                case Op::BuildTuple: {
                    std::size_t arg_size = std::get<std::size_t>(instruction.operand);
                    std::size_t start_idx = value_stack_.size() - arg_size;
                    TupleObject* tple = new TupleObject(value_stack_.data() + start_idx, arg_size);
                    value_stack_.resize(start_idx);
                    value_stack_.push_back(Value::from_obj(tple));
                    break;
                }
                case Op::BuildSet: {
                    std::size_t arg_size = std::get<std::size_t>(instruction.operand);
                    std::size_t start_idx = value_stack_.size() - arg_size;
                    SetObject* set = new SetObject(arg_size);
                    
                    for (std::size_t i = start_idx; i < value_stack_.size(); ++i) {
                        set->add(std::move(value_stack_[i]));
                    }
                    
                    value_stack_.resize(start_idx);
                    value_stack_.push_back(Value::from_obj(set));
                    break;
                }
                case Op::BuildDict: {
                    std::size_t arg_size = std::get<std::size_t>(instruction.operand);
                    std::size_t start_idx = value_stack_.size() - (arg_size * 2);
                    DictObject* dict = new DictObject(arg_size);
                    
                    for (std::size_t i = start_idx; i < value_stack_.size(); i += 2) {
                        dict->set_item(std::move(value_stack_[i]), std::move(value_stack_[i+1]));
                    }
                    
                    value_stack_.resize(start_idx);
                    value_stack_.push_back(Value::from_obj(dict));
                    break;
                }
                case Op::BuildClass: {
                    std::size_t base_count = std::get<std::size_t>(instruction.operand);
                    std::size_t start = value_stack_.size() - base_count;
                    std::vector<ClassObject*> bases = std::vector<ClassObject*>{};
                    for(std::size_t i = start; i < value_stack_.size(); i++){
                        ClassObject* cls = static_cast<ClassObject*>(value_stack_[i].as_obj()); 
                        bases.push_back(cls);
                    }
                    FunctionObject* body_fn = static_cast<FunctionObject*>(value_stack_[start -1].as_obj());
                    StringObject* name_obj = static_cast<StringObject*>(value_stack_[start - 2].as_obj());
                    std::string name = std::string(name_obj->view());

                    value_stack_.resize(start - 2);
                    Env* class_env = new Env();
                    class_env->parent = body_fn->captured_env;
                    ClassObject* cls = new ClassObject(name, bases, class_env);
                    value_stack_.push_back(Value::from_obj(cls));
                    call_stack_.push_back(CallFrame{body_fn->fn_id, 0, class_env,true});
                    break;
                }
                case Op::UnpackSequence: {
                    std::size_t size = std::get<std::size_t>(instruction.operand);
                    Value v = value_stack_.back();
                    value_stack_.pop_back();
                    if(!v.is_obj()){
                        throw std::runtime_error("Trying to unpack non object!");
                    }
                    Object *o = static_cast<Object*>(v.as_obj());
                    if ((o->len()) != size){
                        throw std::runtime_error("Trying to unpack an object of size " + std::to_string(o->len()) + " into " + std::to_string(size) + " elements!");
                    }
                    for ( ; size --> 0 ; ){
                        value_stack_.push_back(o->get_item(Value::from_int(size)));
                    }
                    break;
                }
                case Op::LoadSubscript: {
                    Value idx = std::move(value_stack_.back());
                    value_stack_.pop_back();
                    if (!value_stack_.back().is_obj()){
                        throw std::runtime_error("AttributeError: Trying to index subscript of a non object.");
                    }
                    Object* o = value_stack_.back().as_obj();
                    value_stack_.pop_back();
                    Value v = o->get_item(idx);
                    value_stack_.push_back(v);
                    break;
                }
                case Op::StoreSubscript: {
                    Value idx = std::move(value_stack_.back());
                    value_stack_.pop_back();
                    if (!value_stack_.back().is_obj()){
                        throw std::runtime_error("AttributeError: Trying to index subscript of a non object.");
                    }
                    Object* o = value_stack_.back().as_obj();
                    value_stack_.pop_back();
                    Value v = value_stack_.back();
                    value_stack_.pop_back();
                    o->set_item(idx, v);
                    break;

                }
                case Op::DeleteSubscript: {
                    Value key = std::move(value_stack_.back());
                    value_stack_.pop_back();
                    Value obj = std::move(value_stack_.back());
                    value_stack_.pop_back();
                    if (obj.is_obj()){
                        Object *o = obj.as_obj();
                        o->del_item(key);
                    }
                    break;
                }
                case Op::LoadAttr: {
                    if (!value_stack_.back().is_obj()){
                        throw std::runtime_error("AttributeError: object has no attribute.");
                    }
                    Object* o = value_stack_.back().as_obj();
                    std::string attr = std::get<std::string>(instruction.operand);
                    Value v = o->get_attr(attr);
                    value_stack_.pop_back();
                    value_stack_.push_back(v);
                    break;
                }
                case Op::StoreAttr: {
                    Value o = value_stack_.back();
                    value_stack_.pop_back();
                    Value v = value_stack_.back();
                    value_stack_.pop_back();
                    if (!o.is_obj()){
                        throw std::runtime_error("Trying to store in non object");
                    }
                    std::string attr = std::get<std::string>(instruction.operand);
                    o.as_obj()->set_attr(attr, v);
                    break;
                }
                case Op::Raise: {
                    // TODO: pop exc from value_stack_ and call unwind_exception(exc).
                    throw std::runtime_error("TODO: Op::Raise");
                }
                case Op::MatchException: {
                    // TODO: pop expected ClassObject*, peek exc underneath on value_stack_
                    // (do NOT pop exc!), check if expected class is in exc->klass->mro,
                    // push Value::from_bool(matched).
                    throw std::runtime_error("TODO: Op::MatchException");
                }
                case Op::Assert: {
                    Value cond = value_stack_.back();
                    value_stack_.pop_back();
                    if (!is_truthy(cond)){
                        throw std::runtime_error("AssertionError: assertion failed in " + lf.name + " at ip " + std::to_string(last_frame.ip));
                    }
                    break;
                }
            }
        }
    
    }

    void Executor::execute(const ByteProgram& program) {
        // Build flat globals table and seed matching builtins from register_builtins().
        std::vector<Value> globals(program.global_names.size(), Value::unbound());
        Env builtin_env;
        register_builtins(&builtin_env);
        for (std::size_t i = 0; i < program.global_names.size(); ++i) {
            auto it = builtin_env.vars.find(program.global_names[i]);
            if (it != builtin_env.vars.end()) {
                globals[i] = it->second;
            }
        }

        std::vector<ByteCallFrame> call_stack_;
        call_stack_.reserve(1024);
        std::vector<Value> value_stack_;
        value_stack_.reserve(4096);

        call_stack_.push_back(ByteCallFrame{program.entry_id, 0, 0, 0, nullptr, false});

        while (!call_stack_.empty()) {
            ByteCallFrame& last_frame = call_stack_.back();
            const ByteFunction& bfn = program.functions[last_frame.fn_id];
            if (last_frame.ip >= bfn.code.size()) {
                call_stack_.pop_back();
                continue;
            }
            const ByteInst inst = bfn.code[last_frame.ip++];

            /*
            std::cout << byte_op_name(inst.op) << " " << inst.arg
                      << "  " << bfn.name << " (fn=" << last_frame.fn_id
                      << ", ip=" << (last_frame.ip - 1)
                      << ", base=" << last_frame.base
                      << ", ret=" << last_frame.return_slot
                      << ", discard=" << (last_frame.discard_return ? "true" : "false") << ")\n";
            std::cout << "  frames = [";
            for (std::size_t i = 0; i < call_stack_.size(); ++i) {
                if (i > 0) std::cout << " -> ";
                std::cout << program.functions[call_stack_[i].fn_id].name
                          << "(b=" << call_stack_[i].base
                          << ",r=" << call_stack_[i].return_slot << ")";
            }
            std::size_t locals_end = (last_frame.base + bfn.num_locals < value_stack_.size())
                ? (last_frame.base + bfn.num_locals) : value_stack_.size();
            std::cout << "]\n  full   = [";
            for (std::size_t i = 0; i < value_stack_.size(); ++i) {
                if (i == last_frame.return_slot) std::cout << "|ret| ";
                if (i == last_frame.base) std::cout << "|base| ";
                if (i == locals_end && locals_end != last_frame.base) std::cout << "|ops| ";
                std::cout << i << ":";
                print_value(value_stack_[i]);
                if (i + 1 < value_stack_.size()) std::cout << ", ";
            }
            std::cout << "]\n  locals = [";
            for (std::size_t i = last_frame.base; i < locals_end; ++i) {
                if (i > last_frame.base) std::cout << ", ";
                std::cout << (i - last_frame.base) << ":";
                print_value(value_stack_[i]);
            }
            std::cout << "]\n  stack  = [";
            for (std::size_t i = locals_end; i < value_stack_.size(); ++i) {
                if (i > locals_end) std::cout << ", ";
                print_value(value_stack_[i]);
            }
            std::cout << "]\n  globals = {";
            for (std::size_t i = 0; i < globals.size(); ++i) {
                if (globals[i].is_unbound()) continue;
                std::cout << program.global_names[i] << ": ";
                print_value(globals[i]);
                std::cout << ", ";
            }
            std::cout << "}";
            if (last_frame.class_env != nullptr) {
                std::cout << "\n  class_vars = {";
                for (const auto& [name, val] : last_frame.class_env->vars) {
                    std::cout << name << ": ";
                    print_value(val);
                    std::cout << ", ";
                }
                std::cout << "}";
            }
            std::cout << "\n" << std::endl;
            */

            switch (inst.op) {
                case ByteOp::LoadConst: {
                    value_stack_.push_back(bfn.constants[inst.arg]);
                    break;
                }
                case ByteOp::Pop: {
                    if (value_stack_.empty()) {
                        throw std::runtime_error("Tried to pop an empty stack in function " + bfn.name);
                    }
                    value_stack_.pop_back();
                    break;
                }
                case ByteOp::LoadFast: {
                    Value v = value_stack_[last_frame.base + inst.arg];
                    if (v.is_unbound()){
                        throw std::runtime_error("NameError, variable is unbound");
                    }
                    value_stack_.push_back(v);
                    break;
                }
                case ByteOp::StoreFast: {
                    Value v = value_stack_.back();
                    value_stack_.pop_back();
                    value_stack_[last_frame.base + inst.arg] = v;
                    break;
                }
                case ByteOp::LoadGlobal: {
                    if (globals[inst.arg].tag == ValueTag::Unbound){
                        throw std::runtime_error("Trying to access unbound global variable");
                    }
                    value_stack_.push_back(globals[inst.arg]);
                    break;
                }
                case ByteOp::StoreGlobal: {
                    Value v = value_stack_.back();
                    value_stack_.pop_back();
                    globals[inst.arg] = v;
                    break;
                }
                case ByteOp::LoadClassVar: {
                    std::string name = bfn.names[inst.arg];
                    auto it = last_frame.class_env->vars.find(name);
                    if (it != last_frame.class_env->vars.end()){
                        value_stack_.push_back(it->second);
                        break;
                    }
                    auto idx = std::find(program.global_names.begin(), program.global_names.end(), name);
                    if (idx != program.global_names.end()) {
                        Value gv = globals[static_cast<std::size_t>(idx - program.global_names.begin())];
                        if (!gv.is_unbound()) {
                            value_stack_.push_back(gv);
                            break;
                        }
                    }
                    it = builtin_env.vars.find(name);
                    if (it != builtin_env.vars.end()) {
                        value_stack_.push_back(it->second);
                    }
                    else {
                        throw std::runtime_error("Cannot find ClassVar");
                    }
                    break;
                }
                case ByteOp::StoreClassVar: {
                    Value v = value_stack_.back();
                    value_stack_.pop_back();
                    last_frame.class_env->vars[bfn.names[inst.arg]] = v;
                    break;
                }
                case ByteOp::MakeFunc: {
                    value_stack_.push_back(Value::from_obj(new FunctionObject(inst.arg, nullptr)));
                    break;
                }
                case ByteOp::Call: {
                    std::size_t arg_size = inst.arg;
                    std::size_t callee_idx = value_stack_.size() - arg_size - 1;
                    if (!value_stack_[callee_idx].is_obj() || value_stack_[callee_idx].as_obj() == nullptr) {
                        throw PyRaise("TypeError", "object is not callable");
                    }
                    Object* obj = value_stack_[callee_idx].as_obj();
                    switch (obj->type) {
                        case ObjectType::Function: {
                            FunctionObject* fn_obj = static_cast<FunctionObject*>(obj);
                            const ByteFunction& next_fn = program.functions[fn_obj->fn_id];
                            std::size_t base = callee_idx + 1;
                            std::size_t return_slot = callee_idx;
                            value_stack_.resize(base + next_fn.num_locals, Value::unbound());
                            call_stack_.push_back(ByteCallFrame{fn_obj->fn_id, 0, base, return_slot});
                            break;
                        }
                        case ObjectType::Builtin: {
                            auto* builtin_obj = static_cast<BuiltinObject*>(obj);
                            std::vector<Value> args = std::vector<Value>{};
                            for (std::size_t i = callee_idx + 1; i < value_stack_.size(); ++i) {
                                args.push_back(value_stack_[i]);
                            };
                            Value v = builtin_obj->fn(args);
                            value_stack_.resize(callee_idx);
                            value_stack_.push_back(v);
                            break;
                        }
                        case ObjectType::BoundMethod: {
                            auto* bound_obj = static_cast<BoundMethodObject*>(obj);
                            const ByteFunction &next_fn = program.functions[bound_obj->fn->fn_id];
                            value_stack_[callee_idx] = Value::from_obj(bound_obj->self);
                            std::size_t base = callee_idx;
                            std::size_t return_slot = callee_idx;
                            value_stack_.resize(base + next_fn.num_locals, Value::unbound());
                            call_stack_.push_back(ByteCallFrame{bound_obj->fn->fn_id, 0, base, return_slot});
                            break;
                        }
                        case ObjectType::Class: {
                            auto* cls_obj = static_cast<ClassObject*>(obj);
                            InstanceObject* inst = new InstanceObject(cls_obj);
                            Value init_val;
                            bool has_init = cls_obj->lookup_attr("__init__", init_val);
                            if (has_init && init_val.is_obj()){
                                if (init_val.as_obj()->type == ObjectType::Builtin) {
                                    auto* init_builtin = static_cast<BuiltinObject*>(init_val.as_obj());
                                    std::vector<Value> init_args;
                                    init_args.reserve(arg_size + 1);
                                    init_args.push_back(Value::from_obj(inst));
                                    for (std::size_t i = 0; i < arg_size; ++i) {
                                        init_args.push_back(value_stack_[callee_idx + 1 + i]);
                                    }
                                    init_builtin->fn(init_args);
                                    value_stack_.resize(callee_idx);
                                    value_stack_.push_back(Value::from_obj(inst));
                                }
                                else if (init_val.as_obj()->type == ObjectType::Function) {
                                    auto* fn = static_cast<FunctionObject*>(init_val.as_obj());
                                    const ByteFunction &next_fn = program.functions[fn->fn_id];
                                    value_stack_[callee_idx] = Value::from_obj(inst);
                                    std::size_t base = callee_idx;
                                    std::size_t return_slot = callee_idx + 1;
                                    value_stack_.resize(base + next_fn.num_locals, Value::unbound());
                                    call_stack_.push_back(ByteCallFrame{fn->fn_id, 0, base, return_slot, nullptr, true});
                                }
                            } else {
                                value_stack_.resize(callee_idx);
                                value_stack_.push_back(Value::from_obj(inst));
                            }
                            break;
                        }
                        default:
                            throw PyRaise("TypeError", "object is not callable");
                    }
                    break;
                }
                case ByteOp::Return: {
                    Value ret = value_stack_.back();
                    std::size_t return_slot = last_frame.return_slot;
                    bool discard = last_frame.discard_return;           
                    call_stack_.pop_back();
                    value_stack_.resize(return_slot);
                    if (!discard){ value_stack_.push_back(ret); }
                    break;
                }
                case ByteOp::UnaryNeg: {
                    Value v = value_stack_.back();
                    value_stack_.pop_back();
                    switch (v.tag) {
                        case ValueTag::Int:   value_stack_.push_back(Value::from_int(-v.as_int())); break;
                        case ValueTag::Float: value_stack_.push_back(Value::from_float(-v.as_float())); break;
                        case ValueTag::Bool:  value_stack_.push_back(Value::from_int(-v.as_bool())); break;
                        case ValueTag::Unbound:
                        case ValueTag::None:
                        case ValueTag::Obj:
                            break;
                    }
                    break;
                }
                case ByteOp::UnaryNot: {
                    Value v = value_stack_.back();
                    value_stack_.pop_back();
                    value_stack_.push_back(Value::from_bool(!is_truthy(v)));
                    break;
                }
                case ByteOp::BinaryAdd: {
                    Value rhs = value_stack_.back();
                    value_stack_.pop_back();
                    Value& lhs = value_stack_.back();
                    if (lhs.is_int() && rhs.is_int()) {
                        lhs.i = lhs.as_int() + rhs.as_int();
                    } else {
                        lhs = exec_binary_numeric(Op::BinaryAdd, lhs, rhs);
                    }
                    break;
                }
                case ByteOp::BinarySub: {
                    Value rhs = value_stack_.back();
                    value_stack_.pop_back();
                    Value& lhs = value_stack_.back();
                    if (lhs.is_int() && rhs.is_int()) {
                        lhs.i = lhs.as_int() - rhs.as_int();
                    } else {
                        lhs = exec_binary_numeric(Op::BinarySub, lhs, rhs);
                    }
                    break;
                }
                case ByteOp::BinaryMul: {
                    Value rhs = value_stack_.back();
                    value_stack_.pop_back();
                    Value& lhs = value_stack_.back();
                    if (lhs.is_int() && rhs.is_int()) {
                        lhs.i = lhs.as_int() * rhs.as_int();
                    } else {
                        lhs = exec_binary_numeric(Op::BinaryMul, lhs, rhs);
                    }
                    break;
                }
                case ByteOp::BinaryDiv: {
                    Value rhs = value_stack_.back();
                    value_stack_.pop_back();
                    Value& lhs = value_stack_.back();
                    lhs = exec_binary_numeric(Op::BinaryDiv, lhs, rhs);
                    break;
                }
                case ByteOp::BinaryFloorDiv: {
                    Value rhs = value_stack_.back();
                    value_stack_.pop_back();
                    Value& lhs = value_stack_.back();
                    if (lhs.is_int() && rhs.is_int() && lhs.as_int() >= 0 && rhs.as_int() > 0) {
                        lhs.i = lhs.as_int() / rhs.as_int();
                    } else {
                        lhs = exec_binary_numeric(Op::BinaryFloorDiv, lhs, rhs);
                    }
                    break;
                }
                case ByteOp::BinaryMod: {
                    Value rhs = value_stack_.back();
                    value_stack_.pop_back();
                    Value& lhs = value_stack_.back();
                    if (lhs.is_int() && rhs.is_int() && lhs.as_int() >= 0 && rhs.as_int() > 0) {
                        lhs.i = lhs.as_int() % rhs.as_int();
                    } else {
                        lhs = exec_binary_numeric(Op::BinaryMod, lhs, rhs);
                    }
                    break;
                }
                case ByteOp::BinaryPow: {
                    Value rhs = value_stack_.back();
                    value_stack_.pop_back();
                    Value& lhs = value_stack_.back();
                    lhs = exec_binary_numeric(Op::BinaryPow, lhs, rhs);
                    break;
                }
                case ByteOp::BinaryBitAnd: {
                    Value rhs = value_stack_.back();
                    value_stack_.pop_back();
                    Value& lhs = value_stack_.back();
                    if (lhs.is_int() && rhs.is_int()) {
                        lhs.i = lhs.as_int() & rhs.as_int();
                    } else {
                        lhs = exec_binary_numeric(Op::BinaryBitAnd, lhs, rhs);
                    }
                    break;
                }
                case ByteOp::BinaryBitOr: {
                    Value rhs = value_stack_.back();
                    value_stack_.pop_back();
                    Value& lhs = value_stack_.back();
                    if (lhs.is_int() && rhs.is_int()) {
                        lhs.i = lhs.as_int() | rhs.as_int();
                    } else {
                        lhs = exec_binary_numeric(Op::BinaryBitOr, lhs, rhs);
                    }
                    break;
                }
                case ByteOp::BinaryBitXor: {
                    Value rhs = value_stack_.back();
                    value_stack_.pop_back();
                    Value& lhs = value_stack_.back();
                    if (lhs.is_int() && rhs.is_int()) {
                        lhs.i = lhs.as_int() ^ rhs.as_int();
                    } else {
                        lhs = exec_binary_numeric(Op::BinaryBitXor, lhs, rhs);
                    }
                    break;
                }
                case ByteOp::BinaryLShift: {
                    Value rhs = value_stack_.back();
                    value_stack_.pop_back();
                    Value& lhs = value_stack_.back();
                    if (lhs.is_int() && rhs.is_int() && rhs.as_int() >= 0 && rhs.as_int() < 64) {
                        lhs.i = static_cast<std::int64_t>(
                            static_cast<std::uint64_t>(lhs.as_int()) << static_cast<unsigned>(rhs.as_int())
                        );
                    } else {
                        lhs = exec_binary_numeric(Op::BinaryLShift, lhs, rhs);
                    }
                    break;
                }
                case ByteOp::BinaryRShift: {
                    Value rhs = value_stack_.back();
                    value_stack_.pop_back();
                    Value& lhs = value_stack_.back();
                    if (lhs.is_int() && rhs.is_int() && rhs.as_int() >= 0 && rhs.as_int() < 64) {
                        lhs.i = lhs.as_int() >> static_cast<unsigned>(rhs.as_int());
                    } else {
                        lhs = exec_binary_numeric(Op::BinaryRShift, lhs, rhs);
                    }
                    break;
                }
                case ByteOp::CompareLt: {
                    Value rhs = value_stack_.back();
                    value_stack_.pop_back();
                    Value& lhs = value_stack_.back();
                    if (lhs.is_int() && rhs.is_int()) {
                        lhs = Value::from_bool(lhs.as_int() < rhs.as_int());
                    } else {
                        lhs = exec_binary_numeric(Op::CompareLt, lhs, rhs);
                    }
                    break;
                }
                case ByteOp::CompareLe: {
                    Value rhs = value_stack_.back();
                    value_stack_.pop_back();
                    Value& lhs = value_stack_.back();
                    if (lhs.is_int() && rhs.is_int()) {
                        lhs = Value::from_bool(lhs.as_int() <= rhs.as_int());
                    } else {
                        lhs = exec_binary_numeric(Op::CompareLe, lhs, rhs);
                    }
                    break;
                }
                case ByteOp::CompareGt: {
                    Value rhs = value_stack_.back();
                    value_stack_.pop_back();
                    Value& lhs = value_stack_.back();
                    if (lhs.is_int() && rhs.is_int()) {
                        lhs = Value::from_bool(lhs.as_int() > rhs.as_int());
                    } else {
                        lhs = exec_binary_numeric(Op::CompareGt, lhs, rhs);
                    }
                    break;
                }
                case ByteOp::CompareGe: {
                    Value rhs = value_stack_.back();
                    value_stack_.pop_back();
                    Value& lhs = value_stack_.back();
                    if (lhs.is_int() && rhs.is_int()) {
                        lhs = Value::from_bool(lhs.as_int() >= rhs.as_int());
                    } else {
                        lhs = exec_binary_numeric(Op::CompareGe, lhs, rhs);
                    }
                    break;
                }
                case ByteOp::CompareEq: {
                    Value rhs = value_stack_.back();
                    value_stack_.pop_back();
                    Value& lhs = value_stack_.back();
                    if (lhs.is_int() && rhs.is_int()) {
                        lhs = Value::from_bool(lhs.as_int() == rhs.as_int());
                    } else {
                        lhs = Value::from_bool(values_equal(lhs, rhs));
                    }
                    break;
                }
                case ByteOp::CompareNe: {
                    Value rhs = value_stack_.back();
                    value_stack_.pop_back();
                    Value& lhs = value_stack_.back();
                    if (lhs.is_int() && rhs.is_int()) {
                        lhs = Value::from_bool(lhs.as_int() != rhs.as_int());
                    } else {
                        lhs = Value::from_bool(!values_equal(lhs, rhs));
                    }
                    break;
                }
                case ByteOp::CompareIs:
                case ByteOp::CompareIsNot: {
                    Value rhs = value_stack_.back();
                    value_stack_.pop_back();
                    Value lhs = value_stack_.back();
                    value_stack_.pop_back();
                    bool eq = is_identical(lhs, rhs);
                    value_stack_.push_back(Value::from_bool(inst.op == ByteOp::CompareIs ? eq : !eq));
                    break;
                }
                case ByteOp::CompareIn:
                case ByteOp::CompareNotIn: {
                    Value rhs = value_stack_.back();
                    value_stack_.pop_back();
                    Value lhs = value_stack_.back();
                    value_stack_.pop_back();
                    bool eq = rhs.as_obj()->contains(lhs);
                    value_stack_.push_back(Value::from_bool(inst.op == ByteOp::CompareIn ? eq : !eq));
                    break;
                }
                case ByteOp::Jump: {
                    last_frame.ip = inst.arg;
                    break;
                }
                case ByteOp::JumpIfFalse: {
                    Value cond = value_stack_.back();
                    value_stack_.pop_back();
                    if (!is_truthy(cond)) {
                        last_frame.ip = inst.arg;
                    }
                    break;
                }
                case ByteOp::JumpIfFalseOrPop: {
                    Value cond = value_stack_.back();
                    if (!is_truthy(cond)) {
                        last_frame.ip = inst.arg;
                    } else {
                        value_stack_.pop_back();
                    }
                    break;
                }
                case ByteOp::JumpIfTrueOrPop: {
                    Value cond = value_stack_.back();
                    if (is_truthy(cond)) {
                        last_frame.ip = inst.arg;
                    } else {
                        value_stack_.pop_back();
                    }
                    break;
                }
                case ByteOp::GetIter: {
                    Object* iter = value_stack_.back().as_obj();
                    Value new_iter = Value::from_obj(iter->make_iter());
                    value_stack_.pop_back();
                    value_stack_.push_back(new_iter);
                    break;
                }
                case ByteOp::ForIter: {
                    Object* iter = value_stack_.back().as_obj();
                    if (iter->type == ObjectType::Iterator) {
                        Value v;
                        auto* r_obj = static_cast<IterObject*>(iter);
                        if (r_obj->next(v)) {
                            value_stack_.push_back(v);
                        } else {
                            value_stack_.pop_back();
                            last_frame.ip = inst.arg;
                        }
                    } else {
                        throw std::runtime_error("TODO: running ForIter against unhandled ObjectType");
                    }
                    break;
                }
                case ByteOp::BuildList: {
                    std::size_t arg_size = inst.arg;
                    std::size_t start_idx = value_stack_.size() - arg_size;
                    ListObject* l = new ListObject(arg_size);
                    for (std::size_t i = start_idx; i < value_stack_.size(); ++i) {
                        l->append(std::move(value_stack_[i]));
                    }
                    value_stack_.resize(start_idx);
                    value_stack_.push_back(Value::from_obj(l));
                    break;
                }
                case ByteOp::BuildTuple: {
                    std::size_t arg_size = inst.arg;
                    std::size_t start_idx = value_stack_.size() - arg_size;
                    TupleObject* tple = new TupleObject(value_stack_.data() + start_idx, arg_size);
                    value_stack_.resize(start_idx);
                    value_stack_.push_back(Value::from_obj(tple));
                    break;
                }
                case ByteOp::BuildSet: {
                    std::size_t arg_size = inst.arg;
                    std::size_t start_idx = value_stack_.size() - arg_size;
                    SetObject* set = new SetObject(arg_size);
                    for (std::size_t i = start_idx; i < value_stack_.size(); ++i) {
                        set->add(std::move(value_stack_[i]));
                    }
                    value_stack_.resize(start_idx);
                    value_stack_.push_back(Value::from_obj(set));
                    break;
                }
                case ByteOp::BuildDict: {
                    std::size_t arg_size = inst.arg;
                    std::size_t start_idx = value_stack_.size() - (arg_size * 2);
                    DictObject* dict = new DictObject(arg_size);
                    for (std::size_t i = start_idx; i < value_stack_.size(); i += 2) {
                        dict->set_item(std::move(value_stack_[i]), std::move(value_stack_[i + 1]));
                    }
                    value_stack_.resize(start_idx);
                    value_stack_.push_back(Value::from_obj(dict));
                    break;
                }
                case ByteOp::BuildClass: {
                    std::size_t base_count = static_cast<std::size_t>(inst.arg);
                    std::size_t start = value_stack_.size() - base_count;
                    std::vector<ClassObject*> bases = std::vector<ClassObject*>{};
                    bases.reserve(value_stack_.size() - start);
                    for(std::size_t i = start; i < value_stack_.size(); i++){
                        ClassObject* cls = static_cast<ClassObject*>(value_stack_[i].as_obj()); 
                        bases.push_back(cls);
                    }
                    FunctionObject* body_fn = static_cast<FunctionObject*>(value_stack_[start -1].as_obj());
                    StringObject* name_obj = static_cast<StringObject*>(value_stack_[start - 2].as_obj());
                    std::string name = std::string(name_obj->view());

                    value_stack_.resize(start - 2);
                    Env* class_env = new Env();
                    class_env->parent = body_fn->captured_env;
                    ClassObject* cls = new ClassObject(name, bases, class_env);
                    value_stack_.push_back(Value::from_obj(cls));
                    call_stack_.push_back(ByteCallFrame{body_fn->fn_id, 0, value_stack_.size(), value_stack_.size(), class_env, true});
                    break;
                }
                case ByteOp::UnpackSequence: {
                    std::size_t size = inst.arg;
                    Value v = value_stack_.back();
                    value_stack_.pop_back();
                    if (!v.is_obj()) {
                        throw std::runtime_error("Trying to unpack non object!");
                    }
                    Object* o = v.as_obj();
                    if (o->len() != size) {
                        throw std::runtime_error(
                            "Trying to unpack an object of size " + std::to_string(o->len()) +
                            " into " + std::to_string(size) + " elements!"
                        );
                    }
                    for (; size-- > 0;) {
                        value_stack_.push_back(o->get_item(Value::from_int(size)));
                    }
                    break;
                }
                case ByteOp::LoadSubscript: {
                    Value idx = std::move(value_stack_.back());
                    value_stack_.pop_back();
                    if (!value_stack_.back().is_obj()) {
                        throw std::runtime_error("TypeError: object is not subscriptable");
                    }
                    Object* o = value_stack_.back().as_obj();
                    value_stack_.pop_back();
                    value_stack_.push_back(o->get_item(idx));
                    break;
                }
                case ByteOp::StoreSubscript: {
                    Value idx = std::move(value_stack_.back());
                    value_stack_.pop_back();
                    if (!value_stack_.back().is_obj()) {
                        throw std::runtime_error("TypeError: object does not support item assignment");
                    }
                    Object* o = value_stack_.back().as_obj();
                    value_stack_.pop_back();
                    Value v = value_stack_.back();
                    value_stack_.pop_back();
                    o->set_item(idx, v);
                    break;
                }
                case ByteOp::DeleteSubscript: {
                    Value key = std::move(value_stack_.back());
                    value_stack_.pop_back();
                    Value obj = std::move(value_stack_.back());
                    value_stack_.pop_back();
                    if (!obj.is_obj()) {
                        throw std::runtime_error("TypeError: object does not support item deletion");
                    }
                    obj.as_obj()->del_item(key);
                    break;
                }
                case ByteOp::LoadAttr: {
                    if (!value_stack_.back().is_obj()){
                        throw std::runtime_error("AttributeError: object has no attribute.");
                    }
                    Object* o = value_stack_.back().as_obj();
                    AttrCache& cache = bfn.attr_caches[inst.arg];
                    if (o->type == ObjectType::Instance) {
                        InstanceObject* inst_obj = static_cast<InstanceObject*>(o);
                        if (inst_obj->shape == cache.shape) {
                            if (cache.kind == AttrCacheKind::InstanceSlot) {
                                value_stack_.back() = inst_obj->slots[cache.slot];
                                break;
                            }
                            if (cache.version == g_class_version) {
                                if (cache.kind == AttrCacheKind::ClassMethod) {
                                    FunctionObject* fn = static_cast<FunctionObject*>(cache.cached_val.as_obj());
                                    value_stack_.back() = Value::from_obj(new BoundMethodObject(inst_obj, fn));
                                    break;
                                }
                                if (cache.kind == AttrCacheKind::ClassValue) {
                                    value_stack_.back() = cache.cached_val;
                                    break;
                                }
                            }
                        }
                        const std::string& attr = bfn.names[cache.name_idx];
                        std::uint32_t out_idx;
                        bool in_attr = inst_obj->shape->lookup_slot(attr, out_idx);
                        if (in_attr) {
                            cache.kind = AttrCacheKind::InstanceSlot;
                            cache.slot = out_idx;
                            cache.shape = inst_obj->shape;
                            value_stack_.back() = inst_obj->slots[out_idx];
                            break;
                        }
                        Value out;
                        in_attr = inst_obj->klass->lookup_attr(attr, out);
                        if (!in_attr) {
                            throw std::runtime_error("Attribute Error");
                        }
                        if (out.is_obj() && out.as_obj() != nullptr && out.as_obj()->type == ObjectType::Function) {
                            cache.kind = AttrCacheKind::ClassMethod;
                            cache.shape = inst_obj->shape;
                            cache.version = g_class_version;
                            cache.cached_val = out;
                            FunctionObject* fn = static_cast<FunctionObject*>(out.as_obj());
                            value_stack_.back() = Value::from_obj(new BoundMethodObject(inst_obj, fn));
                            break;
                        } else {
                            cache.kind = AttrCacheKind::ClassValue;
                            cache.shape = inst_obj->shape;
                            cache.version = g_class_version;
                            cache.cached_val = out;
                            value_stack_.back() = out;
                            break;
                        }
                    } else {
                        const std::string& attr = bfn.names[cache.name_idx];
                        value_stack_.back() = o->get_attr(attr);
                    }
                    break;
                }
                case ByteOp::StoreAttr: {
                    Value o = value_stack_.back();
                    value_stack_.pop_back();
                    Value v = value_stack_.back();
                    value_stack_.pop_back();
                    if (!o.is_obj()){
                        throw std::runtime_error("Trying to store in non object");
                    }
                    Object* obj = o.as_obj();
                    AttrCache& cache = bfn.attr_caches[inst.arg];
                    if (obj->type == ObjectType::Instance) {
                        InstanceObject* inst_obj = static_cast<InstanceObject*>(o.as_obj());
                        if (inst_obj->shape == cache.shape) {
                            if (cache.kind == AttrCacheKind::InstanceSlot) {
                                inst_obj->slots[cache.slot] = v;
                                break;
                            }
                            if (cache.kind == AttrCacheKind::Transition) {
                                inst_obj->shape = cache.next_shape;
                                inst_obj->slots.push_back(v);
                                break;
                            }
                        }
                        const std::string& attr = bfn.names[cache.name_idx];
                        std::uint32_t out_idx;
                        bool in_attr = inst_obj->shape->lookup_slot(attr, out_idx);
                        if (in_attr) {
                            cache.kind = AttrCacheKind::InstanceSlot;
                            cache.slot = out_idx;
                            cache.shape = inst_obj->shape;
                            inst_obj->slots[cache.slot] = v;
                            break;
                        }
                        Shape* old_shape = inst_obj->shape;
                        inst_obj->shape = inst_obj->shape->transition_add(attr, out_idx);
                        inst_obj->slots.push_back(v);
                        cache.kind = AttrCacheKind::Transition;
                        cache.shape = old_shape;
                        cache.next_shape = inst_obj->shape;
                        cache.slot = out_idx;
                    } else {
                        const std::string& attr = bfn.names[cache.name_idx];
                        obj->set_attr(attr, v);
                    }
                    break;
                }
                case ByteOp::Raise: {
                    throw std::runtime_error("TODO: ByteOp::Raise");
                }
                case ByteOp::MatchException: {
                    throw std::runtime_error("TODO: ByteOp::MatchException");
                }
                case ByteOp::Assert: {
                    Value cond = value_stack_.back();
                    value_stack_.pop_back();
                    if (!is_truthy(cond)) {
                        throw std::runtime_error(
                            "AssertionError: assertion failed in " + bfn.name +
                            " at ip " + std::to_string(last_frame.ip)
                        );
                    }
                    break;
                }
            }
        }
    }
}