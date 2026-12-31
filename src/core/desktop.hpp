#pragma once
#include "browser.hpp"
#include <map>
namespace mb {
// Desktop-only preferences. Do not change the portable WebDAV schema.
struct Shortcut {string name,url;};
struct Desktop {
    std::vector<Shortcut> sites;
    bool showSites=true,plain=false,bookmarkBar=false;
    std::map<string,string> folders;
    string dump() const;
    static Desktop parse(const string& input);
};
}
