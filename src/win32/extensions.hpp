#pragma once
#include "action.hpp"

namespace mb::extensions {
// Records are local to this portable installation, outside the synced Config.
struct Entry {
    fs::path directory;
    wstring name;
    string approval;
    bool enabled=false,loaded=false;
    bool changed=false;
    bool unavailable=false;
    bool pinned=true;
    int actionIndex=-1;
};
class Manager {
    fs::path base, settings;
    std::vector<Entry> entries;
    wstring inspect(Entry& item) const;
    bool pending=false,allowOptions=false;
    Action selectedOptions;
    Action optionsFor(const Entry& entry) const;
    wstring details(Entry& item) const;
    void refresh(HWND dialog,int selection) const;
    void describe(HWND dialog) const;
    void action(HWND dialog,int command);
    static INT_PTR CALLBACK dialogProc(HWND,UINT,WPARAM,LPARAM);
    void persist(const std::vector<Entry>& next,bool restart=true);
public:
    std::vector<Action> actions;
    wstring startup(const fs::path& data);
    Action show(HWND owner,bool ordinary);
};
}
