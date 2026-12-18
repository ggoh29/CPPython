#pragma once

#include "object.hpp"
#include "value.hpp"
#include <unordered_map>


namespace cppython {

class Env : public Object {
    public:
        Env() : Object(ObjectType::Env) {};
        std::unordered_map<std::string, Value> vars;
        Env* parent = nullptr;
    };
}