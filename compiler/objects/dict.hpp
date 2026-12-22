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
        // TODO:
        // 1. new_table_cap = (min_cap < 8) ? 8 : std::bit_ceil(min_cap);
        //    new_entries_cap = (new_table_cap * 2) / 3;
        // 2. Allocate new_indices (std::int32_t[new_table_cap], filled with kEmpty)
        //    and new_entries (DictEntry[new_entries_cap]) with std::malloc + nullptr checks.
        // 3. Walk old entries_[0..n_entries_): for each entry with alive == true,
        //    append it to new_entries[new_n] (preserving insertion order), then
        //    linear-probe new_indices from entry.hash & (new_table_cap - 1) for kEmpty
        //    and store static_cast<std::int32_t>(new_n). Increment new_n.
        // 4. std::free(indices_) and std::free(entries_); update all fields
        //    (n_entries_ = new_n, size_ = new_n).
        (void)min_cap;
        throw std::runtime_error("TODO: DictObject::rehash");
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
        // TODO:
        // 1. If table_cap_ == 0, throw KeyError.
        // 2. Compute h = hash_value(key), mask = table_cap_ - 1, idx = h & mask.
        // 3. Linear-probe indices_[idx]:
        //    - kEmpty: throw KeyError.
        //    - kDummy: continue probing.
        //    - >= 0: look up entries_[slot]; if hash matches && values_equal(entry.key, key),
        //      return entry.value.
        (void)key;
        throw std::runtime_error("TODO: DictObject::get_item");
    }

    void set_item(const Value& key, const Value& val) override {
        // TODO:
        // 1. Compute h = hash_value(key) before any rehash (in case key is unhashable).
        // 2. If table_cap_ == 0 or n_entries_ >= entries_cap_, rehash based on live size_
        //    (e.g. (size_ + 1) * 3 > table_cap_ ? table_cap_ * 2 : table_cap_) so pure
        //    insert/delete churn compacts holes without growing memory forever.
        // 3. Linear-probe indices_[idx] from h & (table_cap_ - 1), remembering the first kDummy:
        //    - >= 0: if entries_[slot].hash == h && values_equal(entries_[slot].key, key),
        //      overwrite entries_[slot].value = val and return.
        //    - kEmpty: append DictEntry{h, key, val, true} at entries_[n_entries_],
        //      store static_cast<std::int32_t>(n_entries_) into the remembered kDummy
        //      (if any) or this kEmpty slot, increment n_entries_ and size_.
        (void)key;
        (void)val;
        throw std::runtime_error("TODO: DictObject::set_item");
    }

    void del_item(const Value& key) override {
        // TODO:
        // 1. If table_cap_ == 0, throw KeyError.
        // 2. Compute h = hash_value(key) and linear-probe indices_ from h & (table_cap_ - 1):
        //    - kEmpty: throw KeyError.
        //    - kDummy: continue probing.
        //    - >= 0: if entries_[slot].hash == h && values_equal(entries_[slot].key, key),
        //      mark entries_[slot].alive = false, set indices_[idx] = kDummy,
        //      decrement size_ (keep n_entries_ unchanged), return.
        (void)key;
        throw std::runtime_error("TODO: DictObject::del_item");
    }

    bool contains(const Value& key) const override {
        // TODO:
        // Same lookup probe as get_item, returning true on match and false on kEmpty / empty table.
        (void)key;
        throw std::runtime_error("TODO: DictObject::contains");
    }

    bool equals(const Object* other) const override {
        // TODO:
        // 1. If this == other, return true.
        // 2. If other == nullptr || other->type != ObjectType::Dict, return false.
        // 3. Cast to const DictObject* rhs; if size_ != rhs->size_, return false.
        // 4. For each alive entry in entries_[0..n_entries_), check that rhs contains entry.key
        //    and values_equal(entry.value, rhs_value).
        (void)other;
        throw std::runtime_error("TODO: DictObject::equals");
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
