// Dedicated Windows process. Never load a browser profile or a downloaded DLL.
#include "win.hpp"
#include <bcrypt.h>
#include <winhttp.h>
#include <nlohmann/json.hpp>
#include <array>
#include <charconv>
#include <fstream>
#include <map>
#include <set>
#include <algorithm>
#include <memory>
#include <random>
#include <source_location>

namespace mb::update {
using json=nlohmann::json;
constexpr auto repository="forever-zephyr/my_new_browser";
void require(bool ok,std::source_location site=std::source_location::current()){
    if(!ok)throw Error("Update verification failed at line "+std::to_string(site.line())+
                       ", Windows error "+std::to_string(GetLastError()));
}
using Version=std::array<int,3>;
Version semver(const string& s){
    require(s.starts_with("v")&&s.size()<=32);
    Version numbers{};
    auto p=s.data()+1,end=s.data()+s.size();
    for(size_t i=0;i<3;i++){
        auto [next,ec]=std::from_chars(p,end,numbers[i]);
        require(ec==std::errc{}&&numbers[i]>=0&&*p>='0'&&*p<='9'&&(next-p==1||*p!='0'));
        if(i==2)require(next==end);
        else{require(next!=end&&*next=='.');p=next+1;}
    }
    return numbers;
}
string sha(const fs::path& file){
    std::ifstream stream(file,std::ios::binary);
    require(bool(stream));
    BCRYPT_ALG_HANDLE provider{};
    require(BCryptOpenAlgorithmProvider(&provider,BCRYPT_SHA256_ALGORITHM,nullptr,0)>=0);
    struct Algorithm {
        BCRYPT_ALG_HANDLE handle;
        ~Algorithm(){BCryptCloseAlgorithmProvider(handle,0);}
    } algorithm{provider};
    BCRYPT_HASH_HANDLE hash{};
    require(BCryptCreateHash(provider,&hash,nullptr,0,nullptr,0,0)>=0);
    std::unique_ptr<void,decltype(&BCryptDestroyHash)> guard(hash,BCryptDestroyHash);
    std::array<unsigned char,65536> bytes{};
    while(stream.read(reinterpret_cast<char*>(bytes.data()),bytes.size())||stream.gcount())
        require(BCryptHashData(hash,bytes.data(),ULONG(stream.gcount()),0)>=0);
    require(stream.eof()&&BCryptFinishHash(hash,bytes.data(),32,0)>=0);
    string result;
    constexpr auto hex="0123456789abcdef";
    for(int i=0;i<32;i++){result+=hex[bytes[i]>>4];result+=hex[bytes[i]&15];}
    return result;
}
struct Asset {string path,digest;uint64_t size;};
Asset asset(const json& release,const string& flavor,const string& from){
    auto version=release.at("tag_name").get<string>();
    require(!release.at("draft").get<bool>()&&!release.at("prerelease").get<bool>()&&semver(version)>semver(from));
    string name="mybrowser-windows-"+flavor+"-x64";
    for(auto file:{name+"-from-"+from+".zip",name+".zip"}){
        for(auto& row:release.at("assets")){
            if(row.at("name")!=file)continue;
            string path="/"+string(repository)+"/releases/download/"+version+"/"+file;
            require(row.at("browser_download_url")=="https://github.com"+path);
            auto digest=row.at("digest").get<string>();
            auto size=row.at("size").get<uint64_t>();
            require(digest.starts_with("sha256:")&&digest.size()==71&&size&&size<=1024ull*1024*1024);
            return {path,digest.substr(7),size};
        }
    }
    throw Error("No matching update");
}
void download(const Asset& file,const fs::path& dest){
    using Handle=std::unique_ptr<void,decltype(&WinHttpCloseHandle)>;
    Handle session(WinHttpOpen(L"MyNewBrowser-Updater",WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,nullptr,nullptr,0),WinHttpCloseHandle);
    require(session&&WinHttpSetTimeouts(session.get(),10000,15000,15000,60000));
    Handle server(WinHttpConnect(session.get(),L"github.com",443,0),WinHttpCloseHandle);
    require(bool(server));
    Handle req(WinHttpOpenRequest(server.get(),L"GET",wide(file.path).c_str(),nullptr,nullptr,nullptr,WINHTTP_FLAG_SECURE),WinHttpCloseHandle);
    DWORD policy=WINHTTP_OPTION_REDIRECT_POLICY_DISALLOW_HTTPS_TO_HTTP;
    require(req&&WinHttpSetOption(req.get(),WINHTTP_OPTION_REDIRECT_POLICY,&policy,sizeof(policy)));
    require(WinHttpSendRequest(req.get(),nullptr,0,nullptr,0,0,0)&&WinHttpReceiveResponse(req.get(),nullptr));
    DWORD status=0,n=sizeof(status);
    require(WinHttpQueryHeaders(req.get(),WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&status,&n,nullptr)&&status==200);
    std::ofstream out(dest,std::ios::binary);
    char buf[65536];uint64_t total=0;
    for(;;){
        require(WinHttpReadData(req.get(),buf,sizeof(buf),&n));
        if(!n)break;
        total+=n;require(total<=file.size);
        out.write(buf,n);require(bool(out));
    }
    out.close();
    require(out.good()&&total==file.size&&sha(dest)==file.digest);
}
void unpack(const fs::path& stage){
    wchar_t system[MAX_PATH]{};
    require(GetSystemDirectoryW(system,MAX_PATH)>0);
    auto tar=fs::path(system)/L"tar.exe";
    wstring cmd=L"tar.exe -xf package.zip";
    STARTUPINFOW info{sizeof(info)};PROCESS_INFORMATION p{};
    require(CreateProcessW(tar.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,stage.c_str(),&info,&p));
    CloseHandle(p.hThread);
    DWORD code=1;
    if(WaitForSingleObject(p.hProcess,180000)==WAIT_OBJECT_0)GetExitCodeProcess(p.hProcess,&code);
    else TerminateProcess(p.hProcess,1);
    CloseHandle(p.hProcess);require(code==0);
}
using Files=std::map<string,string>;
Files files(const json& info,const string& flavor,const string& tag){
    require(info.at("repository")==repository&&info.at("target")==flavor&&info.at("version")==tag);
    auto list=info.at("sha256").get<Files>();
    require(list.contains("mybrowser.exe")&&list.contains("mb-update.exe")&&list.size()<4096);
    if(flavor=="cef"||flavor=="compact")require(list.contains("libcef.dll")&&list.contains("mybrowser.dll")&&list.contains("ENGINE.json"));
    if(flavor=="compact")require(list.contains("locales/en-US.pak")&&list.contains("locales/zh-CN.pak")&&
                                  list.contains("locales/zh-TW.pak"));
    std::set<string> unique;
    for(auto& [key,digest]:list){
        require(!key.empty()&&key.size()<240&&key.front()!='/'&&key.back()!='/'&&key.find("//")==string::npos&&
            key.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_./-+ ")==string::npos);
        string lower=key;
        for(auto& c:lower)if(c>='A'&&c<='Z')c+=32;
        require(unique.insert(lower).second&&lower!="buildinfo.json"&&lower!="data"&&!lower.starts_with("data/")&&lower.front()!='.');
        for(auto& part:fs::path(lower))require(!part.empty()&&part.native().back()!=L'.'&&part.native().back()!=L' ');
        require(digest.size()==64);
    }
    return list;
}
fs::path checked(fs::path base,const string& name){
    for(auto& part:fs::path(name)){
        base/=part;
        DWORD attr=GetFileAttributesW(base.c_str());
        if(attr!=INVALID_FILE_ATTRIBUTES)require(!(attr&FILE_ATTRIBUTE_REPARSE_POINT));
        else require(GetLastError()==ERROR_FILE_NOT_FOUND||GetLastError()==ERROR_PATH_NOT_FOUND);
    }
    return base;
}
// Verify all reused files before touching any installed file. The previous
// manifest and displaced originals remain in a separate recovery directory.
void apply(const fs::path& root,const fs::path& staged,const fs::path& backup,
           const string& flavor,const string& from,const string& to){
    require(semver(to)>semver(from));
    auto old=files(json::parse(read(checked(root,"BUILDINFO.json"))),flavor,from);
    auto next=files(json::parse(read(checked(staged,"BUILDINFO.json"))),flavor,to);
    std::vector<string> changes;
    for(auto& [name,digest]:old){
        require(sha(checked(root,name))==digest);
        if(!next.contains(name))changes.push_back(name);
    }
    for(auto& [name,digest]:next){
        if(old.contains(name)&&old.at(name)==digest)continue;
        if(!old.contains(name))require(!fs::exists(checked(root,name)));
        require(sha(checked(staged,name))==digest);
        changes.push_back(name);
    }
    changes.emplace_back("BUILDINFO.json");
    require(fs::create_directory(backup));
    struct Change {fs::path live,saved,source;bool moved=false,installed=false;};
    std::vector<Change> steps;
    for(auto& name:changes)steps.push_back({root/name,backup/name,staged/name});
    try{
        for(size_t i=0;i<steps.size();++i){
            auto& step=steps[i];
            auto& name=changes[i];
            if(old.contains(name)||name=="BUILDINFO.json"){
                fs::create_directories(step.saved.parent_path());
                fs::rename(step.live,step.saved);step.moved=true;
            }
            if(next.contains(name)||name=="BUILDINFO.json"){
                fs::create_directories(step.live.parent_path());
                fs::rename(step.source,step.live);step.installed=true;
            }
        }
    }catch(...){
        for(auto it=steps.rbegin();it!=steps.rend();++it){
            std::error_code ec;
            if(it->installed)fs::rename(it->live,it->source,ec);
            if(it->moved)fs::rename(it->saved,it->live,ec);
        }
        throw;
    }
}
}

namespace mb::update {
json latest(){
    string url="https://api.github.com/repos/"+string(repository)+"/releases/latest";
    auto result=transfer({url});
    require(result.code==200&&result.url==url);
    return json::parse(result.body);
}
void message(const wchar_t* text){
    MessageBoxW(nullptr,text,L"My Browser · 更新",MB_OK|MB_ICONINFORMATION|MB_SETFOREGROUND);
}
int run(const fs::path& root,DWORD pid,bool automatic){
    auto parent=OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    require(parent!=nullptr);
    std::unique_ptr<void,decltype(&CloseHandle)> handle(parent,CloseHandle);
    wchar_t name[32768]{};DWORD count=32768;
    require(QueryFullProcessImageNameW(parent,0,name,&count)&&fs::equivalent(name,root/L"mybrowser.exe"));
    auto config=root/L"data"/L"automatic-updates.txt";
    if(automatic)require(read(config)=="enabled");
    auto info=json::parse(read(root/L"BUILDINFO.json"));
    string from=info.at("version"),flavor=info.at("target");
    require((flavor=="cef"||flavor=="compact"||flavor=="static")&&from=="v"+string(version()));
    files(info,flavor,from);
    auto release=latest();
    string tag=release.at("tag_name");
    if(semver(tag)<=semver(from))return 10;
    auto selected=asset(release,flavor,from);
    if(!automatic){
        auto text=L"下载 "+wide(tag)+L"（"+std::to_wstring((selected.size+1023)/1024)+
            L" KiB）并在退出浏览器后安装？\n将保留 data 目录。";
        if(MessageBoxW(nullptr,text.c_str(),L"My Browser · 更新",MB_YESNO|MB_DEFBUTTON2|MB_SETFOREGROUND)!=IDYES)return 0;
    }
    auto suffix=std::to_wstring(std::random_device{}());
    auto temp=root/(L".mb-staging-"+suffix);
    auto backup=root/(L".mb-backup-"+wide(from)+L"-"+suffix);
    require(fs::create_directory(temp));
    struct Cleanup {
        fs::path dir;
        ~Cleanup(){std::error_code ec;fs::remove_all(dir,ec);}
    } cleanup{temp};
    auto archive=temp/L"package.zip";
    download(selected,archive);
    unpack(temp);
    auto stage=temp/("mybrowser-windows-"+flavor+"-x64");
    require(fs::is_directory(stage));
    if(!automatic)message(L"已下载并验证压缩包。请正常退出浏览器，更新完成后再启动。");
    require(WaitForSingleObject(parent,INFINITE)==WAIT_OBJECT_0);
    if(automatic&&read(config)!="enabled")return 0;
    try{apply(root,stage,backup,flavor,from,tag);}
    catch(const std::exception&){
        message(L"更新安装未完成。请检查目录权限、文件占用和备份目录，必要时下载完整包。");
        return 1;
    }
    message(L"更新已完成。可以重新启动浏览器了。");
    return 0;
}
}

#ifndef MB_UPDATE_TEST
int WINAPI wWinMain(HINSTANCE,HINSTANCE,PWSTR args,int){
    using namespace mb::update;
    std::wstring mode(args);
    bool automatic=mode.starts_with(L"auto ");
    if(!automatic&&!mode.starts_with(L"manual "))return 2;
    try{
        wchar_t path[32768]{};
        require(GetModuleFileNameW(nullptr,path,32768)>0);
        auto root=std::filesystem::path(path).parent_path();
        auto lock=root/L".mb-update.lock";
        HANDLE file=CreateFileW(lock.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,
            FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,nullptr);
        if(file==INVALID_HANDLE_VALUE)return 11;
        std::unique_ptr<void,decltype(&CloseHandle)> guard(file,CloseHandle);
        return run(root,std::stoul(mode.substr(mode.find(L' ')+1)),automatic);
    }catch(const std::exception&){
        return 1;
    }
}
#endif
