#include "browser.hpp"
#include "activity.hpp"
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
    Activity activity;
    for(int i=0;i<350;++i)activity.visit("https://example.org/"+std::to_string(i));
    activity.visit("https://example.org/51");
    activity.visit("file:///unsupported");
    require(activity.history.size()==300&&activity.history.front()=="https://example.org/51");
    activity.record=false;
    activity.visit("https://example.org/new");
    activity.tabs={"","https://example.org/51"};activity.selected=1;
    require(Activity::parse(activity.dump()).tabs.empty());
    activity.restore=true;
    save(path,activity.dump());
    auto session=Activity::parse(read(path));
    require(session.tabs==activity.tabs&&session.selected==1&&!session.record&&session.history==activity.history);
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
    std::cout<<"OK "<<version()<<"\n";
}
