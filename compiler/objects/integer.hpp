#include "object.hpp"

namespace cppython {

    class Integer : public Object {
    public:
        Integer(int64_t value) : value_(value) {}


    }

}