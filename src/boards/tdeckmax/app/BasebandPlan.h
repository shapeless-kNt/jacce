#pragma once
#include "modem/BasebandUsb.h"
#include <strings.h>

namespace jacce::fw::baseband::ota {
using modem::package::View;
constexpr size_t maxManifest = 768;
constexpr View localSource = "LOCAL";

// Strict ASCII, DNS name on the standard HTTPS port, an explicit path,
// no userinfo, fragment or control characters. No URL rewriting.
inline bool validUrl(View url) {
    if (url.size() > 512 || url.substr(0,8) != "https://") return false;
    url.remove_prefix(8);
    const auto slash = url.find('/');
    if (!slash || slash > 253 || slash+1 == url.size() || url[slash+1] == '/') return false;
    auto host = url.substr(0,slash);
    if (host.find('.') == View::npos || host.back() == '.') return false;
    while (!host.empty()) {
        const auto dot = host.find('.');
        const auto label = host.substr(0,dot);
        if (label.empty() || label.size()>63 || label.front()=='-' || label.back()=='-' ||
            label.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-")
            != View::npos) return false;
        if (dot == View::npos) break;
        host.remove_prefix(dot+1);
    }
    for (char c : url.substr(slash)) if (c < '!' || c > '~' || c == '\\' || c == '#') return false;
    return true;
}

inline bool manifest(View text, View active, modem::package::Upload& upload, std::string& url) {
    const bool extended = text.substr(0,7)=="LFOTA2 ";
    if (text.size()>maxManifest || (!extended && text.substr(0,7)!="LFOTA1 ")) return false;
    text.remove_prefix(7);
    const auto newline = text.find('\n');
    if (newline == View::npos) return false;
    auto fields = text.substr(0,newline);
    if (!fields.empty() && fields.back()=='\r') fields.remove_suffix(1);
    text.remove_prefix(newline+1);
    if (!text.empty() && text.back()=='\n') {
        text.remove_suffix(1);
        if (!text.empty() && text.back()=='\r') text.remove_suffix(1);
    }
    if (extended && fields.substr(0,6)=="BEGIN ") return false;
    if ((text!=localSource && !validUrl(text)) ||
        !upload.begin((extended ? "JACCE7 " : "JACCE7 BEGIN ")+std::string(fields),active)) return false;
    url.assign(text.data(),text.size());
    return true;
}

struct Headers {
    size_t size = 0;
    bool bad = false;
    void add(const char* key, const char* value) {
        if (!key || !value) { bad = true; return; }
        if (!strcasecmp(key,"Content-Length")) {
            if (size) bad = true;
            size = modem::package::decimal(value);
            if (!size) bad = true;
        } else if (!strcasecmp(key,"Content-Range") || !strcasecmp(key,"Transfer-Encoding") ||
                   (!strcasecmp(key,"Content-Encoding") && strcasecmp(value,"identity"))) bad = true;
    }
    bool accept(int status, int64_t length, size_t expected) const {
        return !bad && status == 200 && size == expected && length == int64_t(expected);
    }
};
} // namespace jacce::fw::baseband::ota
