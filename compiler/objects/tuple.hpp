#pragma once

#include "hash.hpp"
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
    mutable std::uint64_t hash_ = 0;
    mutable bool has_hash_ = false;

    std::size_t normalize_index(std::int64_t idx) const {
        if (idx < 0) {
            idx += static_cast<std::int64_t>(size_);
        }
        if (idx < 0 || idx >= static_cast<std::int64_t>(size_)) {
            throw std::runtime_error("IndexError: tuple index out of range");
        }
        return static_cast<std::size_t>(idx);
    }

    struct TakeOwnership {};
    TupleObject(TakeOwnership, Value* owned_buf, std::size_t count)
        : Object(ObjectType::Tuple), data_(owned_buf), size_(count) {}

public:
    // Empty tuple () — allocates 0 bytes
    TupleObject() : Object(ObjectType::Tuple) {}

    TupleObject(const Value* items, std::size_t count) : Object(ObjectType::Tuple) {
        if (count == 0) {
            return;
        }
        void* raw = std::malloc(count * sizeof(Value));
        if (raw == nullptr) {
            throw std::bad_alloc();
        }
        data_ = static_cast<Value*>(raw);
        std::memcpy(data_, items, count * sizeof(Value));
        size_ = count;
    }

    ~TupleObject() override {
        std::free(data_);
    }

    TupleObject(const TupleObject&) = delete;
    TupleObject& operator=(const TupleObject&) = delete;

    Value at(std::size_t idx) const {
        return data_[idx];
    }

    TupleObject* concat(const TupleObject* other) const {
        std::size_t total = size_ + other->size_;
        if (total == 0) {
            return new TupleObject();
        }
        Value* raw = static_cast<Value*>(std::malloc(total * sizeof(Value)));
        if (raw == nullptr) {
            throw std::bad_alloc();
        }
        if (size_ > 0) {
            std::memcpy(raw, data_, size_ * sizeof(Value));
        }
        if (other->size_ > 0) {
            std::memcpy(raw + size_, other->data_, other->size_ * sizeof(Value));
        }
        return new TupleObject(TakeOwnership{}, raw, total);
    }

    // --- Object overrides ---

    std::size_t len() const override {
        return size_;
    }

    bool is_truthy() const override {
        return size_ != 0;
    }

    std::uint64_t hash() const override {
        if (!has_hash_) {
            constexpr std::uint64_t m = 0x880355f21e6d1965ULL;
            std::uint64_t h = splitmix64(static_cast<std::uint64_t>(size_) ^ 0x345678ULL);
            for (std::size_t i = 0; i < size_; ++i) {
                h ^= fasthash_mix(hash_value(data_[i]));
                h *= m;
            }
            hash_ = fasthash_mix(h);
            has_hash_ = true;
        }
        return hash_;
    }

    Value get_item(const Value& key) override {
        if (!key.is_int()) {
            throw std::runtime_error("TypeError: tuple indices must be integers");
        }
        return data_[normalize_index(key.as_int())];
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
