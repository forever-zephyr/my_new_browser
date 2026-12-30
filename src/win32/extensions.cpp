#include "extensions.hpp"
#include <commdlg.h>
#include <nlohmann/json.hpp>
#include <algorithm>

namespace mb::extensions {
using json=nlohmann::json;
constexpr size_t limit=16;

static fs::path localFolder(const fs::path& base,const fs::path& dir){
    auto raw=dir.native();
    if(raw.empty() || raw.find_first_of(L",\"\r\n")!=wstring::npos || raw.find(L'\0')!=wstring::npos ||
       (!dir.is_absolute() && (dir.has_root_path() || *dir.begin()==L"..")))
        throw Error("Choose a local extension folder without commas");
    auto path=(base/dir).lexically_normal();
    auto drive=GetDriveTypeW(path.root_path().c_str());
    if(path.root_name().native().size()!=2 || (drive!=DRIVE_FIXED && drive!=DRIVE_REMOVABLE) ||
       path.native().find(L',')!=wstring::npos)
        throw Error("Only local drives are supported");
    return path;
}

wstring Manager::inspect(Entry& item) const{
    auto manifest=localFolder(base,item.directory)/L"manifest.json";
    auto doc=json::parse(read(manifest),[](int depth,json::parse_event_t,json&){
        if(depth>32)throw Error("Manifest nesting too deep");
        return true;
    });
    if(!doc.is_object() || doc.value("manifest_version",0)!=3 || !doc.at("manifest_version").is_number_integer())
        throw Error("Only Manifest V3 is supported");
    auto name=doc.at("name").get<string>(), version=doc.at("version").get<string>();
    if(name.empty() || name.size()>256 || version.empty() || version.size()>32 ||
       version.find_first_not_of("0123456789.")!=string::npos)
        throw Error("Invalid extension name or version");
    auto clean=[](const string& s){
        wstring value=wide(s);
        for(auto& c:value)if(c<32 || (c>=0x202a && c<=0x202e) || (c>=0x2066 && c<=0x2069))c=L' ';
        return value;
    };
    item.name=clean(name)+L"  "+wide(version);
    wstring scope;
    auto add=[&](const char* key,const json& list){
        if(!list.is_array())throw Error("Invalid extension permissions");
        for(auto& value:list)scope+=L"\n"+wide(key)+L"   "+clean(value.get<string>());
    };
    for(auto key:{"permissions","host_permissions","optional_permissions","optional_host_permissions"})
        if(doc.contains(key))add(key,doc.at(key));
    if(doc.contains("content_scripts")){
        auto& scripts=doc.at("content_scripts");
        if(!scripts.is_array())throw Error("Invalid content scripts");
        for(auto& script:scripts)add("matches",script.at("matches"));
    }
    if(scope.size()>3000)throw Error("Permission list too long to display");
    // Keep the full parsed manifest so changes require a new confirmation.
    item.approval=doc.dump();
    return scope.empty()?L"\n未声明 API、站点或内容脚本权限":scope;
}

wstring Manager::startup(const fs::path& data){
    base=data.parent_path();
    settings=data/L"extensions.json";
    wstring paths;
    std::error_code ec;
    if(!fs::exists(settings,ec))return {};
    try{
        auto list=json::parse(read(settings),[](int depth,json::parse_event_t,json&){
            if(depth>4)throw Error("Invalid extension list");
            return true;
        });
        if(!list.is_array() || list.size()>limit)throw Error("Invalid extension list");
        for(auto& row:list){
            Entry item;
            try{
                item.directory=wide(row.at("path").get<string>());
                item.approval=row.at("manifest").get<string>();
                Entry actual=item;
                inspect(actual);
                item.name=actual.name;
                item.enabled=row.at("enabled").get<bool>() && actual.approval==item.approval;
                if(item.enabled){
                    auto path=localFolder(base,item.directory).native();
                    if(paths.size()+path.size()>16000)throw Error("Extension path too long");
                    if(!paths.empty())paths+=L",";
                    paths+=path;
                }
            }catch(const std::exception&){
                item.enabled=false;
                item.name=L"不可用 · "+item.directory.filename().wstring();
            }
            entries.push_back(item);
        }
    }catch(const std::exception&){
        MessageBoxW(nullptr,L"无法读取 data\\extensions.json。此次启动不会加载扩展。",L"My Browser",MB_OK|MB_ICONWARNING);
        return {};
    }
    return paths;
}

void Manager::persist(const std::vector<Entry>& next){
    json list=json::array();
    for(auto& e:next)list.push_back({{"path",utf8(e.directory.wstring())},{"enabled",e.enabled},{"manifest",e.approval}});
    auto bytes=list.dump(2);
    if(bytes.size()>config_limit)throw Error("Extension list exceeds 512 KiB");
    save(settings,bytes);
    entries=next;
}

void Manager::menu(HWND owner,HWND anchor){
    auto menu=CreatePopupMenu();
    AppendMenuW(menu,MF_STRING,1,L"加载本地扩展…");
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    AppendMenuW(menu,MF_GRAYED|MF_STRING,0,L"下次启动时生效 · 最多 16 个");
    int id=2;
    for(auto& e:entries){
        auto sub=CreatePopupMenu();
        AppendMenuW(sub,MF_STRING,id++,e.enabled?L"停用":L"查看权限并启用…");
        AppendMenuW(sub,MF_STRING,id++,L"移除记录（保留文件）");
        auto label=(e.enabled?L"✓  ":L"○  ")+e.name.substr(0,60);
        std::replace(label.begin(),label.end(),L'&',L' ');
        AppendMenuW(menu,MF_POPUP,(UINT_PTR)sub,label.c_str());
    }
    RECT rc{};GetWindowRect(anchor,&rc);
    int choice=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTALIGN,rc.right,rc.bottom,0,owner,nullptr);
    DestroyMenu(menu);
    if(!choice)return;
    auto next=entries;
    if(choice==1){
        if(next.size()>=limit)throw Error("Extension limit reached");
        wchar_t name[4096]=L"manifest.json";
        OPENFILENAMEW dlg{sizeof(dlg)};
        dlg.hwndOwner=owner;dlg.lpstrFile=name;dlg.nMaxFile=4096;
        dlg.lpstrFilter=L"Manifest V3\0manifest.json\0\0";
        dlg.lpstrTitle=L"选择已解压扩展的 manifest.json";
        dlg.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|OFN_FILEMUSTEXIST;
        if(!GetOpenFileNameW(&dlg))return;
        fs::path path(name);
        if(_wcsicmp(path.filename().c_str(),L"manifest.json"))throw Error("Select manifest.json");
        auto dir=localFolder(base,path.parent_path());
        for(auto& e:next)if(!_wcsicmp((base/e.directory).c_str(),dir.c_str()))
            throw Error("Already registered");
        auto rel=dir.lexically_relative(base);
        next.push_back(Entry{!rel.empty() && *rel.begin()!=L".."?rel:dir});
    }
    size_t index=choice==1?next.size()-1:(choice-2)/2;
    auto& item=next.at(index);
    if(choice>1 && choice%2)next.erase(next.begin()+index);
    else if(item.enabled)item.enabled=false;
    else{
        wstring scope;
        try{scope=inspect(item);}
        catch(const json::exception&){throw Error("Invalid Manifest V3 JSON");}
        auto prompt=item.name+L"\n"+(base/item.directory).wstring()+L"\n"+scope+
            L"\n\n仅加载可信文件。扩展可以读取或修改匹配页面，目录中的脚本可能被替换。下次启动时启用？";
        if(MessageBoxW(owner,prompt.c_str(),L"确认本地扩展权限",MB_ICONWARNING|MB_YESNO|MB_DEFBUTTON2)!=IDYES)return;
        item.enabled=true;
    }
    persist(next);
    MessageBoxW(owner,L"已保存。请关闭全部浏览器窗口并重新启动，使更改生效。",L"本地扩展",MB_OK);
}
}
