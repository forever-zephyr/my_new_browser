#pragma once
#include "win.hpp"

namespace mb::extensions {
// Captured at startup. Changing the approval list only affects the next launch.
struct Action {
    wstring title;
    string origin, url;
    fs::path icon;
    int width{},height{};
    std::vector<unsigned char> pixels;
    void decode();
    bool paint(HDC dc,int x,int y,int size,COLORREF background) const;
};
Action parseAction(const fs::path& directory,const string& approved,const wstring& name);
}
