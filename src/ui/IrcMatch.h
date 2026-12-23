#pragma once
#include <string>
#include <cstring>

namespace jacce::irc {
// Each nonempty alternative is NUL terminated. The implicit final NUL
// closes the list. Exact size checks preserve embedded NUL semantics.
[[gnu::noinline]] inline bool oneOf(const std::string& value,const char* words) {
    for (; *words; ) {
        const auto n=std::strlen(words);
        if (value.size()==n && std::memcmp(value.data(),words,n)==0) return true;
        words+=n+1;
    }
    return false;
}

// Shared construction for the recurring IRC wire and display fragments.
// Keep the original left-to-right std::string expressions, including binary
// fields with embedded NUL. The caller retains all input strings.
[[gnu::noinline]] inline std::string compose(const char* a, const std::string& b, const char* c) {
    return a + b + c;
}
[[gnu::noinline]] inline std::string compose(const char* a, const std::string& b, const char* c, const std::string& d) {
    return a + b + c + d;
}
[[gnu::noinline]] inline std::string compose(const char* a, const std::string& b, const char* c, const std::string& d, const char* e) {
    return a + b + c + d + e;
}
[[gnu::noinline]] inline std::string compose(const std::string& a, const char* b, const std::string& c) {
    return a + b + c;
}
[[gnu::noinline]] inline std::string compose(const std::string& a, const char* b, const std::string& c, const char* d) {
    return a + b + c + d;
}
}
