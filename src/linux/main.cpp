#include "browser.hpp"
#include <unistd.h>
#include <sys/stat.h>
#include <cstdlib>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <charconv>
using namespace mb;
static bool verbose=false,color=false;
static string env(const char* key){auto p=std::getenv(key);return p?p:"";}
static void logline(const string& text,const char* level="INFO"){
    auto t=std::time(nullptr);
    std::cerr<<std::put_time(std::localtime(&t),"%Y-%m-%d %H:%M:%S ")
             <<(color?"\033[36m":"")<<"["<<level<<"]"<<(color?"\033[0m":"")<<" ";
    for(unsigned char c:text) std::cerr<<char(c<32||c==127?' ':c);
    std::cerr<<'\n';
}
static void help(){
    std::cout<<"My New Browser "<<version()<<R"(
Usage: mybrowser [options] [URL | command]
  URL / search words      read a page, default is the configured home
  home URL                change homepage (default https://example.org/)
  bookmarks               list saved URLs
  bookmark URL            add or remove bookmark
  export FILE             write configuration JSON
  import FILE             validate and replace local configuration
  sync | pull | push      WebDAV reconcile / prefer server / prefer device
  --data-dir DIR          default: data/ next to executable
  --dav HTTPS_FILE        default: MB_DAV_URL; credentials: MB_DAV_USER, MB_DAV_PASSWORD
  -i, --interactive       follow numbered links, b back, r reload, * bookmark, q quit (off)
  -d, -debug, --debug, -v detailed timestamped logs (off)
  -color                  colored terminal log levels (off)
  --version, --verison    print build version
  -h, --help              show help
Examples:
  mybrowser
  mybrowser -d -color -i --data-dir ./data https://example.org/
  mybrowser -d -color --data-dir ./data --dav https://dav.example.org/mybrowser.json sync
)";
}
static int browse(Config& cfg,const fs::path& path,string url,bool interactive) {
    std::vector<string> stack;
    for(;;) {
        logline("Loading page");
        auto result=transfer({url});
        if(result.code<200||result.code>=300) throw Error("HTTP "+std::to_string(result.code));
        url=result.url;
        auto page=render(url,result.body);
        if(verbose) logline("HTTP "+std::to_string(result.code)+" bytes="+std::to_string(result.body.size())+
                           " links="+std::to_string(page.links.size()),"DEBUG");
        std::cout<<page.title<<"\n"<<page.text;
        size_t n=0;
        for(auto& link:page.links) std::cout<<"["<<++n<<"] "<<link<<"\n";
        if(!interactive)return 0;
        for(string input;;) {
            std::cerr<<"link / b / r / * / q > ";
            if(!std::getline(std::cin,input)||input=="q") return 0;
            if(input=="b"&&!stack.empty()){url=stack.back();stack.pop_back();break;}
            if(input=="r") break;
            if(input=="*"){cfg.toggle(url);save(path,cfg.dump());logline("Bookmarks saved");continue;}
            size_t idx=0;
            auto end=input.data()+input.size();
            auto res=std::from_chars(input.data(),end,idx);
            if(res.ec==std::errc{}&&res.ptr==end&&idx>0&&idx<=page.links.size()){
                stack.push_back(url);url=page.links[idx-1];break;
            }
        }
    }
}
int main(int argc,char** argv) try {
    umask(0077);
    fs::path dir=fs::read_symlink("/proc/self/exe").parent_path()/"data";
    string dav=env("MB_DAV_URL");
    bool interactive=false;
    std::vector<string> args;
    for(int i=1;i<argc;i++){
        string a=argv[i];
        if(a=="--version"||a=="--verison"){std::cout<<version()<<"\n";return 0;}
        if(a=="-h"||a=="--help"){help();return 0;}
        if(a=="-d"||a=="--debug"||a=="-debug"||a=="-v")verbose=true;
        else if(a=="-color")color=isatty(STDERR_FILENO)&&!std::getenv("NO_COLOR")&&env("TERM")!="dumb";
        else if(a=="-i"||a=="--interactive")interactive=true;
        else if(a=="--data-dir"||a=="--dav"){
            if(++i==argc||!*argv[i]) throw Error("Missing argument");
            if(a=="--dav")dav=argv[i];else dir=argv[i];
        } else if(a[0]=='-')throw Error("Unknown option, see -h");
        else args.push_back(a);
    }
    auto path=dir/"settings.json";
    if(verbose)logline("Configuration source: "+string(fs::exists(path)?"portable file":"defaults"),"DEBUG");
    string cmd=args.empty()?"":args.front();
    if(cmd=="import"||cmd=="export"||cmd=="bookmark"||cmd=="home"){
        if(args.size()!=2) throw Error("Expected one argument");
        if(cmd=="import")save(path,Config::parse(read(args[1])).dump());
        else {
            auto c=load(path);
            if(cmd=="export")save(args[1],c.dump());
            else {
                if(cmd=="bookmark") c.toggle(args[1]);
                else if(is_url(args[1])) c.home=args[1];
                else throw Error("Use HTTP(S) URL");
                save(path,c.dump());
            }
        }
        logline("Configuration saved");return 0;
    }
    if(cmd=="sync"||cmd=="pull"||cmd=="push"){
        if(args.size()!=1)throw Error("Use --dav to specify remote file");
        logline("WebDAV "+sync(path,cmd,dav,{env("MB_DAV_USER"),env("MB_DAV_PASSWORD")}));
        return 0;
    }
    auto c=load(path);
    if(cmd=="bookmarks"){for(auto& b:c.bookmarks)std::cout<<b<<"\n";return 0;}
    for(size_t i=1;i<args.size();i++)cmd+=" "+args[i];
    return browse(c,path,cmd.empty()?c.home:address(cmd),interactive);
} catch(const std::exception& e){logline(e.what(),"ERROR");return 1;}
