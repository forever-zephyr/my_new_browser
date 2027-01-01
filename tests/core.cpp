#include "browser.hpp"
#include "activity.hpp"
#include "desktop.hpp"
#include "profile.hpp"
#include <iostream>
#include <random>
using namespace mb;
static void require(bool ok){if(!ok) throw Error("Unexpected test result");}
template<class F> void rejects(F fn){
    try{fn();}catch(const Error&){return;}
    throw Error("Unexpected acceptance");
}
static void chromeImport(){
    size_t skipped=0;
    const string header="\xef\xbb\xbf<!DOCTYPE NETSCAPE-Bookmark-file-1>\r\n"
                        "<TITLE>Bookmarks</TITLE>\r\n<DL><p>\r\n";
    const string end="</DL><p>\r\n";
    const string html=header+R"BOOKMARK(<DT><H3 ADD_DATE="0" PERSONAL_TOOLBAR_FOLDER="true">书签栏</H3>
    <DL><p>
        <DT><A HREF="https://example.org/?a=1&b=2" ICON="data:image/png;base64,AA==">搜索 &amp; 研究</A>
        <DT><H3>外层</H3>
        <DL><p>
            <DT><H3>内层 &amp; 收藏</H3>
            <DL><p>
                <DT><A HREF="https://example.org/doc">中文 &lt;标题&gt; &#39; &quot;</A>
                <DT><A HREF="https://example.org/doc">重复</A>
                <DT><A HREF="chrome://settings/">设置</A>
                <DT><A HREF="javascript:void(0)">脚本</A>
                <DT><A HREF="https://bad host/">无效</A>
            </DL><p>
        </DL><p>
    </DL><p>
)BOOKMARK"+end;
    auto p=Profile::chromeBookmarks(html,skipped);
    const string doc="https://example.org/doc",query="https://example.org/?a=1&b=2";
    require(skipped==4&&p.config.bookmarks==std::vector<string>{query,doc});
    require(p.desktop.folders.size()==1&&p.desktop.folders.at(doc)=="内层 & 收藏");
    require(p.desktop.titles.at(query)=="搜索 & 研究"&&p.desktop.titles.at(doc)=="中文 <标题> ' \"");
    Profile local;
    local.config.bookmarks={query};local.desktop.titles[query]="本地";
    require(local.mergeBookmarks(p)==1&&local.mergeBookmarks(p)==0);
    require(local.desktop.titles.at(query)=="本地"&&local.desktop.titles.at(doc)==p.desktop.titles.at(doc));
    require(Profile::parse(local.dump()).desktop.titles==local.desktop.titles);
    local.config.bookmarks={query};
    rejects([&]{local.dump();});
    local.desktop.pruneBookmarks(local.config.bookmarks);
    require(local.desktop.titles.size()==1&&local.desktop.folders.empty());
    for(const auto& invalid:{string{},header+end,header+"<DT><A HREF=\"x\">\n"+end,
                             html.substr(0,html.size()-end.size()),html+end})
        rejects([&]{Profile::chromeBookmarks(invalid,skipped);});
    auto nested=header;
    for(int i=0;i<64;++i)nested+="<DT><H3>nested</H3>\n<DL><p>\n";
    nested+="<DT><A HREF=\"http://example.org/\">test</A>\n";
    for(int i=0;i<65;++i)nested+=end;
    rejects([&]{Profile::chromeBookmarks(nested,skipped);});
    auto many=header;
    for(int i=0;i<1001;++i)many+="<DT><A HREF=\"https://example.org/"+std::to_string(i)+"\">test</A>\n";
    rejects([&]{Profile::chromeBookmarks(many+end,skipped);});
    rejects([&]{Profile::chromeBookmarks(html+string(Profile::htmlLimit,' '),skipped);});
}
int main(){
    chromeImport();
    Config a,b;
    require(a.toggle("https://example.org/书签"));
    require(Config::parse(a.dump()).bookmarks==a.bookmarks);
    require(decide("sync",a.dump(),"","").action=="push");
    require(decide("sync",b.dump(),a.dump(),b.dump()).action=="pull");
    require(decide("sync",b.dump(),a.dump(),a.dump()).action=="push");
    rejects([&]{decide("sync",b.dump(),a.dump(),"");});
    rejects([]{Config::parse("{}");});
    rejects([]{Config::parse(string(config_limit+1,'x'));});
    rejects([&]{b.toggle("https://name:pass@example.org");});
    auto path=fs::temp_directory_path()/("mb-"+std::to_string(std::random_device{}()))/"test.json";
    rejects([&]{readBounded(path,1);});
    save(path,"");require(readBounded(path,0).empty());
    save(path,"abc");require(readBounded(path,3)=="abc");
    rejects([&]{readBounded(path,2);});
    save(path,b.dump());save(path,a.dump());
    require(load(path).dump()==a.dump());
    Desktop desk;
    desk.sites={{"论坛","https://example.org/one"}};desk.plain=true;
    desk.folders={{"https://example.org/one","常用"}};
    require(siteOf("https://EXAMPLE.org:443/path?q=foo")=="https://example.org");
    require(siteOf("http://[::1]:9090/path")=="http://[::1]:9090");
    require(siteOf("file:///unsupported").empty());
    desk.protectedSites={"https://example.org/private"};rejects([&]{desk.dump();});
    desk.protectedSites={"https://example.org"};
    require(!Desktop::parse(desk.dump()).lazyBackground);
    require(!Desktop::parse(desk.dump()).reuseSiteProcesses);
    rejects([]{Desktop::parse(R"({"schema":1,"sites":[],"folders":{},"bookmarkBar":false,"showSites":true,"plain":false,"reuseSiteProcesses":"yes"})");});
    require(Desktop::parse(desk.dump()).sleepMinutes==0&&desk.dump().find("sleepMinutes")==string::npos);
    for(int interval:{1,10,30,60}){
        desk.sleepMinutes=interval;
        require(Desktop::parse(desk.dump()).sleepMinutes==interval);
    }
    for(auto bad:{"-1","2","60.1","true","4294967297","null"}){
        auto doc=desk.dump();doc.replace(doc.find("\"sleepMinutes\":60"),17,string("\"sleepMinutes\":")+bad);
        rejects([&]{Desktop::parse(doc);});
    }
    desk.reuseSiteProcesses=true;
    desk.lazyBackground=true;
    auto layout=Desktop::parse(desk.dump());
    require(layout.protectedSites==desk.protectedSites&&layout.lazyBackground&&layout.reuseSiteProcesses);
    require(layout.sites.at(0).name=="论坛"&&layout.plain&&layout.folders==desk.folders);
    desk.sites.push_back(desk.sites[0]);rejects([&]{desk.dump();});
    desk.sites[1].url="file:///unsupported";rejects([&]{desk.dump();});
    desk.sites.clear();
    for(int n=0;n<7;++n)desk.sites.push_back({"Site","https://example.org/"+std::to_string(n)});
    rejects([&]{desk.dump();});
    rejects([]{Desktop::parse("{}");});
    Activity activity;
    require(Activity::parse(activity.dump()).startup==Activity::Startup::Automatic);
    for(auto mode:{Activity::Startup::Local,Activity::Startup::Home}){
        activity.startup=mode;
        require(Activity::parse(activity.dump()).startup==mode);
    }
    rejects([]{Activity::parse(R"({"schema":1,"restore":false,"record":true,"tabs":[],"history":[],"selected":0,"startup":"unknown"})");});
    for(int i=0;i<350;++i)activity.visit("https://example.org/"+std::to_string(i));
    activity.visit("https://example.org/51");
    activity.visit("file:///unsupported");
    require(activity.history.size()==300&&activity.history.front()=="https://example.org/51");
    activity.record=false;
    activity.visit("https://example.org/new");
    activity.tabs={"","https://example.org/51"};activity.selected=1;
    require(Activity::parse(activity.dump()).tabs.empty());
    activity.restore=true;activity.pinned={1};
    save(path,activity.dump());
    auto session=Activity::parse(read(path));
    require(session.tabs==activity.tabs&&session.selected==1&&!session.record&&session.history==activity.history);
    require(session.pinned==activity.pinned);
    activity.pinned={2};rejects([&]{Activity::parse(activity.dump());});activity.pinned.clear();
    activity.tabs[1]="file:///invalid";
    rejects([&]{Activity::parse(activity.dump());});
    activity.selected=2;activity.tabs[1]="";
    rejects([&]{Activity::parse(activity.dump());});
    rejects([]{Activity::parse("{}");});
    rejects([]{Activity::parse(string(config_limit+1,'x'));});
    Profile source{a,layout,true,true};
    rejects([&]{source.dump();}); // folder points outside the bookmark list
    source.config.toggle("https://example.org/one");
    auto bytes=source.dump();
    require(bytes.find("history")==string::npos&&bytes.find("extensions")==string::npos);
    save(path,bytes);
    auto portable=Profile::loadBackup(path);
    require(portable.dark&&portable.homeOnStart&&portable.desktop.dump()==layout.dump());
    require(portable.config.dump()==source.config.dump());
    rejects([&]{Profile::parse(a.dump());});
    rejects([&]{Profile::parse(bytes.substr(0,bytes.size()/2));});
    rejects([&]{Profile::parse(string(config_limit*2+4097,' '));});
    auto bad=bytes;bad.replace(bad.find("mybrowser-desktop"),17,"other");rejects([&]{Profile::parse(bad);});
    Profile target;
    target.config.toggle("https://example.org/one");
    target.desktop.folders["https://example.org/one"]="本地";
    require(target.mergeBookmarks(portable)==1&&target.mergeBookmarks(portable)==0);
    require(!target.dark&&!target.homeOnStart&&target.desktop.folders.at("https://example.org/one")=="本地");
    Activity local;
    local.restore=true;local.record=false;local.tabs={"https://example.org/session"};
    local.history={"https://example.org/local"};
    auto root=path.parent_path();
    save(root/"activity.json",local.dump());
    target.apply(root,local,true);
    require(!fs::exists(root/"theme.txt")&&read(root/"activity.json")==local.dump());
    source.apply(root,local,false);
    auto after=Activity::parse(read(root/"activity.json"));
    require(after.history==local.history&&after.tabs==local.tabs&&after.restore&&!after.record);
    require(after.startup==Activity::Startup::Home&&read(root/"theme.txt")=="dark");
    require(load(root/"settings.json").dump()==source.config.dump());
    require(Desktop::parse(read(root/"desktop.json")).dump()==source.desktop.dump());
    Profile large;
    for(int i=0;i<1000;++i)large.config.bookmarks.push_back("https://test.example/"+std::to_string(i));
    rejects([&]{large.mergeBookmarks(source);});
    require(large.config.bookmarks.size()==1000);
    fs::remove_all(root);
    auto p=render("https://example.org/a/b","<title>Hello</title><p>A &amp; B</p><script>hidden</script><a href='../next'>More</a>");
    require(p.title=="Hello" && p.text.find("hidden")==string::npos && p.text.find("A & B")!=string::npos);
    require(p.links==std::vector<string>{"https://example.org/next"});
    require(address("hello world").find("hello%20world")!=string::npos);
    require(address("localhost:8080/a")=="http://localhost:8080/a");
    require(address("[::1]:9000/")=="http://[::1]:9000/");
    require(address("127.0.0.1:7654")=="http://127.0.0.1:7654");
    require(address("localhost.example.org")=="https://localhost.example.org");
    require(address("https://localhost:8080")=="https://localhost:8080");
    require(address("localhost test").starts_with("https://duckduckgo.com/"));
    std::cout<<"OK "<<version()<<"\n";
}
