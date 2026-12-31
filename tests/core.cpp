#include "browser.hpp"
#include "activity.hpp"
#include "desktop.hpp"
#include <iostream>
#include <random>
using namespace mb;
static void require(bool ok){if(!ok) throw Error("Unexpected test result");}
template<class F> void rejects(F fn){
    try{fn();}catch(const Error&){return;}
    throw Error("Unexpected acceptance");
}
int main(){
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
    fs::remove_all(path.parent_path());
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
