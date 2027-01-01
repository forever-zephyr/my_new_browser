#pragma once
#include "win.hpp"

class CefImage;
namespace mb::extensions {
// Captured at startup. Changing the approval list only affects the next launch.
struct Bitmap {
    int width{},height{};
    std::vector<unsigned char> pixels;
    void decodeImage(CefImage*);
    bool paint(HDC dc,int x,int y,int size,COLORREF background) const;
};
struct Action : Bitmap {
    wstring title;
    string origin, url;
    fs::path icon;
    bool pinned=true,decoded=false;
    void decode();
};
Action parseOptions(const fs::path& directory,const string& approved,const wstring& name);
Action parseAction(const fs::path& directory,const string& approved,const wstring& name);
}
