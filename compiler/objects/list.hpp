#pragma once

#include "builtins.hpp"
#include "iterobject.hpp"
#include "object.hpp"
#include "value.hpp"

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include <stdexcept>
#include <string>

namespace cppython {

class ListIter;

class ListObject : public Object {
private:
    Value* data_ = nullptr;
    std::size_t size_ = 0;
    std::size_t capacity_ = 0;

    void grow(std::size_t min_cap) {
        if (min_cap == 0) {
            return;
        }
        // CPython 3.9+ ~1.125x growth, rounded up to a multiple of 4 (64B cache line for 16B Value).
        std::size_t new_cap = (min_cap + (min_cap >> 3) + 6) & ~std::size_t{3};
        void* raw = std::realloc(data_, new_cap * sizeof(Value));
        if (raw == nullptr) {
            throw std::bad_alloc();
        }
        data_ = static_cast<Value*>(raw);
        capacity_ = new_cap;
    }

    std::size_t normalize_index(std::int64_t idx) const {
        if (idx < 0) {
            idx += static_cast<std::int64_t>(size_);
        }
        if (idx < 0 || idx >= static_cast<std::int64_t>(size_)) {
            throw std::runtime_error("IndexError: list index out of range");
        }
        return static_cast<std::size_t>(idx);
    }

public:
    ListObject() : Object(ObjectType::List) {}

    explicit ListObject(std::size_t initial_cap) : Object(ObjectType::List) {
        if (initial_cap > 0) {
            grow(initial_cap);
        }
    }

    ~ListObject() override {
        std::free(data_);
    }

    ListObject(const ListObject&) = delete;
    ListObject& operator=(const ListObject&) = delete;

    void append(Value v) {
        if (size_ == capacity_) {
            grow(size_ + 1);
        }
        data_[size_++] = v;
    }

    Value pop() {
        if (size_ == 0) {
            throw std::runtime_error("IndexError: pop from empty list");
        }
        return data_[--size_];
    }

    Value at(std::size_t idx) const {
        return data_[idx];
    }

    std::size_t capacity() const {
        return capacity_;
    }

    ListObject* concat(const ListObject* other) const {
        std::size_t total = size_ + other->size_;
        auto* res = new ListObject(total);
        if (size_ > 0) {
            std::memcpy(res->data_, data_, size_ * sizeof(Value));
        }
        if (other->size_ > 0) {
            std::memcpy(res->data_ + size_, other->data_, other->size_ * sizeof(Value));
        }
        res->size_ = total;
        return res;
    }

    // --- Object overrides ---

    std::size_t len() const override {
        return size_;
    }

    bool is_truthy() const override {
        return size_ != 0;
    }

    Value get_item(const Value& key) override {
        if (!key.is_int()) {
            throw std::runtime_error("TypeError: list indices must be integers");
        }
        return data_[normalize_index(key.as_int())];
    }

    void set_item(const Value& key, const Value& val) override {
        if (!key.is_int()) {
            throw std::runtime_error("TypeError: list indices must be integers");
        }
        data_[normalize_index(key.as_int())] = val;
    }

    bool equals(const Object* other) const override {
        if (other == nullptr || other->type != ObjectType::List) {
            return false;
        }
        const auto* rhs = static_cast<const ListObject*>(other);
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

    Value get_attr(const std::string& name) override {
        if (name == "append") {
            return Value::from_obj(new BuiltinObject(
                "list.append",
                [this](const std::vector<Value>& args) -> Value {
                    if (args.size() != 1) {
                        throw std::runtime_error("TypeError: list.append() takes exactly one argument");
                    }
                    this->append(args[0]);
                    return Value::none();
                }
            ));
        }
        if (name == "pop") {
            return Value::from_obj(new BuiltinObject(
                "list.pop",
                [this](const std::vector<Value>& args) -> Value {
                    if (args.size() != 0) {
                        throw std::runtime_error("TypeError: list.pop() takes no arguments");
                    }
                    return this->pop();
                }
            ));
        }
        throw std::runtime_error("AttributeError: 'list' object has no attribute '" + name + "'");
    }

    IterObject* make_iter() override;
};

class ListIter : public IterObject {
private:
    ListObject* lst_;
    std::size_t idx_ = 0;

public:
    explicit ListIter(ListObject* lst) : IterObject(), lst_(lst) {}

    bool next(Value& out) override {
        if (idx_ >= lst_->len()) {
            return false;
        }
        out = lst_->at(idx_++);
        return true;
    }
};

inline IterObject* ListObject::make_iter() {
    return new ListIter(this);
}

} // namespace cppython
