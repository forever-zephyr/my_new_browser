#include "activity.hpp"
#include <nlohmann/json.hpp>
#include <algorithm>

namespace mb {
using json=nlohmann::json;

void Activity::visit(const string& url){
    if(!record||!is_url(url))return;
    std::erase(history,url);
    history.insert(history.begin(),url);
    if(history.size()>300)history.resize(300);
}
string Activity::dump()const{
    json doc={{"schema",1},{"record",record},{"restore",restore},{"selected",restore?selected:0},
              {"tabs",restore?json(tabs):json::array()},{"history",json::array()}};
    if(startup!=Startup::Automatic)doc["startup"]=startup==Startup::Local?"local":"home";
    if(restore&&!pinned.empty())doc["pinned"]=pinned;
    size_t used=doc.dump().size();
    if(used>config_limit)throw Error("Session too large");
    for(const auto& url:history){
        used+=json(url).dump().size()+1;
        if(used>config_limit)break;
        doc["history"].push_back(url);
    }
    return doc.dump();
}
Activity Activity::parse(const string& source){
    if(source.size()>config_limit)throw Error("Activity too large");
    try{
        auto doc=json::parse(source,[](int depth,json::parse_event_t,json&){
            if(depth>3)throw Error("Activity nesting limit");
            return true;
        });
        if(doc.at("schema")!=1||!doc.at("tabs").is_array()||!doc.at("history").is_array()
            ||doc.at("tabs").size()>64||doc.at("history").size()>300||!doc.at("selected").is_number_integer()
            ||doc.at("selected")<0||doc.at("selected")>=64)throw Error("Invalid activity");
        Activity a;
        a.restore=doc.at("restore").get<bool>();a.record=doc.at("record").get<bool>();
        if(doc.contains("startup")){
            if(doc["startup"]=="local")a.startup=Startup::Local;
            else if(doc["startup"]=="home")a.startup=Startup::Home;
            else throw Error("Invalid startup mode");
        }
        a.selected=doc.at("selected").get<int>();
        a.history=doc.at("history").get<std::vector<string>>();
        a.tabs=doc.at("tabs").get<std::vector<string>>();
        if(doc.contains("pinned")){
            auto& pins=doc.at("pinned");
            if(!pins.is_array()||pins.size()>a.tabs.size())throw Error("Invalid pinned tabs");
            for(auto& index:pins){
                if(!index.is_number_integer()||index<0||index>=a.tabs.size())throw Error("Invalid pinned tab index");
                a.pinned.push_back(index.get<int>());
            }
        }
        if((!a.restore&&!a.tabs.empty())||a.selected>=std::max(1,int(a.tabs.size())))throw Error("Invalid session");
        for(const auto& url:a.tabs)if(!url.empty()&&!is_url(url))throw Error("Invalid session URL");
        for(const auto& url:a.history)if(!is_url(url))throw Error("Invalid history URL");
        return a;
    }catch(const json::exception&){throw Error("Invalid local activity");}
}
}
