#include "win.hpp"
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include <thread>
#ifdef MB_CEF
#include "include/cef_app.h"
#include "include/cef_client.h"
#include "include/cef_sandbox_win.h"
#include "include/cef_version_info.h"
#endif

namespace {
using namespace mb;
constexpr UINT DONE=WM_APP+1;
enum Command { Back=100,Next,Reload,Home,Tabs,Add,Remove,Address,Go,Star,Menu,Link,
               SetHome,Export,Import,Sync,Pull,Push,ZoomIn,ZoomOut,ToggleJS,Submit,Cancel,FirstBookmark=1000 };
struct Tab {
    int id{};
    unsigned seq{};
    string url,title;
#ifdef MB_CEF
    CefRefPtr<CefBrowser> web;
    bool pending=false;
#else
    std::vector<string> history,future;
    Page page;
#endif
};
struct Result {
    int id{};
    unsigned seq{};
    string url,error,notice;
    Page page;
};
HWND win{},bar{},view{},status{},links{},tabs{},panel{},endpoint{},login{},password{};
HFONT font{};
HBRUSH paper=CreateSolidBrush(RGB(243,247,250));
std::vector<Tab> pages;
int selected=0,lastId=0,workers=0,davMode=Sync;
bool quitting=false,syncing=false;
Config config;
fs::path root,file;
wstring caption;
Tab* findTab(int id){ for(auto& p:pages)if(p.id==id)return &p;return nullptr; }
Tab& current(){return pages.at(selected);}
wstring value(HWND h){
    wstring s(GetWindowTextLengthW(h)+1,0);
    GetWindowTextW(h,s.data(),int(s.size())); s.resize(wcslen(s.c_str()));return s;
}
void note(const string& s){SetWindowTextW(status,wide(s).c_str());}
void error(const string& s){MessageBoxW(win,wide(s).c_str(),caption.c_str(),MB_OK|MB_ICONWARNING);}
void layout();
void navigate(string url,bool remember=true);
void createTab(string url);
void showPage();
void tryExit();
void retitle(){
    SendMessageW(tabs,CB_RESETCONTENT,0,0);
    for(auto& p:pages){
        auto t=wide(p.title.empty()?p.url:p.title).substr(0,80);
        SendMessageW(tabs,CB_ADDSTRING,0,(LPARAM)t.c_str());
    }
    SendMessageW(tabs,CB_SETCURSEL,selected,0);
}
void updateBar(){
    SetWindowTextW(bar,wide(current().url).c_str());
    bool marked=std::find(config.bookmarks.begin(),config.bookmarks.end(),current().url)!=config.bookmarks.end();
    SetDlgItemTextW(win,Star,marked?L"★":L"☆");
    retitle();
}
#ifdef MB_CEF
class Client final : public CefClient,public CefDisplayHandler,public CefLifeSpanHandler,
                     public CefLoadHandler,public CefRequestHandler,public CefJSDialogHandler {
    int id;
public:
    explicit Client(int id):id(id){}
    CefRefPtr<CefDisplayHandler> GetDisplayHandler() override{return this;}
    CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override{return this;}
    CefRefPtr<CefLoadHandler> GetLoadHandler() override{return this;}
    CefRefPtr<CefRequestHandler> GetRequestHandler() override{return this;}
    CefRefPtr<CefJSDialogHandler> GetJSDialogHandler() override{return this;}
    bool OnBeforeUnloadDialog(CefRefPtr<CefBrowser>,const CefString&,bool,
                              CefRefPtr<CefJSDialogCallback> callback) override{
        const bool leave=MessageBoxW(win,L"此页面可能有尚未保存的内容。确定离开？",caption.c_str(),
                                      MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)==IDYES;
        if(!leave)quitting=false;
        callback->Continue(leave,CefString());
        return true;
    }
    bool OnBeforePopup(CefRefPtr<CefBrowser>,CefRefPtr<CefFrame>,int,const CefString& url,
                       const CefString&,CefLifeSpanHandler::WindowOpenDisposition,bool gesture,const CefPopupFeatures&,
                       CefWindowInfo&,CefRefPtr<CefClient>&,CefBrowserSettings&,
                       CefRefPtr<CefDictionaryValue>&,bool*) override{
        if(gesture&&!quitting&&is_url(url.ToString())){
            auto next=std::make_unique<string>(url.ToString());
            if(PostMessageW(win,WM_APP+4,0,(LPARAM)next.get()))next.release();
        }
        return true;
    }
    void OnAfterCreated(CefRefPtr<CefBrowser> b) override{
        if(auto* p=findTab(id)){
            p->web=b;p->pending=false;
            if(quitting){b->GetHost()->CloseBrowser(false);return;}
            if(p==&current()){layout();b->GetHost()->SetFocus(true);}
            else ShowWindow(b->GetHost()->GetWindowHandle(),SW_HIDE);
        } else b->GetHost()->CloseBrowser(true);
    }
    void OnAddressChange(CefRefPtr<CefBrowser>,CefRefPtr<CefFrame> f,const CefString& s) override{
        if(auto* p=findTab(id);p&&f->IsMain()){
            p->url=s.ToString();
            if(p==&current())updateBar();
        }
    }
    void OnTitleChange(CefRefPtr<CefBrowser>,const CefString& t) override{
        if(auto* p=findTab(id)){
            p->title=t.ToString();retitle();
        }
    }
    bool OnBeforeBrowse(CefRefPtr<CefBrowser>,CefRefPtr<CefFrame> f,CefRefPtr<CefRequest> r,bool,bool) override{
        return f->IsMain()&&!is_url(r->GetURL().ToString());
    }
    void OnLoadEnd(CefRefPtr<CefBrowser> b,CefRefPtr<CefFrame> f,int code) override{
        if(f->IsMain() && findTab(id)==&current()){
            b->GetHost()->SetZoomLevel(std::log(config.zoom/100.0)/std::log(1.2));
            note("HTTP "+std::to_string(code)+"   ·   Chromium");
        }
    }
    bool DoClose(CefRefPtr<CefBrowser> b) override{
        // Destroy only this child after CEF has run beforeunload. The normal
        // default posts WM_CLOSE to the top-level window, including on tab close.
        auto child=b->GetHost()->GetWindowHandle();
        return child && PostMessageW(win,WM_APP+5,id,(LPARAM)child);
    }
    void OnBeforeClose(CefRefPtr<CefBrowser> b) override{
        auto* p=findTab(id);
        if(!p||!p->web||!p->web->IsSame(b))return;
        p->web=nullptr;
        if(quitting){tryExit();return;}
        PostMessageW(win,WM_APP+2,id,0);
    }
    IMPLEMENT_REFCOUNTING(Client);
};
#endif
void showPage(){
    updateBar();
#ifdef MB_CEF
    for(auto& p:pages) if(p.web)ShowWindow(p.web->GetHost()->GetWindowHandle(),&p==&current()?SW_SHOW:SW_HIDE);
    layout();
    if(current().web)current().web->GetHost()->SetFocus(true);
#else
    auto& p=current();
    string text=p.page.text;
    string shown;
    for(char c:text){ if(c=='\n')shown+='\r';shown+=c; }
    SetWindowTextW(view,wide(shown).c_str());
    SendMessageW(links,CB_RESETCONTENT,0,0);
    size_t i=0;
    for(auto& url:p.page.links){
        auto line=wide("["+std::to_string(++i)+"] "+url);
        SendMessageW(links,CB_ADDSTRING,0,(LPARAM)line.c_str());
    }
    SendMessageW(links,CB_SETCURSEL,0,0);
    note(std::to_string(i)+" links   ·   Reader");
#endif
}
template<class F> void asyncJob(F job){
    ++workers;
    std::thread([job]{
        auto out=std::make_unique<Result>();
        try{job(*out);}catch(const std::exception& e){out->error=e.what();}
        PostMessageW(win,DONE,0,(LPARAM)out.release());
    }).detach();
}
void navigate(string url,bool remember){
    if(!is_url(url)) throw Error("Use an HTTP(S) URL");
    auto& p=current();
    note("Loading…");
#ifdef MB_CEF
    if(p.web){p.web->GetMainFrame()->LoadURL(url);return;}
    if(p.pending)return;
    p.url=url;
    CefWindowInfo info;
    info.SetAsChild(win,CefRect(0,96,900,500));
    info.runtime_style=CEF_RUNTIME_STYLE_ALLOY;
    CefBrowserSettings opts;
    opts.javascript=config.javascript?STATE_ENABLED:STATE_DISABLED;
    p.pending=CefBrowserHost::CreateBrowser(info,new Client(p.id),url,opts,nullptr,nullptr);
    if(!p.pending) throw Error("Cannot create browser");
#else
    if(workers>=12)throw Error("Too many active page requests");
    if(remember&&!p.url.empty()&&p.url!=url){p.history.push_back(p.url);p.future.clear();}
    p.url=url;p.title="";p.page={};
    int id=p.id;
    unsigned seq=++p.seq;
    asyncJob([id,seq,url](Result& out){
        out.id=id;out.seq=seq;
        auto r=transfer({url});
        if(r.code<200||r.code>=300) throw Error("HTTP "+std::to_string(r.code));
        out.url=r.url;out.page=render(r.url,r.body);
    });
#endif
    updateBar();
}
void createTab(string url){
    if(pages.size()>=64) throw Error("64 tabs open");
    int previous=selected;
    pages.push_back(Tab{++lastId});selected=int(pages.size())-1;
    try{navigate(url);}catch(...){pages.pop_back();selected=previous;throw;}
    showPage();
}
void eraseTab(int id){
    auto p=findTab(id);if(!p)return;
    if(pages.size()==1){PostMessageW(win,WM_CLOSE,0,0);return;}
    int i=int(p-pages.data());pages.erase(pages.begin()+i);
    if(i<selected||selected>=int(pages.size()))--selected;
    showPage();
}
void tryExit(){
    if(!quitting||workers)return;
#ifdef MB_CEF
    for(auto& p:pages) if(p.pending||p.web)return;
#endif
    PostMessageW(win,WM_APP+3,0,0);
}
HWND widget(HWND parent,const wchar_t* kind,int id,const wchar_t* title,DWORD style,int x,int y,int w,int h){
    HWND hnd=CreateWindowExW(0,kind,title,WS_CHILD|WS_VISIBLE|style,x,y,w,h,parent,(HMENU)(INT_PTR)id,GetModuleHandleW(nullptr),nullptr);
    SendMessageW(hnd,WM_SETFONT,(WPARAM)font,TRUE);
    return hnd;
}
void layout(){
    if(!win)return;
    RECT r{};GetClientRect(win,&r);
    int w=r.right,h=r.bottom;
    MoveWindow(tabs,16,10,w-124,420,TRUE);
    MoveWindow(GetDlgItem(win,Add),w-100,8,38,30,TRUE);
    MoveWindow(GetDlgItem(win,Remove),w-54,8,38,30,TRUE);
    MoveWindow(bar,184,51,w-352,30,TRUE);
    MoveWindow(GetDlgItem(win,Go),w-160,46,58,35,TRUE);
    MoveWindow(GetDlgItem(win,Star),w-96,46,36,35,TRUE);
    MoveWindow(GetDlgItem(win,Menu),w-54,46,38,35,TRUE);
    MoveWindow(status,16,h-27,w-32,22,TRUE);
#ifdef MB_CEF
    if(!pages.empty()&&current().web)
        MoveWindow(current().web->GetHost()->GetWindowHandle(),0,92,w,h-124,TRUE);
#else
    MoveWindow(view,16,92,w-32,h-166,TRUE);
    MoveWindow(links,16,h-68,w-32,390,TRUE);
#endif
}
void settingsMenu(){
    HMENU popup=CreatePopupMenu();
    auto item=[&](int id,const wchar_t* label){AppendMenuW(popup,MF_STRING,id,label);};
    item(SetHome,L"将当前页设为首页");
#ifdef MB_CEF
    item(ZoomIn,L"放大网页");item(ZoomOut,L"缩小网页");
    item(ToggleJS,config.javascript?L"关闭 JavaScript（新标签生效）":L"允许 JavaScript（新标签生效）");
#endif
    item(Import,L"导入配置…");item(Export,L"导出配置…");
    item(Sync,L"WebDAV · 同步…");item(Pull,L"WebDAV · 采用远端…");item(Push,L"WebDAV · 采用本机…");
    if(!config.bookmarks.empty())AppendMenuW(popup,MF_SEPARATOR,0,nullptr);
    int n=FirstBookmark;
    for(auto& b:config.bookmarks)item(n++,wide(b).substr(0,80).c_str());
    RECT r{};GetWindowRect(GetDlgItem(win,Menu),&r);
    TrackPopupMenu(popup,TPM_RIGHTALIGN,r.right,r.bottom,0,win,nullptr);
    DestroyMenu(popup);
}
void importExport(bool importing){
    wchar_t name[4096]=L"mybrowser.json";
    OPENFILENAMEW dlg{sizeof(dlg)};
    dlg.hwndOwner=win;dlg.lpstrFile=name;dlg.nMaxFile=4096;
    dlg.lpstrDefExt=L"json";dlg.lpstrFilter=L"JSON\0*.json\0\0";
    dlg.Flags=OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(importing?OFN_FILEMUSTEXIST:OFN_OVERWRITEPROMPT);
    if(importing&&GetOpenFileNameW(&dlg)){
        auto next=Config::parse(read(name));save(file,next.dump());config=next;updateBar();note("已导入配置");
    }else if(!importing&&GetSaveFileNameW(&dlg)){save(name,config.dump());note("已导出配置");}
}
void dav(int mode){
    if(panel){SetForegroundWindow(panel);return;}
    davMode=mode;
    RECT r;GetWindowRect(win,&r);
    panel=CreateWindowW(L"MBSettings",mode==Sync?L"WebDAV · 同步配置":mode==Pull?L"采用远端配置":L"采用本机配置",
        WS_CAPTION|WS_SYSMENU|WS_POPUP,r.left+100,r.top+100,510,292,win,nullptr,GetModuleHandleW(nullptr),nullptr);
    widget(panel,L"STATIC",0,L"HTTPS 文件地址",0,18,12,315,22);
    endpoint=widget(panel,L"EDIT",0,L"",WS_BORDER|ES_AUTOHSCROLL,18,38,456,30);
    widget(panel,L"STATIC",0,L"用户名",0,18,80,180,22);
    widget(panel,L"STATIC",0,L"应用密码",0,252,80,180,22);
    login=widget(panel,L"EDIT",0,L"",WS_BORDER|ES_AUTOHSCROLL,18,106,222,30);
    password=widget(panel,L"EDIT",0,L"",WS_BORDER|ES_AUTOHSCROLL|ES_PASSWORD,252,106,222,30);
    widget(panel,L"STATIC",0,L"不保存密码。手动采用一端时会替换另一端配置。",0,18,151,460,24);
    widget(panel,L"BUTTON",Cancel,L"取消",0,250,195,104,34);
    widget(panel,L"BUTTON",Submit,L"确认",BS_DEFPUSHBUTTON,366,195,108,34);
    EnableWindow(win,FALSE);ShowWindow(panel,SW_SHOW);SetFocus(endpoint);
}
LRESULT CALLBACK settingsProc(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_CLOSE || (m==WM_COMMAND && (LOWORD(w)==Cancel||LOWORD(w)==Submit))){
        if(m==WM_COMMAND&&LOWORD(w)==Submit){
            auto url=utf8(value(endpoint));
            Credentials auth{utf8(value(login)),utf8(value(password))};
            string mode=davMode==Sync?"sync":davMode==Pull?"pull":"push";
            syncing=true;note("WebDAV…");
            asyncJob([url,auth,mode](Result& out){out.notice=sync(file,mode,url,auth);});
        }
        EnableWindow(win,TRUE);DestroyWindow(h);panel=nullptr;SetForegroundWindow(win);return 0;
    }
    return DefWindowProcW(h,m,w,l);
}
void command(int id,int change){
    if(quitting||pages.empty())return;
    auto& p=current();
    if(id==Tabs&&change==CBN_SELCHANGE){selected=int(SendMessageW(tabs,CB_GETCURSEL,0,0));showPage();}
    else if(id==Go)navigate(address(utf8(value(bar))));
    else if(id==Home)navigate(config.home);
    else if(id==Add)createTab(config.home);
    else if(id==Menu)settingsMenu();
    else if(id==Remove){
#ifdef MB_CEF
        if(p.web){p.web->GetHost()->CloseBrowser(false);return;}
        if(p.pending)return;
#endif
        eraseTab(p.id);
    }
#ifdef MB_CEF
    else if(id==Back && p.web)p.web->GoBack();
    else if(id==Next && p.web)p.web->GoForward();
    else if(id==Reload && p.web)p.web->Reload();
#else
    else if(id==Reload)navigate(p.url,false);
    else if(id==Back||id==Next){
        auto& from=id==Back?p.history:p.future;
        auto& to=id==Back?p.future:p.history;
        if(!from.empty()){to.push_back(p.url);auto url=from.back();from.pop_back();navigate(url,false);}
    }
    else if(id==Link && change==CBN_SELENDOK){
        size_t i=SendMessageW(links,CB_GETCURSEL,0,0);
        if(i<p.page.links.size())navigate(p.page.links[i]);
    }
#endif
    else if(id>=FirstBookmark&&size_t(id-FirstBookmark)<config.bookmarks.size())navigate(config.bookmarks[id-FirstBookmark]);
    else if(syncing)return;
    else if(id==Import||id==Export)importExport(id==Import);
    else if(id==Sync||id==Pull||id==Push)dav(id);
    else if(id==SetHome||id==Star||id==ZoomIn||id==ZoomOut||id==ToggleJS){
        auto updated=config;
        if(id==SetHome){if(!is_url(p.url))return;updated.home=p.url;}
        if(id==Star)updated.toggle(p.url);
        if(id==ToggleJS)updated.javascript=!updated.javascript;
        if(id==ZoomIn||id==ZoomOut)updated.zoom=std::clamp(config.zoom+(id==ZoomIn?10:-10),50,200);
        save(file,updated.dump());config=updated;updateBar();note("已保存配置");
#ifdef MB_CEF
        if(p.web)p.web->GetHost()->SetZoomLevel(std::log(config.zoom/100.0)/std::log(1.2));
#endif
    }
}
LRESULT CALLBACK editProc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){
    if(m==WM_KEYDOWN&&w==VK_RETURN){PostMessageW(win,WM_COMMAND,Go,0);return 0;}
    return DefSubclassProc(h,m,w,l);
}
LRESULT CALLBACK windowProc(HWND h,UINT m,WPARAM w,LPARAM l)try{
    switch(m){
    case WM_GETMINMAXINFO: ((MINMAXINFO*)l)->ptMinTrackSize={640,420};return 0;
    case WM_SIZE:layout();return 0;
    case WM_CTLCOLORSTATIC:
        SetBkColor((HDC)w,RGB(243,247,250));SetTextColor((HDC)w,RGB(35,60,76));return (LRESULT)paper;
    case WM_COMMAND:command(LOWORD(w),HIWORD(w));return 0;
    case DONE:{
        std::unique_ptr<Result> r((Result*)l);
        --workers;
        if(quitting){tryExit();return 0;}
        if(!r->id){
            syncing=false;
            if(!r->error.empty())error(r->error);
            else {config=load(file);updateBar();note("WebDAV · "+r->notice);}
        }
#ifndef MB_CEF
        else if(auto* p=findTab(r->id);p && p->seq==r->seq){
            if(r->error.empty()){p->url=r->url;p->page=std::move(r->page);p->title=p->page.title;}
            else p->page.text=r->error;
            if(p==&current())showPage();else retitle();
        }
#endif
        return 0;}
    case WM_APP+2:if(!quitting)eraseTab(int(w));return 0;
    case WM_APP+3:if(quitting)DestroyWindow(h);return 0;
    case WM_APP+4:{
        std::unique_ptr<string> target((string*)l);
        if(!quitting)createTab(*target);
        return 0;}
#ifdef MB_CEF
    case WM_APP+5:{
        auto* p=findTab(int(w));
        HWND child=(HWND)l;
        if(p&&p->web&&p->web->GetHost()->GetWindowHandle()==child&&IsChild(win,child))
            DestroyWindow(child);
        return 0;}
#endif
    case WM_CLOSE:
        if(quitting)return 0;
        quitting=true;
#ifdef MB_CEF
        for(auto& p:pages){
            if(!quitting)break;
            if(p.web)p.web->GetHost()->CloseBrowser(false);
        }
#endif
        tryExit();return 0;
    case WM_DESTROY:
#ifdef MB_CEF
        CefQuitMessageLoop();
#else
        PostQuitMessage(0);
#endif
        return 0;
    }
    return DefWindowProcW(h,m,w,l);
}catch(const std::exception& e){error(e.what());return 0;}
int run(HINSTANCE instance){
    config=load(file);
    font=CreateFontW(-17,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
    WNDCLASSW cls{};
    cls.hInstance=instance;cls.lpfnWndProc=windowProc;cls.hbrBackground=paper;
    cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);cls.lpszClassName=L"MyNewBrowser";RegisterClassW(&cls);
    cls.lpszClassName=L"MBSettings";cls.lpfnWndProc=settingsProc;RegisterClassW(&cls);
    caption=L"My New Browser   "+wide(version());
#ifndef MB_CEF
    caption+=L"   ·   Reader";
#endif
    win=CreateWindowW(L"MyNewBrowser",caption.c_str(),WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
        CW_USEDEFAULT,CW_USEDEFAULT,1140,780,nullptr,nullptr,instance,nullptr);
    if(!win)throw Error("Cannot create window");
    tabs=widget(win,L"COMBOBOX",Tabs,L"",CBS_DROPDOWNLIST|WS_VSCROLL,0,0,0,0);
    auto button=[](int id,const wchar_t* label,int x=0){
        widget(win,L"BUTTON",id,label,BS_FLAT,x,46,38,35);
    };
    button(Add,L"＋");button(Remove,L"×");
    button(Back,L"←",16);button(Next,L"→",57);button(Reload,L"↻",98);button(Home,L"⌂",139);
    button(Go,L"前往");button(Star,L"☆");button(Menu,L"☰");
    bar=widget(win,L"EDIT",Address,L"",ES_AUTOHSCROLL|WS_TABSTOP,0,0,0,0);
    SetWindowSubclass(bar,editProc,1,0);
    status=widget(win,L"STATIC",0,L"",SS_LEFT,0,0,0,0);
#ifndef MB_CEF
    view=widget(win,L"EDIT",0,L"",ES_READONLY|ES_MULTILINE|WS_VSCROLL|ES_AUTOVSCROLL,0,0,0,0);
    links=widget(win,L"COMBOBOX",Link,L"",CBS_DROPDOWNLIST|WS_VSCROLL,0,0,0,0);
#endif
    layout();ShowWindow(win,SW_SHOW);
    createTab(config.home);
#ifdef MB_CEF
    CefRunMessageLoop();
#else
    MSG msg;
    while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
#endif
    DeleteObject(font);DeleteObject(paper);
    return 0;
}
void paths(){
    wchar_t path[32768]={};GetModuleFileNameW(nullptr,path,32768);
    root=fs::path(path).parent_path()/L"data";file=root/L"settings.json";
}
}
#ifdef MB_CEF
CEF_BOOTSTRAP_EXPORT int RunWinMain(HINSTANCE h,LPWSTR,int,void* sandbox,cef_version_info_t*)try{
    CefMainArgs args(h);
    int code=CefExecuteProcess(args,nullptr,sandbox);
    if(code>=0)return code;
    if(!sandbox)return 2;
    paths();
    CefSettings settings;
    CefString(&settings.root_cache_path)=(root/L"chromium").wstring();
    CefString(&settings.cache_path)=(root/L"chromium"/L"default").wstring();
    settings.command_line_args_disabled=true;
    if(!CefInitialize(args,settings,nullptr,sandbox))return CefGetExitCode();
    int statusCode=run(h);
    CefShutdown();
    return statusCode;
#else
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,PWSTR,int)try{
    SetProcessDPIAware();paths();return run(h);
#endif
}catch(const std::exception& e){error(e.what());return 1;}
