#pragma once

#include "iterobject.hpp"
#include "object.hpp"
#include "value.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include <stdexcept>

namespace cppython {

class TupleIter;

class TupleObject : public Object {
private:
    Value* data_ = nullptr;
    std::size_t size_ = 0; // immutable & exact-sized (no capacity_ slack)

    std::size_t normalize_index(std::int64_t idx) const {
        if (idx < 0) {
            idx += static_cast<std::int64_t>(size_);
        }
        if (idx < 0 || idx >= static_cast<std::int64_t>(size_)) {
            throw std::runtime_error("IndexError: tuple index out of range");
        }
        return static_cast<std::size_t>(idx);
    }

public:
    // Empty tuple () — allocates 0 bytes
    TupleObject() : Object(ObjectType::Tuple) {}

    TupleObject(const Value* items, std::size_t count) : Object(ObjectType::Tuple) {
        // TODO:
        // If count > 0:
        // 1. Allocate exact count * sizeof(Value) bytes with std::malloc.
        // 2. If nullptr, throw std::bad_alloc().
        // 3. Copy items into data_ (std::memcpy is safe since Value is trivially copyable).
        // 4. Set size_ = count.
        (void)items;
        (void)count;
    }

    ~TupleObject() override {
        std::free(data_);
    }

    TupleObject(const TupleObject&) = delete;
    TupleObject& operator=(const TupleObject&) = delete;

    Value at(std::size_t idx) const {
        return data_[idx];
    }

    // --- Object overrides ---

    std::size_t len() const override {
        return size_;
    }

    bool is_truthy() const override {
        return size_ != 0;
    }

    Value get_item(const Value& key) override {
        // TODO:
        // 1. Check key.is_int() (throw TypeError otherwise).
        // 2. Return data_[normalize_index(key.as_int())].
        (void)key;
        throw std::runtime_error("TODO: TupleObject::get_item");
    }

    bool equals(const Object* other) const override {
        if (other == nullptr || other->type != ObjectType::Tuple) {
            return false;
        }
        const auto* rhs = static_cast<const TupleObject*>(other);
        if (size_ != rhs->size_) {
            return false;
        }
        for (std::size_t i = 0; i < size_; ++i) {
            if (!values_equal(data_[i], rhs->data_[i])) {
                return false;
            }
        }
        return true;
    }

    IterObject* make_iter() override;
};

class TupleIter : public IterObject {
private:
    TupleObject* tup_;
    std::size_t idx_ = 0;

public:
    explicit TupleIter(TupleObject* tup) : IterObject(), tup_(tup) {}

    bool next(Value& out) override {
        if (idx_ >= tup_->len()) {
            return false;
        }
        out = tup_->at(idx_++);
        return true;
    }
};

inline IterObject* TupleObject::make_iter() {
    return new TupleIter(this);
}

} // namespace cppython
