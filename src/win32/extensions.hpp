#pragma once
#include "win.hpp"

namespace mb::extensions {
// Records are local to this portable installation, outside the synced Config.
struct Entry {
    fs::path directory;
    wstring name;
    string approval;
    bool enabled=false;
};
class Manager {
    fs::path base, settings;
    std::vector<Entry> entries;
    wstring inspect(Entry& item) const;
    void persist(const std::vector<Entry>& next);
public:
    wstring startup(const fs::path& data);
    void menu(HWND owner, HWND anchor);
};
}
