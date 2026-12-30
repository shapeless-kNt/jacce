#pragma once
#include <cstddef>
namespace handheld {
// A sender exhausts the first radio payload before opening a second
// frame. A short orphan must not occupy the receiver or block TX.
enum class Fragment { First, Last, Ignore };
constexpr Fragment fragment(bool pending, bool sameSequence, bool reconfiguring,
                            size_t bytes, size_t capacity) {
    if (!bytes || bytes > capacity) return Fragment::Ignore;
    if (pending && sameSequence) return Fragment::Last;
    return !reconfiguring && bytes == capacity ? Fragment::First : Fragment::Ignore;
}
}
