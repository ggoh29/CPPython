#pragma once
#include "hash.hpp"
#include "object.hpp"
#include "value.hpp"
#include "iterobject.hpp"
#include <cstdint>
#include <stdexcept>


namespace cppython {

class RangeIter : public IterObject {
    std::int64_t cur;
    std::int64_t stop;
    std::int64_t step;
    public:
        explicit RangeIter(std::int64_t cur, std::int64_t stop, std::int64_t step) : 
            IterObject(),cur(cur),stop(stop),step(step) {
                if (step == 0){
                    throw std::runtime_error("Step size cannot be 0!");
                }
            };
        bool next(Value& out){
            if (
                ((this->step > 0) && (this->cur >= this->stop)) 
                || ((this->step < 0) && (this->cur <= this->stop))
            )                   
            {
                return false;                                                                                                                                                                   
            }
            out = Value::from_int(this->cur);
            this->cur += this->step;
            return true;
        }
        IterObject* make_iter() override {return this;};
};

class RangeObject : public Object {
    std::int64_t start;
    std::int64_t stop;
    std::int64_t step;
    public:
        explicit RangeObject(std::int64_t start, std::int64_t stop, std::int64_t step) : 
            Object(ObjectType::Range),start(start),stop(stop),step(step) {
                if (step == 0){
                    throw std::runtime_error("Step size cannot be 0!");
                }
            };
        IterObject* make_iter() override {return new RangeIter(this->start, this->stop, this->step);};
        std::uint64_t hash() const override {
            return splitmix64(static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(this)));
        }
};

}