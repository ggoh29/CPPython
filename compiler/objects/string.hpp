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
#include <string_view>

namespace cppython {

class StringIter;

class StringObject : public Object {
private:
    char* data_ = nullptr;
    std::size_t size_ = 0; // immutable & exact-sized (+1 byte for trailing '\0')
    mutable std::uint64_t hash_ = 0;
    mutable bool has_hash_ = false;

    std::size_t normalize_index(std::int64_t idx) const {
        if (idx < 0) {
            idx += static_cast<std::int64_t>(size_);
        }
        if (idx < 0 || idx >= static_cast<std::int64_t>(size_)) {
            throw std::runtime_error("IndexError: string index out of range");
        }
        return static_cast<std::size_t>(idx);
    }

    // Internal tag-dispatch ctor for transferring ownership of a freshly malloc'd buffer
    // (avoids an extra copy in concat()).
    struct TakeOwnership {};
    StringObject(TakeOwnership, char* owned_buf, std::size_t count)
        : Object(ObjectType::String), data_(owned_buf), size_(count) {}

public:
    // Empty string "" — allocates 0 bytes
    StringObject() : Object(ObjectType::String) {}

    StringObject(const char* bytes, std::size_t count) : Object(ObjectType::String) {
        // TODO:
        // 1. If count == 0, return early (data_ stays nullptr, size_ stays 0).
        // 2. Allocate count + 1 bytes with std::malloc (+1 for trailing '\0').
        //    If nullptr, throw std::bad_alloc().
        // 3. Assign data_ = static_cast<char*>(raw), std::memcpy(data_, bytes, count),
        //    set data_[count] = '\0', and set size_ = count.
        (void)bytes;
        (void)count;
    }

    explicit StringObject(std::string_view sv) : StringObject(sv.data(), sv.size()) {}

    ~StringObject() override {
        std::free(data_);
    }

    StringObject(const StringObject&) = delete;
    StringObject& operator=(const StringObject&) = delete;

    const char* data() const {
        return data_;
    }

    std::string_view view() const {
        return data_ ? std::string_view(data_, size_) : std::string_view{};
    }

    std::uint64_t hash() const {
        if (!has_hash_) {
            std::uint64_t h = 14695981039346656037ULL; // FNV-1a 64-bit offset basis
            for (std::size_t i = 0; i < size_; ++i) {
                h ^= static_cast<unsigned char>(data_[i]);
                h *= 1099511628211ULL; // FNV-1a 64-bit prime
            }
            hash_ = h;
            has_hash_ = true;
        }
        return hash_;
    }

    StringObject* concat(const StringObject* other) const {
        // TODO:
        // 1. std::size_t total = size_ + other->size_; if total == 0, return new StringObject().
        // 2. Allocate total + 1 bytes with std::malloc; if nullptr, throw std::bad_alloc().
        // 3. If size_ > 0, std::memcpy(buf, data_, size_).
        //    If other->size_ > 0, std::memcpy(buf + size_, other->data_, other->size_).
        //    Set buf[total] = '\0'.
        // 4. Return new StringObject(TakeOwnership{}, buf, total).
        (void)other;
        throw std::runtime_error("TODO: StringObject::concat");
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
        // 2. Normalize index with normalize_index(key.as_int()).
        // 3. Return Value::from_obj(new StringObject(data_ + idx, 1)).
        (void)key;
        throw std::runtime_error("TODO: StringObject::get_item");
    }

    bool equals(const Object* other) const override {
        // TODO:
        // 1. If other == nullptr || other->type != ObjectType::String, return false.
        // 2. Cast to const StringObject* rhs; if size_ != rhs->size_, return false.
        // 3. (Optional fast path) If has_hash_ && rhs->has_hash_ && hash_ != rhs->hash_, return false.
        // 4. Return size_ == 0 || std::memcmp(data_, rhs->data_, size_) == 0.
        (void)other;
        throw std::runtime_error("TODO: StringObject::equals");
    }

    IterObject* make_iter() override;
};

class StringIter : public IterObject {
private:
    StringObject* str_;
    std::size_t idx_ = 0;

public:
    explicit StringIter(StringObject* str) : IterObject(), str_(str) {}

    bool next(Value& out) override {
        if (idx_ >= str_->len()) {
            return false;
        }
        out = Value::from_obj(new StringObject(str_->data() + idx_, 1));
        ++idx_;
        return true;
    }
};

inline IterObject* StringObject::make_iter() {
    return new StringIter(this);
}

} // namespace cppython
