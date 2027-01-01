#include <chrono>
#include <thread>
#include "browser.hpp"
#include <fstream>
#include <random>
#ifdef _WIN32
#include <windows.h>
#endif
namespace mb {
string readBounded(const fs::path& file, size_t limit) {
    std::ifstream f(file,std::ios::binary|std::ios::ate);
    if(!f)throw Error("Cannot open settings");
    auto size=f.tellg();
    if(size<0||size>static_cast<std::streamoff>(limit))
        throw Error("Unreadable or oversized settings");
    string s(static_cast<size_t>(size),'\0');
    f.seekg(0);
    if(!f.read(s.data(),static_cast<std::streamsize>(s.size()))||
       f.peek()!=std::char_traits<char>::eof()||f.bad())
        throw Error("Settings changed or could not be read");
    return s;
}
string read(const fs::path& file) { return readBounded(file,config_limit); }
void save(const fs::path& file,const string& s) {
    if(!file.parent_path().empty()) fs::create_directories(file.parent_path());
    auto tmp=file;
    tmp+=".tmp-"+std::to_string(std::random_device{}());
    try {
        std::ofstream f(tmp,std::ios::binary|std::ios::trunc);
        f.write(s.data(),s.size()); f.close();
        if(!f) throw Error("Cannot write settings");
#ifdef _WIN32
        if(!MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
            throw Error("Cannot replace settings");
#else
        fs::rename(tmp,file);
#endif
    } catch(...) {
        std::error_code ec;fs::remove(tmp,ec);throw;
    }
}
Config load(const fs::path& f) {return fs::exists(f)?Config::parse(read(f)):Config{};}

string sync(const fs::path& file,const string& mode,const string& url,const Credentials& auth) {
    if(!is_url(url)||url.rfind("https://",0)!=0||url.find_first_of("?#")!=string::npos)
        throw Error("Use an HTTPS WebDAV file URL without credentials, query or fragment");
    auto state=file;state+=".last-sync";
    auto local=load(file).dump();
    string base;
    if(fs::exists(state)){
        string data=readBounded(state,config_limit+8193);
        if(data.rfind(url+"\n",0)==0) base=data.substr(url.size()+1);
    }
    Request req{url,true,auth};
    auto r=transfer(req);
    if(r.code!=404 && r.code!=200) throw Error("WebDAV GET HTTP "+std::to_string(r.code));
    if(r.code==200 && r.body.empty()) throw Error("Empty WebDAV file");
    auto d=decide(mode,local,r.code==404?"":r.body,base);
    if(load(file).dump()!=local) throw Error("Local settings changed during sync");
    if(d.action=="push") {
        req.put=true; req.body=d.value;
        if(r.code==404) req.condition="If-None-Match: *";
        else {
            if(r.etag.rfind("W/",0)==0) {
                // Some servers initially return a weak ETag for a newly written file.
                std::this_thread::sleep_for(std::chrono::milliseconds(1200));
                auto fresh=transfer(Request{url,true,auth});
                if(fresh.code!=200 || fresh.body!=r.body) throw Error("Remote settings changed during sync");
                r.etag=fresh.etag;
            }
            if(r.etag.size()<2||r.etag.front()!='"'||r.etag.back()!='"'||
               r.etag.find_first_of("\r\n")!=string::npos) throw Error("Strong WebDAV ETag required for update");
            req.condition="If-Match: "+r.etag;
        }
        auto result=transfer(req);
        if(result.code!=200 && result.code!=201 && result.code!=204)
            throw Error("WebDAV PUT HTTP "+std::to_string(result.code));
    } else if(d.action=="pull") save(file,d.value);
    save(state,url+"\n"+d.value);
    return d.action;
}
}
