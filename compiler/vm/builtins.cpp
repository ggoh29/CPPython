#include "vm/builtins.hpp"

#include "objects/builtins.hpp"
#include "objects/range.hpp"
#include "objects/set.hpp"
#include "objects/string.hpp"

#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace cppython {

namespace {

Value builtin_range(const std::vector<Value>& args) {
    if (! ((0 < args.size()) && (args.size() <= 3))){
        throw std::runtime_error("range function must be called with 1,2 or 3 arguments.");
    }
    Value v;
    if( args.size() == 1){
        v = Value::from_obj(new RangeObject(0, args[0].as_int(), 1));
    }
    else if (args.size() == 2){
        v = Value::from_obj(new RangeObject(args[0].as_int(), args[1].as_int(), 1));
    }
    else {
        v = Value::from_obj(new RangeObject(args[0].as_int(), args[1].as_int(), args[2].as_int()));
    }
    return v;
}

Value builtin_len(const std::vector<Value>& args) {
    if (args.size() != 1){
        throw std::runtime_error("len function must be called with 1 argument");
    }
    if (args[0].tag != ValueTag::Obj){
        throw std::runtime_error("Error trying to call len on non object");
    }
    Object* o = args[0].as_obj();
    Value v = Value::from_int(o->len());
    return v;
}

Value builtin_set(const std::vector<Value>& args) {
    if (args.size() > 1){
        throw std::runtime_error("set function must be called with 0 or 1 argument");
    }
    if (args.size() == 0){
        return Value::from_obj(new SetObject());
    } else {
        if (!args[0].is_obj()){
            throw std::runtime_error("Trying to create set of a non object.");
        }
        Object* o = static_cast<Object*>(args[0].as_obj());
        IterObject* iter = o->make_iter();
        Value v;
        SetObject* set = new SetObject();
        while (iter->next(v)){
            set->add(v);
        }
        return Value::from_obj(set);
    }
}

Value builtin_print(const std::vector<Value>& args) {
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (i > 0) {
            std::cout << ' ';
        }
        const Value& v = args[i];
        switch (v.tag) {
            case ValueTag::None:  std::cout << "None"; break;
            case ValueTag::Bool:  std::cout << (v.as_bool() ? "True" : "False"); break;
            case ValueTag::Int:   std::cout << v.as_int(); break;
            case ValueTag::Float: std::cout << v.as_float(); break;
            case ValueTag::Obj: {
                Object* o = v.as_obj();
                if (o != nullptr && o->type == ObjectType::String) {
                    std::cout << static_cast<const StringObject*>(o)->view();
                } else {
                    std::cout << "<object " << o << ">";
                }
                break;
            }
        }
    }
    std::cout << '\n';
    return Value::none();
}

} // namespace

void register_builtins(Env* env) {
    env->vars["range"] = Value::from_obj(new BuiltinObject("range", builtin_range));
    env->vars["len"] = Value::from_obj(new BuiltinObject("len", builtin_len));
    env->vars["set"] = Value::from_obj(new BuiltinObject("set", builtin_set));
    env->vars["print"] = Value::from_obj(new BuiltinObject("print", builtin_print));
    // Future builtins: sorted, ...
}

} // namespace cppython
