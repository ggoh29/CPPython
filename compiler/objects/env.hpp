#pragma once

#include "object.hpp"
#include "value.hpp"
#include <unordered_map>


namespace cppython {

class Env : public Object {
    public:
        std::unordered_map<std::string, Value> vars;
        Env* parent = nullptr;
    };
}