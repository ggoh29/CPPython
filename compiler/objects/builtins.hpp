#pragma once

#include "hash.hpp"
#include "object.hpp"
#include "value.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace cppython {

using BuiltinFn = std::function<Value(const std::vector<Value>&)>;

class BuiltinObject : public Object {
public:
    std::string name;
    BuiltinFn fn;

    BuiltinObject(std::string name, BuiltinFn fn)
        : Object(ObjectType::Builtin), name(std::move(name)), fn(std::move(fn)) {}

    std::uint64_t hash() const override {
        return splitmix64(static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(this)));
    }
};

} // namespace cppython
