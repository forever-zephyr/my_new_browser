#include "browser.hpp"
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
    fs::remove_all(path.parent_path());
    auto p=render("https://example.org/a/b","<title>Hello</title><p>A &amp; B</p><script>hidden</script><a href='../next'>More</a>");
    require(p.title=="Hello" && p.text.find("hidden")==string::npos && p.text.find("A & B")!=string::npos);
    require(p.links==std::vector<string>{"https://example.org/next"});
    require(address("hello world").find("hello%20world")!=string::npos);
    std::cout<<"OK "<<version()<<"\n";
}
