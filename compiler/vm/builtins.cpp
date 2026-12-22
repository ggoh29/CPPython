#include "vm/builtins.hpp"

#include "objects/builtins.hpp"
#include "objects/range.hpp"
#include "objects/set.hpp"

#include <cstdint>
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

} // namespace

void register_builtins(Env* env) {
    env->vars["range"] = Value::from_obj(new BuiltinObject("range", builtin_range));
    env->vars["len"] = Value::from_obj(new BuiltinObject("len", builtin_len));
    env->vars["set"] = Value::from_obj(new BuiltinObject("set", builtin_set));
    // Future builtins: print, sorted, ...
}

} // namespace cppython
