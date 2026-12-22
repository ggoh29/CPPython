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
    // TODO:
    // - 0 args: return Value::from_obj(new SetObject())
    // - 1 arg:  iterate over args[0] (via make_iter() / next()) and add each item to a new SetObject
    // - otherwise: throw TypeError
    (void)args;
    throw std::runtime_error("TODO: builtin set()");
}

} // namespace

void register_builtins(Env* env) {
    env->vars["range"] = Value::from_obj(new BuiltinObject("range", builtin_range));
    env->vars["len"] = Value::from_obj(new BuiltinObject("len", builtin_len));
    env->vars["set"] = Value::from_obj(new BuiltinObject("set", builtin_set));
    // Future builtins: print, sorted, ...
}

} // namespace cppython
