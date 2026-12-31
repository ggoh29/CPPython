#pragma once

#include "env.hpp"
#include "function.hpp"
#include "hash.hpp"
#include "object.hpp"
#include "value.hpp"

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace cppython {

class ClassObject;
class InstanceObject;

inline std::vector<ClassObject*> compute_mro(ClassObject* cls, const std::vector<ClassObject*>& bases);

// Bumped whenever a class attribute is mutated to invalidate cached method/class-attr lookups.
inline std::uint64_t g_class_version = 1;

struct Shape {
    std::unordered_map<std::string, std::uint32_t> attr_slots;
    std::unordered_map<std::string, Shape*> transitions;
    std::uint32_t num_slots = 0;

    bool lookup_slot(const std::string& name, std::uint32_t& out_slot) const {
        auto it =  this->attr_slots.find(name);
        if (it != this->attr_slots.end()){
            out_slot = it->second;
            return true;
        }
        return false;
    }

    Shape* transition_add(const std::string& name, std::uint32_t& out_slot) {
        auto it =  this->transitions.find(name);
        if (it != this->transitions.end()){
            out_slot = it->second->attr_slots[name];
            return it->second;
        }
        Shape* s = new Shape();
        s->attr_slots = this->attr_slots;
        s->attr_slots[name] = this->num_slots;
        s->num_slots = this->num_slots + 1;
        out_slot = this->num_slots;
        this->transitions[name] = s;
        return s;
    }
};


class BoundMethodObject : public Object {
public:
    InstanceObject* self;
    FunctionObject* fn;

    BoundMethodObject(InstanceObject* self_inst, FunctionObject* fn_obj)
        : Object(ObjectType::BoundMethod), self(self_inst), fn(fn_obj) {}
};


class ClassObject : public Object {
public:
    std::string name;
    std::vector<ClassObject*> bases;
    std::vector<ClassObject*> mro;
    Env* attrs;
    Shape* root_shape;

    ClassObject(std::string class_name, std::vector<ClassObject*> base_classes, Env* namespace_env)
        : Object(ObjectType::Class),
          name(std::move(class_name)),
          bases(std::move(base_classes)),
          attrs(namespace_env),
          root_shape(new Shape()) {
        mro = compute_mro(this, bases);
    }

    std::uint64_t hash() const override {
        return splitmix64(static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(this)));
    }

    bool lookup_attr(const std::string& attr_name, Value& out) const {
        for(const auto& cls : this->mro){
            auto it = cls->attrs->vars.find(attr_name);
            if(it != cls->attrs->vars.end()){
                out = it->second;
                return true;
            }
        }
        return false;
    }

    Value get_attr(const std::string& attr_name) override {
        Value v;
        bool found = lookup_attr(attr_name, v);
        if (!found) {
            throw std::runtime_error("AttributeError: class '" + name + "' has no attribute '" + attr_name + "'");
        }
        return v;
    }

    void set_attr(const std::string& attr_name, const Value& val) override {
        this->attrs->vars[attr_name] = val;
        ++g_class_version;
    }
};

class InstanceObject : public Object {
public:
    ClassObject* klass;
    Shape* shape;
    std::vector<Value> slots;

    explicit InstanceObject(ClassObject* cls)
        : Object(ObjectType::Instance), klass(cls), shape(cls->root_shape) {}

    std::uint64_t hash() const override {
        return splitmix64(static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(this)));
    }

    Value get_attr(const std::string& attr_name) override {
        std::uint32_t slot;
        bool found = this->shape->lookup_slot(attr_name, slot);
        if (found){
            return slots[slot];
        }
        Value out;
        found = this->klass->lookup_attr(attr_name, out);
        if (!found){
            throw std::runtime_error("Attribute Error");
        }
        if(out.is_obj() && out.as_obj()->type == ObjectType::Function){
            FunctionObject* fn_obj = static_cast<FunctionObject*>(out.as_obj());
            BoundMethodObject* b =  new BoundMethodObject(this, fn_obj);
            return Value::from_obj(b);
        }
        return out;
    }

    void set_attr(const std::string& attr_name, const Value& val) override {
        std::uint32_t slot;
        bool found = this->shape->lookup_slot(attr_name, slot);
        if (found){
            this->slots[slot] = val;
        } else {
            Shape* s = this->shape->transition_add(attr_name, slot);
            this->shape = s;
            this->slots.push_back(val);
        }
    }
};

inline std::vector<ClassObject*> compute_mro(
    ClassObject* cls,
    const std::vector<ClassObject*>& bases
) {
    std::vector<std::vector<ClassObject*>> seqs;
    std::vector<ClassObject*> result{cls};
    for (ClassObject* obj : bases) {
        seqs.push_back(obj->mro);
    }
    seqs.push_back(bases);

    while (true) {
        std::erase_if(seqs, [](const auto& s) { return s.empty(); });
        if (seqs.empty()) {
            return result;
        }

        ClassObject* candidate = nullptr;
        for (const auto& seq : seqs) {
            ClassObject* head = seq[0];
            bool in_tail = false;
            for (const auto& other : seqs) {
                if (std::find(other.begin() + 1, other.end(), head) != other.end()) {
                    in_tail = true;
                    break;
                }
            }
            if (!in_tail) {
                candidate = head;
                break;
            }
        }

        if (candidate == nullptr) {
            throw std::runtime_error("TypeError: Cannot create a consistent MRO");
        }
        result.push_back(candidate);
        for (auto& seq : seqs) {
            if (seq[0] == candidate) {
                seq.erase(seq.begin());
            }
        }
    }
}

} // namespace cppython
