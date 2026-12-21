#pragma once

#include "value.hpp"

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>

namespace cppython {

enum class ObjectType : std::uint8_t  {
    Env,
    Function,
    Builtin,
    Range,
    Iterator, 
    List,
    Tuple,
    String,
    Set,
    Object,
};
class IterObject;

class Object {
    public:
        ObjectType type; 
        explicit Object(ObjectType ot) : type(ot) {}
        virtual ~Object() = default;
        virtual IterObject* make_iter() { throw std::runtime_error("TypeError: object is not iterable"); }
        virtual Value get_attr(const std::string& name) { throw std::runtime_error("AttributeError: object has no attribute '" + name + "'"); }
        virtual Value get_item(const Value&) { throw std::runtime_error("TypeError: object is not subscriptable"); }
        virtual void set_item(const Value&, const Value&) { throw std::runtime_error("TypeError: object does not support item assignment"); }
        virtual std::size_t len() const { throw std::runtime_error("TypeError: object has no len()"); }
        virtual bool equals(const Object* other) const { return this == other; }
        virtual bool is_truthy() const { return true; }
};

inline bool values_equal(const Value& lhs, const Value& rhs) {
    auto is_num = [](const Value& v) {
        return v.is_int() || v.is_float() || v.is_bool();
    };
    auto to_i64 = [](const Value& v) -> std::int64_t {
        return v.is_bool() ? (v.as_bool() ? 1 : 0) : v.as_int();
    };
    auto to_f64 = [&](const Value& v) -> double {
        return v.is_float() ? v.as_float() : static_cast<double>(to_i64(v));
    };

    if (is_num(lhs) && is_num(rhs)) {
        if (lhs.is_float() || rhs.is_float()) {
            return to_f64(lhs) == to_f64(rhs);
        }
        return to_i64(lhs) == to_i64(rhs);
    }
    if (lhs.tag != rhs.tag) {
        return false;
    }
    if (lhs.is_none()) {
        return true;
    }
    if (lhs.is_obj()) {
        if (lhs.as_obj() == nullptr || rhs.as_obj() == nullptr) {
            return lhs.as_obj() == rhs.as_obj();
        }
        return lhs.as_obj()->equals(rhs.as_obj());
    }
    return false;
}

} // namespace cppython
