#pragma once

#include "hash.hpp"
#include "value.hpp"

#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>

namespace cppython {

// C++ bridge exception thrown by VM ops and containers so Executor can catch it
// and unwind Python try/except handlers. Inherits from std::runtime_error so
// unhandled errors still print cleanly in main().
struct PyRaise : std::runtime_error {
    std::string exc_type;
    std::string message;

    PyRaise(std::string type, std::string msg)
        : std::runtime_error(type + ": " + msg),
          exc_type(std::move(type)),
          message(std::move(msg)) {}
};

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
    Dict,
    Class,
    Instance,
    BoundMethod,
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
        virtual void set_attr(const std::string& name, const Value&) { throw std::runtime_error("AttributeError: object has no attribute '" + name + "'"); }
        virtual Value get_item(const Value&) { throw std::runtime_error("TypeError: object is not subscriptable"); }
        virtual void set_item(const Value&, const Value&) { throw std::runtime_error("TypeError: object does not support item assignment"); }
        virtual void del_item(const Value&) { throw std::runtime_error("TypeError: object does not support item deletion"); }
        virtual std::size_t len() const { throw std::runtime_error("TypeError: object has no len()"); }
        virtual bool equals(const Object* other) const { return this == other; }
        virtual bool is_truthy() const { return true; }
        virtual std::uint64_t hash() const { throw std::runtime_error("TypeError: unhashable type"); }
        virtual bool contains(const Value&) const { throw std::runtime_error("TypeError: argument is not iterable"); }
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

inline std::uint64_t hash_value(const Value& v) {
    switch (v.tag) {
        case ValueTag::Unbound:
            throw PyRaise("TypeError", "unhashable type");
        case ValueTag::None:
            return splitmix64(0x9e3779b97f4a7c15ULL);
        case ValueTag::Bool:
            return splitmix64(v.as_bool() ? 1ULL : 0ULL);
        case ValueTag::Int:
            return splitmix64(static_cast<std::uint64_t>(v.as_int()));
        case ValueTag::Float: {
            double d = v.as_float();
            if (d == 0.0) {
                d = 0.0; // normalize -0.0 -> +0.0
            }
            if (std::isfinite(d) && std::trunc(d) == d &&
                d >= -9223372036854775808.0 && d < 9223372036854775808.0) {
                return splitmix64(static_cast<std::uint64_t>(static_cast<std::int64_t>(d)));
            }
            return splitmix64(std::bit_cast<std::uint64_t>(d));
        }
        case ValueTag::Obj:
            if (v.as_obj() == nullptr) {
                throw std::runtime_error("TypeError: unhashable type");
            }
            return v.as_obj()->hash();
    }
    throw std::runtime_error("TypeError: unhashable type");
}

} // namespace cppython
