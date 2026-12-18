#pragma once

#include <Arduino.h>
#include <cstring>

namespace handheld::storage {

template<class Store>
bool wipeTreeContents(Store& store, const char* path,
                      bool (*preserve)(const char*) = nullptr, unsigned depth = 0) {
    if (depth >= 16) return false;
    File dir = store.openDir(path);
    if (!dir || !dir.isDirectory()) return false;
    for (File entry = dir.openNextFile(); entry; entry = dir.openNextFile()) {
        const char* name = entry.name();
        if (preserve && preserve(name)) continue;
        char child[256];
        const int length = snprintf(child, sizeof(child), "%s%s%s", path,
                                   strcmp(path, "/") ? "/" : "", name);
        const bool directory = entry.isDirectory();
        entry.close();
        if (length < 0 || length >= int(sizeof(child))) return false;
        if (directory) {
            if (!wipeTreeContents(store, child, nullptr, depth + 1) ||
                !store.removeDir(child)) return false;
        } else if (!store.remove(child)) return false;
        yield();
    }
    return true;
}

}
