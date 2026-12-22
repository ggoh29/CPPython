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
        if (count == 0) {
            return;
        }
        char* raw = static_cast<char*>(std::malloc((count + 1) * sizeof(char)));
        if (raw == nullptr){
            throw std::bad_alloc();
        }
        data_ = raw;
        std::memcpy(data_, bytes, count * sizeof(char));
        data_[count] = '\0';
        size_ = count;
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

    std::uint64_t hash() const override {
        if (!has_hash_) {
            hash_ = fasthash64(data_, size_);
            has_hash_ = true;
        }
        return hash_;
    }

    StringObject* concat(const StringObject* other) const {
        std::size_t total = size_ + other->size_;
        if (total == 0){
            return new StringObject();
        }
        char* raw = static_cast<char*>(std::malloc((total + 1) * sizeof(char)));
        if (raw == nullptr){
            throw std::bad_alloc();
        }
        if (size_ > 0){
            std::memcpy(raw, data_, size_ * sizeof(char));
        }
        if (other->size_ > 0){
            std::memcpy(raw + (size_), other->data_, (other->size_) * sizeof(char));
        }
        raw[total] = '\0';
        return new StringObject(TakeOwnership{}, raw, total);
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
            throw std::runtime_error("TypeError: string indices must be integers");
        }
        return Value::from_obj(new StringObject(data_ + normalize_index(key.as_int()), 1));
    }

    bool equals(const Object* other) const override {
        if (this == other) {
            return true;
        }
        if (other == nullptr || other->type != ObjectType::String) {
            return false;
        }
        const auto* rhs = static_cast<const StringObject*>(other);
        if (size_ != rhs->size_) {
            return false;
        }
        if (has_hash_ && rhs->has_hash_ && hash_ != rhs->hash_) {
            return false;
        }
        return size_ == 0 || std::memcmp(data_, rhs->data_, size_) == 0;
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
