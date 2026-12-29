#include "browser.hpp"
#include <algorithm>
#include <cctype>
#include <sstream>
#include <unordered_map>
namespace mb {
string resolve(const string& base,string ref) {
    if(!is_url(base) || ref.empty() || ref.front()=='#') return {};
    if(is_url(ref)) return ref;
    auto proto=base.find("://");
    if(ref.rfind("//",0)==0) return base.substr(0,proto+1)+ref;
    if(ref.find(':')<ref.find_first_of("/?#")) return {};
    string origin=base.substr(0,base.find_first_of("/?#",proto+3));
    string path=base.substr(0,base.find_first_of("?#")).substr(origin.size());
    if(path.empty()) path="/";
    if(ref.front()=='?') return origin+path+ref;
    if(ref.front()!='/') ref=path.substr(0,path.rfind('/')+1)+ref;
    size_t end=ref.find_first_of("?#");
    string suffix=end==string::npos?"":ref.substr(end);
    std::istringstream parts(ref.substr(0,end));
    std::vector<string> stack;
    for(string p;std::getline(parts,p,'/');){
        if(p==".."){ if(!stack.empty())stack.pop_back(); }
        else if(!p.empty()&&p!=".") stack.push_back(p);
    }
    string result=origin;
    for(auto& p:stack) result+="/"+p;
    if(stack.empty()||ref.substr(0,end).back()=='/') result+='/';
    return result+suffix;
}
static string decoded(const string& s) {
    static const std::unordered_map<string,string> dict={
        {"amp","&"},{"lt","<"},{"gt",">"},{"quot","\""},{"apos","'"},{"#39","'"},{"nbsp"," "}};
    string out;
    for(size_t i=0;i<s.size();++i) {
        if(s[i]=='&'){
            auto n=s.substr(i,14).find(';');
            if(n!=string::npos){
                auto it=dict.find(s.substr(i+1,n-1));
                if(it!=dict.end()){out+=it->second;i+=n;continue;}
            }
        }
        unsigned char c=s[i];
        if(c>=32 && c!=127) out+=s[i];
        else if(std::isspace(c)) out+=' ';
    }
    return out;
}
static string attr(const string& tag,const string& key) {
    size_t i=0;
    while(i<tag.size()){
        while(i<tag.size() && std::isspace((unsigned char)tag[i])) ++i;
        size_t start=i;
        while(i<tag.size() && !std::isspace((unsigned char)tag[i]) && tag[i]!='=') ++i;
        string name=tag.substr(start,i-start);
        for(char& c:name) c=char(std::tolower((unsigned char)c));
        while(i<tag.size() && std::isspace((unsigned char)tag[i])) ++i;
        if(i==tag.size() || tag[i]!='=') continue;
        ++i;
        while(i<tag.size() && std::isspace((unsigned char)tag[i])) ++i;
        if(i==tag.size()) break;
        char q=(tag[i]=='\''||tag[i]=='"')?tag[i++]:0;
        start=i;
        while(i<tag.size() && (q?tag[i]!=q:!std::isspace((unsigned char)tag[i]))) ++i;
        if(name==key) return decoded(tag.substr(start,i-start));
        if(q && i<tag.size()) ++i;
    }
    return {};
}
Page render(const string& url,const string& html) {
    Page page;
    bool title=false, head=false, space=false;
    string skip;
    auto newline=[&]{ if(!page.text.empty() && page.text.back()!='\n') page.text+='\n'; };
    for(size_t i=0;i<html.size();) {
        if(html[i]!='<'){
            auto end=html.find('<',i);
            if(skip.empty() && (!head||title)){
                auto chunk=decoded(html.substr(i,end-i));
                if(title) page.title+=chunk;
                else for(unsigned char c:chunk) {
                    if(std::isspace(c)){space=true; continue;}
                    if(space&&!page.text.empty()&&page.text.back()!='\n') page.text+=' ';
                    space=false;page.text+=char(c);
                }
            }
            i=end; continue;
        }
        if(html.compare(i,4,"<!--")==0){
            auto end=html.find("-->",i+4);
            if(end==string::npos) break;
            i=end+3;continue;
        }
        auto end=html.find('>',i+1);
        if(end==string::npos) break;
        string tag=html.substr(i+1,end-i-1);
        i=end+1;
        string name=tag.substr(0,tag.find_first_of(" \t\r\n"));
        for(char& c:name)c=char(std::tolower((unsigned char)c));
        if(!skip.empty()){if(name=="/"+skip) skip.clear();continue;}
        if(name=="script"||name=="style"||name=="svg"||name=="template") skip=name;
        else if(name=="head"||name=="/head"||name=="body") head=(name=="head");
        else if(name=="title"||name=="/title") title=(name=="title");
        else if(name=="a" && page.links.size()<500){
            auto link=resolve(url,attr(tag,"href"));
            if(is_url(link)){
                page.links.push_back(link);
                page.text+=" ["+std::to_string(page.links.size())+"] ";
            }
        } else if(name=="br"||name=="li"||name=="p"||name=="div"||name=="tr"||
                  name=="/p"||name=="/div"||name=="/li"||name.rfind("h",0)==0||name.rfind("/h",0)==0)
            newline();
    }
    newline();return page;
}
}
