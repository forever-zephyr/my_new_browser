#pragma once
#include "browser.hpp"
#include <map>
#include <set>
namespace mb {
// Desktop-only preferences. Do not change the portable WebDAV schema.
string siteOf(const string& url);
struct Shortcut {string name,url;};
struct Desktop {
    std::vector<Shortcut> sites;
    bool showSites=true,plain=false,bookmarkBar=false,lazyBackground=false,reuseSiteProcesses=false;
    int sleepMinutes=0;
    std::map<string,string> folders,titles;
    void pruneBookmarks(const std::vector<string>& urls);
    std::set<string> protectedSites;
    string dump() const;
    static Desktop parse(const string& input);
};
}
