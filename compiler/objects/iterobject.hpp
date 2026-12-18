#pragma once
#include "object.hpp"
#include "value.hpp"
#include <cstdint>


namespace cppython {

class IterObject : public Object {
    public:
        virtual bool next(Value& out) = 0;
        virtual IterObject* make_iter() override {return this;};
        IterObject() : Object(ObjectType::Iterator) {}
};



}