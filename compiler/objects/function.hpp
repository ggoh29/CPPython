#pragma once

#include "hash.hpp"
#include "object.hpp"
#include "env.hpp"

#include <cstdint>

namespace cppython {

class FunctionObject : public Object {
    public:
        std::size_t fn_id;
        Env* captured_env;
        explicit FunctionObject(std::size_t id, Env* env) : Object(ObjectType::Function),fn_id(id),captured_env(env) {};
        std::uint64_t hash() const override {
            return splitmix64(static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(this)));
        }
    };
}