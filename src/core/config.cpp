#include "browser.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cctype>
#include <set>
#include <sstream>
using json = nlohmann::json;
namespace mb {
const char* version() { return MB_VERSION; }
bool is_url(const string& s) {
    if (s.size() > 8192 || std::any_of(s.begin(), s.end(), [](unsigned char c) {
            return c <= 32 || c == 127 || c == '\\';
        })) return false;
    size_t p = s.rfind("https://",0)==0 ? 8 : s.rfind("http://",0)==0 ? 7 : 0;
    if (!p) return false;
    auto host = s.substr(p,s.find_first_of("/?#",p)-p);
    return !host.empty() && host.find('@')==string::npos && host.front()!=':';
}
string address(string s) {
    if (is_url(s)) return s;
    if (s.empty() || s.find("://")!=string::npos) throw Error("Invalid address");
    auto host=s.substr(0,s.find_first_of("/?#"));
    auto local=host;
    std::transform(local.begin(),local.end(),local.begin(),[](unsigned char c){return char(std::tolower(c));});
    bool loopback=local=="localhost"||local.starts_with("localhost:")||local=="[::1]"||local.starts_with("[::1]:")
                  ||local=="127.0.0.1"||local.starts_with("127.0.0.1:");
    if(loopback&&is_url("http://"+s))return "http://"+s;
    if(host.starts_with("[")&&host.find(']')!=string::npos&&is_url("https://"+s))return "https://"+s;
    if (s.find(' ')==string::npos && s.find('.')!=string::npos && is_url("https://"+s))
        return "https://"+s;
    string out="https://duckduckgo.com/?q=";
    constexpr char hex[]="0123456789ABCDEF";
    for (unsigned char c:s) {
        if (std::isalnum(c)) out+=char(c);
        else {out+='%';out+=hex[c>>4];out+=hex[c&15];}
    }
    if (!is_url(out)) throw Error("Search too long");
    return out;
}
bool Config::toggle(const string& url) {
    if (!is_url(url)) throw Error("Only HTTP(S) bookmarks are supported");
    auto it=std::find(bookmarks.begin(),bookmarks.end(),url);
    if(it!=bookmarks.end()){ bookmarks.erase(it);return false; }
    if(bookmarks.size()>=1000) throw Error("Bookmark limit reached");
    bookmarks.push_back(url);return true;
}
string Config::dump() const {
    string s=json{{"schema",1},{"home",home},{"bookmarks",bookmarks},
                  {"zoom",zoom},{"javascript",javascript}}.dump(2)+"\n";
    if(s.size()>config_limit) throw Error("Config too large");
    return s;
}
Config Config::parse(const string& s) {
    if(s.size()>config_limit) throw Error("Config too large");
    try {
        auto j=json::parse(s,[](int depth,json::parse_event_t,json&){
            if(depth>4) throw Error("Config too deep");
            return true;
        });
        if(!j.is_object() || j.size()!=5 || !j.at("schema").is_number_integer() || j.at("schema")!=1 ||
           !j.at("zoom").is_number_integer() || j.at("zoom")<50 || j.at("zoom")>200 ||
           !j.at("bookmarks").is_array() || j.at("bookmarks").size()>1000)
            throw Error("Invalid settings");
        Config c{j.at("home").get<string>(),j.at("bookmarks").get<std::vector<string>>(),
                 j.at("zoom").get<int>(), j.at("javascript").get<bool>()};
        if(!is_url(c.home)) throw Error("Invalid homepage");
        std::set<string> seen;
        for(auto& b:c.bookmarks)
            if(!is_url(b)||!seen.insert(b).second) throw Error("Invalid bookmark");
        c.dump();
        return c;
    } catch(const json::exception&) { throw Error("Invalid configuration JSON"); }
}
Decision decide(const string& mode,const string& local,const string& remote,const string& base) {
    if(mode!="sync" && mode!="push" && mode!="pull") throw Error("Unknown sync mode");
    string a=Config::parse(local).dump();
    string b=remote.empty() ? "" : Config::parse(remote).dump();
    if(a==b) return {"same",a};
    if(mode=="pull" || (mode=="sync" && base==a && !b.empty())) {
        if(b.empty()) throw Error("No remote settings");
        return {"pull",b};
    }
    if(mode=="push" || base==b) return {"push",a};
    throw Error("Settings conflict. Choose pull or push explicitly.");
}
}
