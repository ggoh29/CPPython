#pragma once

#include "iterobject.hpp"
#include "object.hpp"
#include "value.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <stdexcept>

namespace cppython {

class DictIter;

struct DictEntry {
    std::uint64_t hash = 0;
    Value key;
    Value value;
    bool alive = false;
};

class DictObject : public Object {
public:
    static constexpr std::int32_t kEmpty = -1;
    static constexpr std::int32_t kDummy = -2;

private:
    std::int32_t* indices_ = nullptr; // sparse hash table (length table_cap_): kEmpty, kDummy, or dense index >= 0
    DictEntry* entries_ = nullptr;    // dense insertion-ordered array (length entries_cap_)
    std::size_t table_cap_ = 0;       // power of two (0 when empty)
    std::size_t entries_cap_ = 0;     // (table_cap_ * 2) / 3
    std::size_t n_entries_ = 0;       // appended slots in entries_ (alive + deleted holes)
    std::size_t size_ = 0;            // live (alive == true) entries

    void rehash(std::size_t min_cap) {
        std::size_t new_table_cap = (min_cap < 8) ? 8 : std::bit_ceil(min_cap);
        std::size_t new_entries_cap = (new_table_cap * 2) / 3;
        std::int32_t* indices = static_cast<std::int32_t*>(std::malloc(new_table_cap * sizeof(std::int32_t)));
        if (indices == nullptr) {
            throw std::bad_alloc();
        }
        std::int32_t new_table_cap_32 = static_cast<std::int32_t>(new_table_cap);
        for (std::int32_t i = 0; i < new_table_cap_32; i++){
            indices[i] = -1;
        }
        DictEntry* new_entries = static_cast<DictEntry*>(std::malloc(new_entries_cap * sizeof(DictEntry)));
        if (new_entries == nullptr) {
            std::free(indices_);
            throw std::bad_alloc();
        }
        if (table_cap_ > 0){
            std::int32_t new_n = 0;
            std::int32_t n_entries_32 = static_cast<std::int32_t>(n_entries_);
            for (std::int32_t i = 0; i < n_entries_32; i++ ){
                if( !entries_[i].alive ){
                    continue;
                }
                std::size_t idx = entries_[i].hash & (new_table_cap - 1);
                while (indices[idx] != kEmpty) {
                    idx = (idx + 1) & (new_table_cap - 1);
                }
                indices[idx] = new_n;
                new_entries[new_n] = entries_[i];
                ++new_n;
            }
        }
        std::free(indices_);
        std::free(entries_);
        indices_ = indices;
        entries_ = new_entries;
        table_cap_ = new_table_cap;
        entries_cap_ = new_entries_cap;
        n_entries_ = size_;
    }

public:
    DictObject() : Object(ObjectType::Dict) {}

    explicit DictObject(std::size_t initial_cap) : Object(ObjectType::Dict) {
        if (initial_cap > 0) {
            rehash(initial_cap);
        }
    }

    ~DictObject() override {
        std::free(indices_);
        std::free(entries_);
    }

    DictObject(const DictObject&) = delete;
    DictObject& operator=(const DictObject&) = delete;

    std::size_t num_entries() const {
        return n_entries_;
    }

    const DictEntry& entry_at(std::size_t idx) const {
        return entries_[idx];
    }

    // --- Object overrides ---

    std::size_t len() const override {
        return size_;
    }

    bool is_truthy() const override {
        return size_ != 0;
    }

    Value get_item(const Value& key) override {
        if(table_cap_ == 0){
            throw std::runtime_error("KeyError! dict does not contain key");
        }
        std::size_t hash = hash_value(key);
        std::size_t mask = table_cap_ - 1;
        std::size_t idx = hash & mask;
        while( true ){
            if (indices_[idx] == kEmpty){
                throw std::runtime_error("KeyError! dict does not contain key");
            }
            else if (indices_[idx] == kDummy){}
            else {
                if ((entries_[indices_[idx]].hash == hash) && (values_equal(entries_[indices_[idx]].key, key))){
                    return entries_[indices_[idx]].value;
                }
            }
            idx = (idx + 1) & mask;
        }
    }

    void set_item(const Value& key, const Value& val) override {
        std::size_t hash = hash_value(key);
        if((table_cap_ == 0) || (n_entries_ >= entries_cap_)){
            rehash((size_ + 1) * 3 > table_cap_ ? table_cap_ * 2 : table_cap_);
        }
        std::size_t mask = table_cap_ - 1;
        std::size_t idx = hash & mask;
        std::size_t tombstone_hash = table_cap_;
        while( true ){
            if (indices_[idx] == kEmpty){
                idx = (tombstone_hash < table_cap_) ? tombstone_hash : idx;
                indices_[idx] = static_cast<std::int32_t>(n_entries_);
                entries_[n_entries_] = DictEntry{hash, key, val, true};
                size_++;
                n_entries_ ++;
                break;
            }
            else if (indices_[idx] == kDummy){
                if (tombstone_hash ==table_cap_){
                    tombstone_hash = idx;
                }
            }
            else {
                if ((entries_[indices_[idx]].hash == hash) && (values_equal(entries_[indices_[idx]].key, key))){
                    entries_[indices_[idx]].value = val;
                    return;
                }
            }
            idx = (idx + 1) & mask;
        }
    }

    void del_item(const Value& key) override {
        if(table_cap_ == 0){
            throw std::runtime_error("KeyError! dict does not contain key");
        }
        std::size_t hash = hash_value(key);
        std::size_t mask = table_cap_ - 1;
        std::size_t idx = hash & mask;
        while( true ){
            if (indices_[idx] == kEmpty){
                throw std::runtime_error("KeyError! dict does not contain key");
            }
            else if (indices_[idx] == kDummy){}
            else {
                if ((entries_[indices_[idx]].hash == hash) && (values_equal(entries_[indices_[idx]].key, key))){
                    entries_[indices_[idx]].alive = false;
                    indices_[idx] = kDummy;
                    size_--;
                    return;
                }
            }
            idx = (idx + 1) & mask;
        }
    }

    bool contains(const Value& key) const override {
        if(table_cap_ == 0){
            return false;
        }
        std::size_t hash = hash_value(key);
        std::size_t mask = table_cap_ - 1;
        std::size_t idx = hash & mask;
        while( true ){
            if (indices_[idx] == kEmpty){
                return false;
            }
            else if (indices_[idx] == kDummy){}
            else {
                if ((entries_[indices_[idx]].hash == hash) && (values_equal(entries_[indices_[idx]].key, key))){
                    return true;
                }
            }
            idx = (idx + 1) & mask;
        }
    }

    bool equals(const Object* other) const override {
        if (this == other) {
            return true;
        }
        if (other == nullptr || other->type != ObjectType::Dict) {
            return false;
        }
        const auto* rhs = static_cast<const DictObject*>(other);
        if (size_ != rhs->size_) {
            return false;
        }
        if (size_ == 0) {
            return true;
        }
        std::size_t rhs_mask = rhs->table_cap_ - 1;
        for (std::size_t i = 0; i < n_entries_; ++i) {
            if (!entries_[i].alive) {
                continue;
            }
            const DictEntry& entry = entries_[i];
            std::size_t idx = entry.hash & rhs_mask;
            while (true) {
                std::int32_t slot = rhs->indices_[idx];
                if (slot == kEmpty) {
                    return false;
                }
                if (slot != kDummy) {
                    const DictEntry& rhs_entry = rhs->entries_[slot];
                    if (rhs_entry.hash == entry.hash && values_equal(rhs_entry.key, entry.key)) {
                        if (!values_equal(rhs_entry.value, entry.value)) {
                            return false;
                        }
                        break;
                    }
                }
                idx = (idx + 1) & rhs_mask;
            }
        }
        return true;
    }

    IterObject* make_iter() override;
};

class DictIter : public IterObject {
private:
    DictObject* dict_;
    std::size_t idx_ = 0;

public:
    explicit DictIter(DictObject* dict) : IterObject(), dict_(dict) {}

    bool next(Value& out) override {
        while (idx_ < dict_->num_entries()) {
            const DictEntry& entry = dict_->entry_at(idx_++);
            if (entry.alive) {
                out = entry.key;
                return true;
            }
        }
        return false;
    }
};

inline IterObject* DictObject::make_iter() {
    return new DictIter(this);
}

} // namespace cppython
