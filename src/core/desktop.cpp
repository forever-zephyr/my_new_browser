#include "desktop.hpp"
#include <nlohmann/json.hpp>
#include <set>

namespace mb {
using json=nlohmann::json;
static void checkLabel(const string& s){
    if(s.empty()||s.size()>128||s.find_first_not_of(" ")==string::npos)
        throw Error("Invalid name");
    for(unsigned char c:s)if(c<32||c==127)throw Error("Invalid character in name");
}
string Desktop::dump()const{
    if(sites.size()>6||folders.size()>1000)throw Error("Too many desktop entries");
    json data={{"schema",1},{"sites",json::array()},{"showSites",showSites},{"plain",plain},
               {"bookmarkBar",bookmarkBar},{"folders",folders}};
    std::set<string> saved;
    for(auto& s:sites){
        checkLabel(s.name);
        if(!is_url(s.url)||!saved.insert(s.url).second)throw Error("Invalid or duplicate shortcut URL");
        data["sites"].push_back({{"name",s.name},{"url",s.url}});
    }
    for(auto& [url,name]:folders){
        if(!is_url(url))throw Error("Invalid bookmark URL");
        checkLabel(name);
    }
    auto text=data.dump();
    if(text.size()>config_limit)throw Error("Desktop settings too large");
    return text;
}
Desktop Desktop::parse(const string& input){
    if(input.size()>config_limit)throw Error("Desktop settings too large");
    try{
        auto data=json::parse(input,[](int depth,json::parse_event_t,json&){
            if(depth>4)throw Error("Desktop settings nesting limit");
            return true;
        });
        if(data.at("schema")!=1||!data.at("sites").is_array()||data.at("sites").size()>6||
           !data.at("folders").is_object()||data.at("folders").size()>1000)throw Error("Invalid desktop settings");
        Desktop result;
        result.showSites=data.at("showSites").get<bool>();
        result.plain=data.at("plain").get<bool>();
        result.bookmarkBar=data.at("bookmarkBar").get<bool>();
        result.folders=data.at("folders").get<std::map<string,string>>();
        for(auto& site:data.at("sites"))result.sites.push_back({site.at("name").get<string>(),site.at("url").get<string>()});
        result.dump();
        return result;
    }catch(const json::exception&){throw Error("Invalid desktop settings JSON");}
}
}
