#pragma once

#include "object.hpp"
#include "value.hpp"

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
};

} // namespace cppython
