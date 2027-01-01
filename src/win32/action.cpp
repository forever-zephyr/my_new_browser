#include "action.hpp"
#include "include/cef_image.h"
#include <bcrypt.h>
#include <wincrypt.h>
#include <nlohmann/json.hpp>
#include <algorithm>

namespace mb::extensions {
using json=nlohmann::json;

static string extensionId(const fs::path& folder,const json& doc){
    auto path=folder.native();
    if(path.size()>=2 && path[1]==L':' && path[0]>=L'a' && path[0]<=L'z')path[0]-=32;
    PUCHAR input=reinterpret_cast<PUCHAR>(path.data());
    DWORD size=DWORD(path.size()*sizeof(wchar_t));
    std::vector<BYTE> key;
    if(doc.contains("key")){
        auto encoded=doc.at("key").get<string>();
        key.resize(encoded.size());
        size=DWORD(key.size());
        if(!size || !CryptStringToBinaryA(encoded.c_str(),size,CRYPT_STRING_BASE64,key.data(),&size,nullptr,nullptr)
           || !size)throw Error("Invalid extension key");
        input=key.data();
    }
    BYTE digest[32]{};
    BCRYPT_ALG_HANDLE provider{};
    if(BCryptOpenAlgorithmProvider(&provider,BCRYPT_SHA256_ALGORITHM,nullptr,0)<0)
        throw Error("Cannot open SHA-256");
    auto result=BCryptHash(provider,nullptr,0,input,size,digest,sizeof(digest));
    BCryptCloseAlgorithmProvider(provider,0);
    if(result<0)throw Error("Cannot compute extension id");
    string id;
    for(int i=0;i<16;++i){
        id+=char('a'+(digest[i]>>4));
        id+=char('a'+(digest[i]&15));
    }
    return id;
}

static fs::path resource(const fs::path& dir,const string& relative){
    if(relative.empty() || relative.find_first_of(":\\")!=string::npos || relative.find('\0')!=string::npos)
        return {};
    fs::path name(wide(relative));
    if(name.has_root_path())return {};
    fs::path file=dir;
    for(auto& part:name){
        if(part==L"..")return {};
        file/=part;
        auto attributes=GetFileAttributesW(file.c_str());
        if(attributes==INVALID_FILE_ATTRIBUTES || (attributes&FILE_ATTRIBUTE_REPARSE_POINT))return {};
    }
    return fs::is_regular_file(file)?file:fs::path{};
}

Action parseOptions(const fs::path& directory,const string& approved,const wstring& name){
    auto doc=json::parse(approved);
    string path;
    if(doc.contains("options_ui")){
        const auto& ui=doc.at("options_ui");
        if(!ui.is_object()||!ui.contains("page")||!ui["page"].is_string())return {};
        path=ui.at("page").get<string>();
    }else if(doc.contains("options_page")&&doc["options_page"].is_string())
        path=doc.at("options_page").get<string>();
    if(path.empty())return {};
    if(path.front()=='/')path.erase(0,1);
    if(resource(directory,path.substr(0,path.find_first_of("?#"))).empty())return {};
    Action page;
    page.title=L"扩展选项 · "+name;
    page.origin="chrome-extension://"+extensionId(directory,doc)+"/";
    page.url=page.origin+path;
    return page;
}

Action parseAction(const fs::path& directory,const string& approved,const wstring& name){
    auto doc=json::parse(approved);
    if(!doc.contains("action") || !doc.at("action").is_object())return {};
    const auto& action=doc.at("action");
    Action info;
    info.title=wide(action.value("default_title",string{}));
    if(info.title.empty() || info.title.starts_with(L"__MSG_"))info.title=name;
    info.origin="chrome-extension://"+extensionId(directory,doc)+"/";
    auto popup=action.value("default_popup",string{});
    if(!popup.empty() && popup[0]=='/')popup.erase(0,1);
    if(!resource(directory,popup.substr(0,popup.find_first_of("?#"))).empty())info.url=info.origin+popup;
    auto icon=action.value("default_icon",doc.value("icons",json{}));
    if(icon.is_string())info.icon=resource(directory,icon.get<string>());
    if(icon.is_object()){
        int best=INT_MAX;
        for(auto& [key,value]:icon.items()){
            if(!value.is_string()||key.empty()||key.size()>4||key.find_first_not_of("0123456789")!=string::npos)continue;
            int delta=std::abs(std::stoi(key)-32);
            auto file=resource(directory,value.get<string>());
            if(!file.empty() && delta<best){best=delta;info.icon=file;}
        }
    }
    return info;
}

void Action::decode()try{
    if(icon.empty())return;
    auto bytes=read(icon);
    if(bytes.size()<24 || bytes.compare(0,8,"\x89PNG\r\n\x1a\n",8)!=0)return;
    auto dimension=[&](size_t i){
        auto p=reinterpret_cast<const unsigned char*>(bytes.data()+i);
        return !p[0]&&!p[1] && (p[2]*256+p[3])<=512;
    };
    if(!dimension(16)||!dimension(20))return;
    auto image=CefImage::CreateImage();
    if(!image || !image->AddPNG(1,bytes.data(),bytes.size()))return;
    decodeImage(image.get());
}catch(const std::exception&){pixels.clear();}

void Bitmap::decodeImage(CefImage* image)try{
    pixels.clear();
    if(!image)return;
    auto bitmap=image->GetAsBitmap(1,CEF_COLOR_TYPE_BGRA_8888,CEF_ALPHA_TYPE_PREMULTIPLIED,width,height);
    if(!bitmap || width<1 || height<1 || width>512 || height>512 || bitmap->GetSize()!=size_t(width*height*4))return;
    pixels.resize(bitmap->GetSize());
    if(bitmap->GetData(pixels.data(),pixels.size(),0)!=pixels.size())pixels.clear();
}catch(const std::exception&){pixels.clear();}

bool Bitmap::paint(HDC dc,int x,int y,int size,COLORREF background) const{
    if(pixels.empty())return false;
    auto copy=pixels;
    const int bg[]={GetBValue(background),GetGValue(background),GetRValue(background)};
    for(size_t i=0;i<copy.size();i+=4){
        for(int k=0;k<3;++k)copy[i+k]+=BYTE(bg[k]*(255-copy[i+3])/255);
    }
    BITMAPINFO bmi{};
    auto& header=bmi.bmiHeader;
    header.biSize=sizeof(header);header.biWidth=width;header.biHeight=-height;
    header.biPlanes=1;header.biBitCount=32;header.biCompression=BI_RGB;
    int state=SaveDC(dc);
    SetStretchBltMode(dc,HALFTONE);SetBrushOrgEx(dc,0,0,nullptr);
    int result=StretchDIBits(dc,x,y,size,size,0,0,width,height,copy.data(),&bmi,DIB_RGB_COLORS,SRCCOPY);
    RestoreDC(dc,state);
    return result!=GDI_ERROR && result!=0;
}
}
