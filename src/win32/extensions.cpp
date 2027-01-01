#include "extensions.hpp"
#include "extensions_resource.h"
#include <commdlg.h>
#include <nlohmann/json.hpp>
#include <algorithm>

extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace mb::extensions {
using json=nlohmann::json;
constexpr size_t limit=16;

static fs::path localFolder(const fs::path& base,const fs::path& dir){
    auto raw=dir.native();
    if(raw.empty() || raw.find_first_of(L",\"\r\n")!=wstring::npos || raw.find(L'\0')!=wstring::npos ||
       (!dir.is_absolute() && (dir.has_root_path() || *dir.begin()==L"..")))
        throw Error("请选择不含逗号的本地扩展目录。");
    auto path=(base/dir).lexically_normal();
    if(path.root_name().native().size()!=2 || path.native().find(L',')!=wstring::npos)
        throw Error("请选择不含逗号的本地扩展目录。");
    auto drive=GetDriveTypeW(path.root_path().c_str());
    if(drive!=DRIVE_FIXED && drive!=DRIVE_REMOVABLE)
        throw Error("请把扩展放在本地磁盘或移动硬盘上。");
    return path;
}

wstring Manager::inspect(Entry& item) const{
    auto manifest=localFolder(base,item.directory)/L"manifest.json";
    auto doc=json::parse(read(manifest),[](int depth,json::parse_event_t,json&){
        if(depth>32)throw Error("扩展清单嵌套过深。");
        return true;
    });
    if(!doc.is_object() || doc.value("manifest_version",0)!=3 || !doc.at("manifest_version").is_number_integer())
        throw Error("仅支持 Manifest V3 扩展。");
    auto name=doc.at("name").get<string>(), version=doc.at("version").get<string>();
    if(name.empty() || name.size()>256 || version.empty() || version.size()>32 ||
       version.find_first_not_of("0123456789.")!=string::npos)
        throw Error("清单中的扩展名称或版本号无效。");
    // Chromium accepts one to four non-padded 16-bit numbers, not all zero.
    constexpr auto versionError="扩展版本号无效。请使用 1 到 4 段数字，每段为 0 至 65535，不能全为零或带前导零。";
    size_t start=0;
    bool nonzero=false;
    for(int count=0;;++count){
        auto dot=version.find('.',start);
        auto part=version.substr(start,dot-start);
        if(count>=4 || part.empty() || part.size()>5 || (part.size()>1 && part[0]=='0') ||
           std::stoi(part)>65535)throw Error(versionError);
        nonzero|=part!="0";
        if(dot==string::npos)break;
        start=dot+1;
    }
    if(!nonzero)throw Error(versionError);
    auto clean=[](const string& s){
        wstring value=wide(s);
        for(auto& c:value)if(c<32 || (c>=0x202a && c<=0x202e) || (c>=0x2066 && c<=0x2069))c=L' ';
        return value;
    };
    item.name=clean(name)+L"  "+wide(version);
    wstring scope;
    auto add=[&](const char* key,const json& list){
        if(!list.is_array())throw Error("扩展的权限列表格式有误。");
        if(list.empty())return;
        const string field(key);
        auto label=field=="permissions"?L"API 权限":field=="host_permissions"?L"网站权限":
                   field=="optional_permissions"?L"可选 API 权限":field=="optional_host_permissions"?
                   L"可选网站权限":L"内容脚本匹配网站";
        scope+=L"\r\n"+wstring(label)+L"\r\n";
        for(auto& value:list)scope+=L"  "+clean(value.get<string>())+L"\r\n";
    };
    for(auto key:{"permissions","host_permissions","optional_permissions","optional_host_permissions"})
        if(doc.contains(key))add(key,doc.at(key));
    if(doc.contains("content_scripts")){
        auto& scripts=doc.at("content_scripts");
        if(!scripts.is_array())throw Error("内容脚本列表格式有误。");
        for(auto& script:scripts)add("matches",script.at("matches"));
    }
    if(scope.size()>24000)throw Error("权限列表过长，无法完整展示，请先核对并精简扩展权限。");
    // Keep the full parsed manifest so changes require a new confirmation.
    item.approval=doc.dump();
    return scope.empty()?L"\r\n未声明 API、站点或内容脚本权限":scope;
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
                item.pinned=row.value("pinned",true);
                Entry actual=item;
                inspect(actual);
                item.name=actual.name;
                item.changed=actual.approval!=item.approval;
                item.enabled=row.at("enabled").get<bool>() && !item.changed;
                if(item.enabled){
                    auto path=localFolder(base,item.directory).native();
                    if(paths.size()+path.size()>16000)throw Error("Extension path too long");
                    if(!paths.empty())paths+=L",";
                    paths+=path;
                    item.loaded=true;
                    try{
                        auto action=parseAction(path,item.approval,item.name);
                        if(!action.title.empty()){
                            action.pinned=item.pinned;
                            actions.push_back(std::move(action));
                            item.actionIndex=int(actions.size())-1;
                        }
                    }catch(const std::exception&){
                        // Bad optional action metadata must not interrupt profile startup.
                    }
                }
            }catch(const std::exception&){
                item.enabled=false;
                item.unavailable=true;
                item.name=item.directory.filename().wstring();
            }
            entries.push_back(item);
        }
    }catch(const std::exception&){
        MessageBoxW(nullptr,L"无法读取 data\\extensions.json。此次启动不会加载扩展。",L"My Browser",MB_OK|MB_ICONWARNING);
        return {};
    }
    return paths;
}

void Manager::persist(const std::vector<Entry>& next,bool restart){
    json list=json::array();
    for(auto& e:next)list.push_back({{"path",utf8(e.directory.wstring())},{"enabled",e.enabled},{"manifest",e.approval},{"pinned",e.pinned}});
    auto bytes=list.dump(2);
    if(bytes.size()>config_limit)throw Error("扩展记录总大小超过 512 KiB，请先移除不再使用的记录。");
    save(settings,bytes);
    entries=next;
    pending=pending||restart;
}

static HINSTANCE module(){
    // Dialog resources belong to mybrowser.dll, not the CEF bootstrap executable.
    return reinterpret_cast<HINSTANCE>(&__ImageBase);
}

wstring Manager::details(Entry& item) const{
    auto scope=inspect(item);
    return item.name+L"\r\n"+localFolder(base,item.directory).wstring()+L"\r\n"+scope;
}

static INT_PTR CALLBACK approvalProc(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_INITDIALOG){
        styleDialog(h,IDC_EXT_TITLE,IDCANCEL);
        SetDlgItemTextW(h,IDC_EXT_DETAILS,reinterpret_cast<const wchar_t*>(l));
        SetFocus(GetDlgItem(h,IDCANCEL));
        return FALSE;
    }
    if(m==WM_COMMAND && (LOWORD(w)==IDYES || LOWORD(w)==IDCANCEL)){
        EndDialog(h,LOWORD(w));return TRUE;
    }
    return dialogColors(h,m,w,l);
}

Action Manager::optionsFor(const Entry& item) const{
    if(!allowOptions||!item.loaded||!item.enabled)return {};
    auto actual=item;
    inspect(actual);
    if(actual.approval!=item.approval)return {};
    return parseOptions(localFolder(base,item.directory),item.approval,item.name);
}

void Manager::describe(HWND h) const{
    int i=int(SendDlgItemMessageW(h,IDC_EXT_LIST,LB_GETCURSEL,0,0));
    bool valid=i>=0 && i<int(entries.size());
    EnableWindow(GetDlgItem(h,IDC_EXT_REMOVE),valid);
    EnableWindow(GetDlgItem(h,IDC_EXT_TOGGLE),valid);
    bool options=false;
    if(valid)try{options=!optionsFor(entries[i]).url.empty();}catch(const std::exception&){}
    EnableWindow(GetDlgItem(h,IDC_EXT_OPTIONS),options);
    bool canPin=valid&&entries[i].actionIndex>=0;
    EnableWindow(GetDlgItem(h,IDC_EXT_PIN),canPin);
    SetDlgItemTextW(h,IDC_EXT_PIN,canPin&&entries[i].pinned?L"从工具栏隐藏":L"固定到工具栏");
    wstring text=L"尚未登记扩展。\r\n\r\n点击“加载本地扩展…”，选择已解压目录中的 manifest.json。";
    const wchar_t* action=L"启用…";
    if(valid){
        auto actual=entries[i];
        try{
            text=details(actual);
            if(actual.approval!=entries[i].approval){
                text=L"清单已改变，请重新核对权限。\r\n\r\n"+text;
                action=L"重新确认…";
            }else if(actual.enabled)action=L"停用";
        }catch(const std::exception&){
            text=L"无法读取有效的 Manifest V3 清单。请恢复扩展目录或移除记录。\r\n\r\n"+actual.directory.wstring();
            if(actual.enabled)action=L"停用";
            else EnableWindow(GetDlgItem(h,IDC_EXT_TOGGLE),FALSE);
        }
    }
    SetDlgItemTextW(h,IDC_EXT_DETAILS,text.c_str());
    SetDlgItemTextW(h,IDC_EXT_TOGGLE,action);
}

void Manager::refresh(HWND h,int selection) const{
    auto list=GetDlgItem(h,IDC_EXT_LIST);
    SendMessageW(list,LB_RESETCONTENT,0,0);
    for(const auto& e:entries){
        const wchar_t* state=e.unavailable?L"不可用":e.changed?L"待确认":e.enabled?L"启用":L"停用";
        wstring label=wstring(state)+L"   "+e.name;
        SendMessageW(list,LB_ADDSTRING,0,(LPARAM)label.c_str());
    }
    if(!entries.empty())SendMessageW(list,LB_SETCURSEL,std::clamp(selection,0,int(entries.size())-1),0);
    EnableWindow(GetDlgItem(h,IDC_EXT_ADD),entries.size()<limit);
    auto status=std::to_wstring(entries.size())+L" / 16    "+(pending?
        L"已保存更改。请完全退出浏览器并重新打开，使更改生效。":
        L"列表显示下次启动的设置。移除记录会保留扩展文件。");
    SetDlgItemTextW(h,IDC_EXT_STATUS,status.c_str());
    describe(h);
}

void Manager::action(HWND h,int command){
    auto next=entries;
    int index=int(SendDlgItemMessageW(h,IDC_EXT_LIST,LB_GETCURSEL,0,0));
    if(command==IDC_EXT_ADD){
        if(next.size()>=limit)throw Error("Extension limit reached");
        wchar_t name[4096]=L"manifest.json";
        OPENFILENAMEW dlg{sizeof(dlg)};
        dlg.hwndOwner=h;dlg.lpstrFile=name;dlg.nMaxFile=4096;
        dlg.lpstrFilter=L"Manifest V3\0manifest.json\0\0";
        dlg.lpstrTitle=L"选择已解压扩展的 manifest.json";
        dlg.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|OFN_FILEMUSTEXIST|OFN_DONTADDTORECENT;
        if(!GetOpenFileNameW(&dlg)){
            if(CommDlgExtendedError())throw Error("无法打开文件选择器。");
            return;
        }
        fs::path path(name);
        if(_wcsicmp(path.filename().c_str(),L"manifest.json"))throw Error("请选择扩展目录中的 manifest.json。");
        auto dir=localFolder(base,path.parent_path());
        for(size_t n=0;n<next.size();++n){
            std::error_code ec;
            if(fs::equivalent(base/next[n].directory,dir,ec)){
                refresh(h,int(n));
                MessageBoxW(h,L"该目录已经登记，请在列表中管理。",L"本地扩展",MB_OK);
                return;
            }
        }
        auto rel=dir.lexically_relative(base);
        index=int(next.size());
        next.push_back(Entry{!rel.empty() && *rel.begin()!=L".."?rel:dir});
    }
    if(index<0 || index>=int(next.size()))return;
    if(command==IDC_EXT_OPTIONS){
        selectedOptions=optionsFor(next[index]);
        if(selectedOptions.url.empty()){
            describe(h);
            throw Error("扩展选项不可用，请核对清单并重启浏览器。");
        }
        EndDialog(h,IDOK);return;
    }
    if(command==IDC_EXT_PIN){
        auto& entry=next[index];
        if(entry.actionIndex<0||entry.actionIndex>=int(actions.size()))return;
        entry.pinned=!entry.pinned;
        persist(next,false);
        actions[entry.actionIndex].pinned=entry.pinned;
        refresh(h,index);
        SetDlgItemTextW(h,IDC_EXT_STATUS,pending?
            L"已保存工具栏偏好。启用、停用和移除仍需重启。":
            L"关闭窗口后更新工具栏。隐藏的扩展仍在运行，可从主菜单打开。");
        return;
    }
    if(command==IDC_EXT_REMOVE){
        if(MessageBoxW(h,L"移除此扩展的登记记录？原目录和文件会保留。",L"移除记录",
                       MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return;
        next.erase(next.begin()+index);
    }else{
        auto& item=next[index];
        // The manifest can change between opening the dialog and pressing the button.
        Entry actual=item;
        wstring prompt;
        try{prompt=details(actual);item.unavailable=false;}
        catch(const std::exception&){
            if(!item.enabled)throw;
            item.unavailable=true;
        }
        if(item.enabled&&(item.unavailable||actual.approval==item.approval)){
            item.enabled=false;
            item.changed=false;
        }else{
            if(actual.approval!=item.approval)actual.loaded=false;
            item=std::move(actual);
            auto result=DialogBoxParamW(module(),MAKEINTRESOURCEW(IDD_APPROVE),h,approvalProc,(LPARAM)prompt.c_str());
            if(result==-1)throw Error("无法打开权限确认页。");
            if(result!=IDYES)return;
            // Recheck the manifest in case it changed while the dialog was open.
            Entry verified=item;
            inspect(verified);
            if(verified.approval!=item.approval)throw Error("确认期间清单已更改，本次没有保存。请重新检查权限。");
            item.enabled=true;
            item.changed=item.unavailable=false;
        }
    }
    persist(next);
    refresh(h,index);
}

INT_PTR CALLBACK Manager::dialogProc(HWND h,UINT m,WPARAM w,LPARAM l)try{
    if(m==WM_INITDIALOG){
        SetWindowLongPtrW(h,DWLP_USER,l);
        styleDialog(h,IDC_EXT_TITLE,IDC_EXT_ADD);
        reinterpret_cast<Manager*>(l)->refresh(h,0);
        return TRUE;
    }
    auto* self=reinterpret_cast<Manager*>(GetWindowLongPtrW(h,DWLP_USER));
    if(!self || m!=WM_COMMAND)return dialogColors(h,m,w,l);
    switch(LOWORD(w)){
    case IDOK:case IDCANCEL:EndDialog(h,0);return TRUE;
    case IDC_EXT_LIST:
        if(HIWORD(w)==LBN_SELCHANGE)self->describe(h);
        return TRUE;
    case IDC_EXT_ADD:case IDC_EXT_TOGGLE:case IDC_EXT_REMOVE:case IDC_EXT_PIN:case IDC_EXT_OPTIONS:
        if(HIWORD(w)==BN_CLICKED)self->action(h,LOWORD(w));
        return TRUE;
    }
    return FALSE;
}catch(const json::exception&){
    MessageBoxW(h,L"清单格式有误，请选择有效的 Manifest V3 扩展。",L"无法加载扩展",MB_OK|MB_ICONWARNING);
    return TRUE;
}catch(const std::exception& e){
    MessageBoxW(h,wide(e.what()).c_str(),L"无法更新扩展",MB_OK|MB_ICONWARNING);
    return TRUE;
}

Action Manager::show(HWND owner,bool ordinary){
    allowOptions=ordinary;
    selectedOptions={};
    for(auto& item:entries){
        try{
            Entry actual=item;
            inspect(actual);
            item.name=actual.name;
            item.changed=actual.approval!=item.approval;
            item.unavailable=false;
        }catch(const std::exception&){
            item.unavailable=true;
            item.changed=false;
        }
    }
    if(DialogBoxParamW(module(),MAKEINTRESOURCEW(IDD_EXTENSIONS),owner,dialogProc,(LPARAM)this)==-1)
        throw Error("无法打开扩展管理窗口。");
    return std::move(selectedOptions);
}
}
