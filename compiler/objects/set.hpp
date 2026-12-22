#pragma once

#include "builtins.hpp"
#include "iterobject.hpp"
#include "object.hpp"
#include "value.hpp"

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>
#include <iostream>

namespace cppython {

class SetIter;

enum class SetSlotState : std::uint8_t {
    Empty,
    Occupied,
    Tombstone,
};

struct SetEntry {
    SetSlotState state = SetSlotState::Empty;
    std::uint64_t hash = 0;
    Value key;
};

class SetObject : public Object {
private:
    SetEntry* entries_ = nullptr;
    std::size_t size_ = 0;     // number of Occupied slots
    std::size_t filled_ = 0;   // number of Occupied + Tombstone slots
    std::size_t capacity_ = 0; // power of two (0 when empty)

    void rehash(std::size_t new_cap) {
        new_cap = (new_cap < 8) ? 8 : std::bit_ceil(new_cap);
        void* raw = malloc(new_cap * sizeof(SetEntry));
        if (raw == nullptr) {
            throw std::bad_alloc();
        }
        SetEntry* new_entries = static_cast<SetEntry*>(raw);
        for (std::size_t i = 0; i < new_cap; ++i){
            new_entries[i].state = SetSlotState::Empty;
        }
        for (std::size_t i = 0; i < capacity_; ++i){
            if (new_entries[i].state == SetSlotState::Occupied){
                std::size_t idx = entries_[i].hash & (new_cap - 1);
                while (new_entries[idx].state == SetSlotState::Occupied) {
                    idx = (idx + 1) & (new_cap - 1);
                }
                new_entries[idx] = entries_[i];
            }
        }
        std::free(entries_);
        filled_ = size_;
        entries_ = new_entries;
        capacity_ = new_cap;
    }

public:
    SetObject() : Object(ObjectType::Set) {}

    explicit SetObject(std::size_t initial_cap) : Object(ObjectType::Set) {
        if (initial_cap > 0) {
            rehash(initial_cap);
        }
    }

    ~SetObject() override {
        std::free(entries_);
    }

    SetObject(const SetObject&) = delete;
    SetObject& operator=(const SetObject&) = delete;

    std::size_t capacity() const {
        return capacity_;
    }

    const SetEntry& entry_at(std::size_t idx) const {
        return entries_[idx];
    }

    void add(const Value& key) {
        if((capacity_ == 0) || (((filled_ + 1) * 3) > (capacity_ * 2))){
            rehash(size_ * 2);
        }
        std::size_t hash = hash_value(key);
        std::size_t mask = capacity_ - 1;
        std::size_t idx = hash & mask;
        std::size_t tombstone_hash = capacity_;
        while( true ){
            switch(entries_[idx].state){
                case SetSlotState::Empty: {
                    idx = (tombstone_hash < capacity_) ? tombstone_hash : idx;
                    entries_[idx].key = key;
                    entries_[idx].state = SetSlotState::Occupied;
                    entries_[idx].hash = hash;
                    size_++;
                    filled_ += (tombstone_hash < capacity_) ? 0 : 1;
                    return;
                }
                case SetSlotState::Tombstone: {
                    if (tombstone_hash < capacity_){
                        tombstone_hash = idx;
                    }
                    break;
                }   
                case SetSlotState::Occupied: {
                    if ((entries_[idx].hash == hash) && (values_equal(entries_[idx].key, key)) ){
                        return;
                    }
                }
            }
            idx = (idx + 1) & mask;
        }
    }

    bool discard(const Value& key) {
        if ( capacity_ == 0 ) {
            return false;
        }
        std::size_t hash = hash_value(key);
        std::size_t mask = capacity_ - 1;
        std::size_t idx = hash & mask;
        while( true ){
            switch(entries_[idx].state){
                case SetSlotState::Empty: {
                    return false;
                }
                case SetSlotState::Tombstone: {
                    break;
                }   
                case SetSlotState::Occupied: {
                    if ((entries_[idx].hash == hash) && (values_equal(entries_[idx].key, key)) ){
                        entries_[idx].state = SetSlotState::Tombstone;
                        size_ --;
                        return true;
                    }
                }
            }
            idx = (idx + 1) & mask;
        }
    }

    void remove(const Value& key) {
        if(!discard(key)){
            throw std::runtime_error("KeyError! Set does not contain key");
        }
    }

    // --- Object overrides ---

    std::size_t len() const override {
        return size_;
    }

    bool is_truthy() const override {
        return size_ != 0;
    }

    bool contains(const Value& key) const override {
        if ( capacity_ == 0 ) {
            return false;
        }
        std::size_t hash = hash_value(key);
        std::size_t mask = capacity_ - 1;
        std::size_t idx = hash & mask;
        while( true ){
            switch(entries_[idx].state){
                case SetSlotState::Empty: {
                    return false;
                }
                case SetSlotState::Tombstone: {
                    break;
                }   
                case SetSlotState::Occupied: {
                    if ((entries_[idx].hash == hash) && (values_equal(entries_[idx].key, key)) ){
                        return true;
                    }
                }
            }
            idx = (idx + 1) & mask;
        }
    }

    bool equals(const Object* other) const override {
        if (this == other) {
            return true;
        }
        if (other == nullptr || other->type != ObjectType::Set) {
            return false;
        }
        const auto* rhs = static_cast<const SetObject*>(other);
        if (size_ != rhs->size_) {
            return false;
        }
        for (std::size_t i = 0; i < capacity_; ++i) {
            if (entries_[i].state == SetSlotState::Occupied) {
                if (!rhs->contains(entries_[i].key)) {
                    return false;
                }
            }
        }
        return true;
    }

    Value get_attr(const std::string& name) override {
        if (name == "add") {
            return Value::from_obj(new BuiltinObject(
                "set.add",
                [this](const std::vector<Value>& args) -> Value {
                    if (args.size() != 1) {
                        throw std::runtime_error("TypeError: set.add() takes exactly one argument");
                    }
                    this->add(args[0]);
                    return Value::none();
                }
            ));
        }
        if (name == "remove") {
            return Value::from_obj(new BuiltinObject(
                "set.remove",
                [this](const std::vector<Value>& args) -> Value {
                    if (args.size() != 1) {
                        throw std::runtime_error("TypeError: set.remove() takes exactly one argument");
                    }
                    this->remove(args[0]);
                    return Value::none();
                }
            ));
        }
        if (name == "discard") {
            return Value::from_obj(new BuiltinObject(
                "set.discard",
                [this](const std::vector<Value>& args) -> Value {
                    if (args.size() != 1) {
                        throw std::runtime_error("TypeError: set.discard() takes exactly one argument");
                    }
                    this->discard(args[0]);
                    return Value::none();
                }
            ));
        }
        throw std::runtime_error("AttributeError: 'set' object has no attribute '" + name + "'");
    }

    IterObject* make_iter() override;
};

class SetIter : public IterObject {
private:
    SetObject* set_;
    std::size_t idx_ = 0;

public:
    explicit SetIter(SetObject* set) : IterObject(), set_(set) {}

    bool next(Value& out) override {
        while (idx_ < set_->capacity()) {
            const SetEntry& entry = set_->entry_at(idx_++);
            if (entry.state == SetSlotState::Occupied) {
                out = entry.key;
                return true;
            }
        }
        return false;
    }
};

inline IterObject* SetObject::make_iter() {
    return new SetIter(this);
}

} // namespace cppython
