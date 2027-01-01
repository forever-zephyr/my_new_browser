#include "profile.hpp"
#include <nlohmann/json.hpp>
#include <optional>
#include <set>

namespace mb {
using json=nlohmann::json;
constexpr size_t backupLimit=2*config_limit+4096;

static void validateFolders(const Profile& profile){
    std::set<string> urls(profile.config.bookmarks.begin(),profile.config.bookmarks.end());
    for(auto labels:{&profile.desktop.folders,&profile.desktop.titles})for(const auto& [url,name]:*labels)
        if(!urls.contains(url))throw Error("书签分组中有不存在的网址。");
}

string Profile::dump()const{
    validateFolders(*this);
    return json{{"format","mybrowser-desktop"},{"schema",1},
                {"settings",json::parse(config.dump())},{"desktop",json::parse(desktop.dump())},
                {"dark",dark},{"homeOnStart",homeOnStart}}.dump()+"\n";
}
Profile Profile::parse(const string& bytes){
    if(bytes.size()>backupLimit)throw Error("桌面备份文件过大。");
    try{
        auto doc=json::parse(bytes,[](int depth,json::parse_event_t,json&){
            if(depth>8)throw Error("桌面备份嵌套过深。");
            return true;
        });
        if(!doc.is_object()||doc.size()!=6||doc.at("format")!="mybrowser-desktop"||
           !doc.at("schema").is_number_integer()||doc.at("schema")!=1)
            throw Error("请选择 My Browser 桌面备份文件。");
        auto& layout=doc.at("desktop");
        Profile result{Config::parse(doc.at("settings").dump()),Desktop::parse(layout.dump()),
                       doc.at("dark").get<bool>(),doc.at("homeOnStart").get<bool>()};
        if(json::parse(result.desktop.dump())!=layout)
            throw Error("备份中包含不支持的桌面设置。");
        validateFolders(result);
        return result;
    }catch(const json::exception&){throw Error("桌面备份格式有误。");}
}
Profile Profile::loadBackup(const fs::path& path){
    return parse(readBounded(path,backupLimit));
}

size_t Profile::mergeBookmarks(const Profile& source){
    auto next=*this;
    auto& urls=next.config.bookmarks;
    std::set<string> seen(urls.begin(),urls.end());
    for(const auto& url:source.config.bookmarks){
        if(!seen.insert(url).second)continue;
        if(urls.size()>=1000)throw Error("合并后超过 1000 个书签，未写入。");
        urls.push_back(url);
        auto title=source.desktop.titles.find(url);
        if(title!=source.desktop.titles.end())next.desktop.titles[url]=title->second;
        auto folder=source.desktop.folders.find(url);
        if(folder!=source.desktop.folders.end())next.desktop.folders[url]=folder->second;
    }
    auto added=urls.size()-config.bookmarks.size();
    next.dump();
    *this=std::move(next);
    return added;
}

void Profile::apply(const fs::path& root,const Activity& local,bool mergeOnly)const{
    validateFolders(*this);
    struct Change {fs::path path; string value; std::optional<string> previous;};
    std::vector<Change> changes;
    // Read every previous value and prepare every replacement before the first write.
    auto stage=[&](const char* name,string value){
        auto path=root/name;
        std::optional<string> previous;
        if(fs::exists(path)){
            if(!fs::is_regular_file(path))throw Error("配置文件不可用，未写入。");
            previous=read(path);
            if(*previous==value)return;
        }
        changes.push_back({path,std::move(value),std::move(previous)});
    };
    stage("settings.json",config.dump());
    stage("desktop.json",desktop.dump());
    if(!mergeOnly){
        auto updated=local;
        updated.startup=homeOnStart?Activity::Startup::Home:Activity::Startup::Local;
        auto activityBytes=updated.dump();
        if(Activity::parse(activityBytes).history!=updated.history)
            throw Error("本地浏览记录过大，请先整理后再恢复。");
        stage("activity.json",std::move(activityBytes));
        stage("theme.txt",dark?"dark":"light");
    }
    size_t done=0;
    try{
        for(;done<changes.size();++done)save(changes[done].path,changes[done].value);
    }catch(...){
        bool restored=true;
        while(done){
            auto& entry=changes[--done];
            try{
                if(entry.previous)save(entry.path,*entry.previous);
                else fs::remove(entry.path);
            }catch(...){restored=false;}
        }
        if(!restored)throw Error("恢复失败，部分文件无法回滚。请检查数据目录和原备份。");
        throw Error("写入失败，已撤销本次更改。请检查文件权限和磁盘空间。");
    }
}
}
