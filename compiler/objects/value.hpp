#pragma once

#include <cstdint>

namespace cppython {

class Object; // forward declaration — no need to include object.hpp here                                                                                                                                                                              
                                                                                                                                                                                                                                                        
enum class ValueTag : std::uint8_t {                                                                                                                                                                                                                   
    None,                                                                                                                                                                                                                                              
    Bool,
    Int,                                                                                                                                                                                                                                               
    Float,                                                                                                                                                                                                                                             
    Obj,
};

struct Value {
    ValueTag tag = ValueTag::None;
    union {
        bool b;
        std::int64_t i;
        double d;
        Object* obj;
    };

    // Constructors / factories
    Value() : tag(ValueTag::None), i(0) {}

    static Value none()                 { return Value{}; }
    static Value from_bool(bool v)      { Value val; val.tag = ValueTag::Bool;  val.b = v;   return val; }
    static Value from_int(std::int64_t v){ Value val; val.tag = ValueTag::Int;   val.i = v;   return val; }
    static Value from_float(double v)   { Value val; val.tag = ValueTag::Float; val.d = v;   return val; }
    static Value from_obj(Object* o)    { Value val; val.tag = ValueTag::Obj;   val.obj = o; return val; }

    // Type checks
    bool is_none()  const { return tag == ValueTag::None; }
    bool is_bool()  const { return tag == ValueTag::Bool; }
    bool is_int()   const { return tag == ValueTag::Int; }
    bool is_float() const { return tag == ValueTag::Float; }
    bool is_obj()   const { return tag == ValueTag::Obj; }

    // Accessors
    bool as_bool()        const { return b; }
    std::int64_t as_int() const { return i; }
    double as_float()     const { return d; }
    Object* as_obj()      const { return obj; }
};

} 