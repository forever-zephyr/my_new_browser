#include "desktop.hpp"
#include <nlohmann/json.hpp>
#include <set>

namespace mb {
using json=nlohmann::json;
string siteOf(const string& url){
    if(!is_url(url))return {};
    auto key=url.substr(0,url.find_first_of("/?#",url.find("://")+3));
    for(char& c:key)if(c>='A'&&c<='Z')c=char(c-'A'+'a');
    if((key.starts_with("http://")&&key.ends_with(":80"))||
       (key.starts_with("https://")&&key.ends_with(":443")))key.erase(key.rfind(':'));
    return key;
}
static void checkLabel(const string& s){
    if(s.empty()||s.size()>128||s.find_first_not_of(" ")==string::npos)
        throw Error("Invalid name");
    for(unsigned char c:s)if(c<32||c==127)throw Error("Invalid character in name");
}
void Desktop::pruneBookmarks(const std::vector<string>& urls){
    std::set<string> retained(urls.begin(),urls.end());
    auto stale=[&](const auto& pair){return !retained.contains(pair.first);};
    std::erase_if(folders,stale);
    std::erase_if(titles,stale);
}
string Desktop::dump()const{
    if(sites.size()>6||folders.size()>1000||titles.size()>1000)throw Error("Too many desktop entries");
    json data={{"schema",1},{"sites",json::array()},{"showSites",showSites},{"plain",plain},
               {"bookmarkBar",bookmarkBar},{"folders",folders}};
    std::set<string> saved;
    for(auto& s:sites){
        checkLabel(s.name);
        if(!is_url(s.url)||!saved.insert(s.url).second)throw Error("Invalid or duplicate shortcut URL");
        data["sites"].push_back({{"name",s.name},{"url",s.url}});
    }
    if(!titles.empty())data["titles"]=titles;
    for(auto labels:{&folders,&titles})for(auto& [url,name]:*labels){
        if(!is_url(url))throw Error("Invalid bookmark URL");
        checkLabel(name);
    }
    if(sleepMinutes){
        if(sleepMinutes!=1&&sleepMinutes!=10&&sleepMinutes!=30&&sleepMinutes!=60)
            throw Error("Invalid sleep interval");
        data["sleepMinutes"]=sleepMinutes;
    }
    if(reuseSiteProcesses)data["reuseSiteProcesses"]=true;
    if(lazyBackground)data["lazyBackground"]=true;
    if(protectedSites.size()>128)throw Error("Too many protected sites");
    for(const auto& key:protectedSites)
        if(key.empty()||siteOf(key)!=key)throw Error("Invalid protected site");
    if(!protectedSites.empty())data["protectedSites"]=protectedSites;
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
        result.reuseSiteProcesses=data.value("reuseSiteProcesses",false);
        result.lazyBackground=data.value("lazyBackground",false);
        if(data.contains("sleepMinutes")){
            const auto& interval=data.at("sleepMinutes");
            if(!interval.is_number_integer()||interval<0||interval>60)throw Error("Invalid sleep interval");
            result.sleepMinutes=interval.get<int>();
        }
        result.folders=data.at("folders").get<std::map<string,string>>();
        if(data.contains("titles")){
            if(!data.at("titles").is_object())throw Error("Invalid bookmark titles");
            result.titles=data.at("titles").get<std::map<string,string>>();
        }
        for(auto& site:data.at("sites"))result.sites.push_back({site.at("name").get<string>(),site.at("url").get<string>()});
        if(data.contains("protectedSites")){
            auto& keys=data.at("protectedSites");
            if(!keys.is_array()||keys.size()>128)throw Error("Invalid site list");
            result.protectedSites=keys.get<std::set<string>>();
        }
        result.dump();
        return result;
    }catch(const json::exception&){throw Error("Invalid desktop settings JSON");}
}
}
