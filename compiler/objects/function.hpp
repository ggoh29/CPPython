#pragma once

#include "object.hpp"
#include "env.hpp"

namespace cppython {

class FunctionObject : public Object {
    public:
        std::size_t fn_id;
        Env* captured_env;
        explicit FunctionObject(std::size_t id, Env* env) : Object(ObjectType::Function),fn_id(id),captured_env(env) {};
    };
}