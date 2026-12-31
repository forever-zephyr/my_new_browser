#pragma once
#include "browser.hpp"

namespace mb {
// Local desktop activity. It is never included in Config exports or WebDAV.
struct Activity {
    std::vector<string> history,tabs;
    int selected=0;
    enum class Startup { Automatic, Local, Home } startup=Startup::Automatic;
    std::vector<int> pinned;
    bool restore=false,record=true;
    void visit(const string& url);
    string dump() const;
    static Activity parse(const string& source);
};
}
