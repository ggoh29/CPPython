#pragma once

#include "object.hpp"

namespace cppython {

    class List : public Object {
    public:
        List()

        void append(Object* obj) {
            elements_.push_back(obj);
        }

        const std::vector<Object*>& elements() const {
            return elements_;
        }

    }

}