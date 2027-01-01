#pragma once
#include <windows.h>
#include "browser.hpp"
namespace mb {
using std::wstring;
void styleDialog(HWND dialog,int titleId,int primaryId);
INT_PTR dialogColors(HWND dialog,UINT message,WPARAM dc,LPARAM control);
inline wstring wide(const string& s){
    if(s.empty())return {};
    int n=MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),nullptr,0);
    wstring out(n,0);
    MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),out.data(),n);
    return out;
}
inline string utf8(const wstring& s){
    if(s.empty())return {};
    int n=WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),nullptr,0,nullptr,nullptr);
    string out(n,0);
    WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),out.data(),n,nullptr,nullptr);
    return out;
}
}
