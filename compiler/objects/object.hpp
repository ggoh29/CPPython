#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>

namespace cppython {

enum class ObjectType : std::uint8_t  {
    Env,
    Function,
    Builtin,
    Range,
    Iterator, 
    List,
    Set,
    Object,
};
class IterObject;

class Object {
    public:
        ObjectType type; 
        explicit Object(ObjectType ot) : type(ot) {}
        virtual ~Object() = default;
        virtual IterObject* make_iter() {throw std::runtime_error("TypeError: object is not iterable");};
};

} // namespace cppython
