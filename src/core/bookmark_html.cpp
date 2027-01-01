#include "profile.hpp"
#include <optional>
#include <string_view>

namespace mb {
using std::string_view;
namespace {
// Chrome emits one bookmark per line. Only parse its exported data format.
// Never create a web view, load an icon or execute any markup in this file.
string labelText(string_view input){
    string out;
    while(!input.empty()&&out.size()<128){
        if(input.front()=='&'){
            static constexpr std::pair<string_view,char> codes[]={
                {"&amp;",'&'},{"&lt;",'<'},{"&gt;",'>'},{"&quot;",'"'},{"&#39;",39},{"&apos;",39}};
            bool found=false;
            for(auto [name,value]:codes){
                if(!input.starts_with(name))continue;
                out+=value;input.remove_prefix(name.size());found=true;break;
            }
            if(found)continue;
        }
        auto byte=static_cast<unsigned char>(input.front());
        auto width=byte<128?1u:byte<224?2u:byte<240?3u:4u;
        if(width>input.size()||out.size()+width>128)break;
        if(byte<32||byte==127)out+=' ';
        else out.append(input.substr(0,width));
        input.remove_prefix(width);
    }
    return out.find_first_not_of(' ')==string::npos?string{}:out;
}
}
Profile Profile::chromeBookmarks(const string& html,size_t& skipped){
    if(html.size()>htmlLimit)throw Error("书签 HTML 超过 16 MiB。");
    Profile result;
    skipped=0;
    string_view rest(html);
    if(rest.starts_with("\xEF\xBB\xBF"))rest.remove_prefix(3);
    constexpr string_view header="<!DOCTYPE NETSCAPE-Bookmark-file-1>";
    if(!rest.starts_with(header))throw Error("请选择 Chrome 导出的 UTF-8 书签 HTML 文件。");
    rest.remove_prefix(header.size());
    std::set<string> seen;
    std::vector<string> folders;
    std::optional<string> pending;
    bool opened=false;
    while(!rest.empty()){
        auto end=rest.find('\n');
        auto line=rest.substr(0,end);
        rest.remove_prefix(end==string_view::npos?rest.size():end+1);
        auto first=line.find_first_not_of(" \t\r");
        if(first==string_view::npos)continue;
        line.remove_prefix(first);
        if(line.ends_with('\r'))line.remove_suffix(1);
        if(line=="<DL><p>"){
            if(folders.size()>=64||(opened&&!pending))throw Error("书签文件夹层级无效。");
            folders.push_back(pending.value_or(""));
            pending.reset();opened=true;
        }else if(line=="</DL><p>"||line=="</DL>"){
            if(folders.empty()||pending)throw Error("书签文件夹不完整。");
            folders.pop_back();
        }else if(line.starts_with("<DT><H3")){
            auto start=line.find('>');
            start=line.find('>',start+1);
            if(folders.empty()||pending||start==string_view::npos||!line.ends_with("</H3>")||
               start+6>line.size())throw Error("书签文件夹格式无效。");
            pending=line.substr(0,start).find("PERSONAL_TOOLBAR_FOLDER=\"true\"")!=string_view::npos?
                string{}:labelText(line.substr(start+1,line.size()-start-6));
        }else if(line.starts_with("<DT><A ")){
            constexpr string_view prefix="<DT><A HREF=\"";
            if(folders.empty()||pending||!line.starts_with(prefix)||!line.ends_with("</A>"))
                throw Error("书签条目格式无效。");
            line.remove_prefix(prefix.size());
            auto quote=line.find('"');
            if(quote==string_view::npos)throw Error("书签网址格式无效。");
            auto start=line.find('>',quote+1);
            if(start==string_view::npos||start+5>line.size())throw Error("书签条目不完整。");
            if(quote>8192){++skipped;continue;}
            // Chrome does not entity-encode ampersands in href attributes.
            string url(line.substr(0,quote));
            for(size_t i=0;(i=url.find("&quot;",i))!=string::npos;++i)url.replace(i,6,"\"");
            if(!is_url(url)||!seen.insert(url).second){++skipped;continue;}
            if(seen.size()>1000)throw Error("书签数超过 1000，请分批整理后再导入。");
            result.config.bookmarks.push_back(url);
            auto title=labelText(line.substr(start+1,line.size()-start-5));
            if(!title.empty())result.desktop.titles[url]=std::move(title);
            if(!folders.back().empty())result.desktop.folders[url]=folders.back();
        }
    }
    if(!opened||!folders.empty()||pending)throw Error("书签文件不完整，请重新导出。");
    if(seen.empty())throw Error("未找到支持的 HTTP 或 HTTPS 书签。");
    result.dump();
    return result;
}
}
