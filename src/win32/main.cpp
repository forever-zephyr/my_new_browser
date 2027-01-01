#include "win.hpp"
#include "activity.hpp"
#include "desktop.hpp"
#include "profile.hpp"
#include "library_resource.h"
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <algorithm>
#include <cmath>
#include <memory>
#include <thread>
#ifdef MB_CEF
#include "cef_files.hpp"
#include "extensions.hpp"
#include "extensions_resource.h"
#include <fstream>
#include "include/cef_app.h"
#include "include/cef_client.h"
#include "include/cef_image.h"
#include "include/cef_request_context.h"
#include "include/cef_task_manager.h"
#include "include/cef_sandbox_win.h"
#include "include/cef_version_info.h"
#endif

extern "C" IMAGE_DOS_HEADER __ImageBase;
namespace {
using namespace mb;
constexpr UINT DONE=WM_APP+1,SubmitEdit=WM_APP+5,SubmitNew=WM_APP+13,SelectTabId=WM_APP+14;
enum Command { Back=100,Next,Reload,Home,Tabs,Add,Remove,Address,Go,Star,Menu,Link,
               SetHome,Export,Import,Sync,Pull,Push,ZoomIn,ZoomOut,ToggleJS,Submit,Cancel,TabList,SearchBox,StartHome,Saved,
               PrevTab,NextTab,SearchSubmit,FocusAddress,Extensions,Manage,Downloads,History,Reopen,ThemeLight,ThemeDark,SleepTabs,UpdateNow,UpdateAuto,ResetZoom,StopPage,FindPage,FindNextPage,FindPreviousPage,SearchTabs,Customize,ToggleBookmarks,ResourceView,ActionFirst=150,Preferences=170,PrivateTab,NormalTab,SiteAccess,SleepOlder,BackupProfile,RestoreProfile,ImportChrome,MovePrevious,MoveNext,SelectAt=200,CloseAt=300,SiteFirst=610,BookmarkFirst=620 };
struct Tab {
    int id{};
    unsigned seq{};
    ULONGLONG lastViewed{},backgroundSince{};
    string url,title;
    wstring draft,typed;
    bool sleeping=false,pinned=false,editing=false,loading=false,deferred=false,temporary=false;
    DWORD selectionStart{},selectionEnd{};
#ifdef MB_CEF
    CefRefPtr<CefBrowser> web;
    CefRefPtr<CefRequestContext> context;
    bool pending=false,discarding=false,muted=false;
    bool automaticClose=false,mediaAccess=false,interactive=false;
    string queued,iconUrl;
    extensions::Bitmap icon;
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
HWND win{},search{},bar{},view{},status{},links{},tabs{},panel{},endpoint{},login{},password{};
HFONT font{};
HBRUSH paper{};
std::vector<Tab> pages;
ULONGLONG viewSequence{};
int selected=0,lastId=0,workers=0,davMode=Sync;
bool quitting=false,syncing=false;
Config config;
Desktop desktop;
fs::path root,file;
wstring caption;
Tab* findTab(int id){ for(auto& p:pages)if(p.id==id)return &p;return nullptr; }
Tab& current(){return pages.at(selected);}
wstring value(HWND h){
    wstring s(GetWindowTextLengthW(h)+1,0);
    GetWindowTextW(h,s.data(),int(s.size())); s.resize(wcslen(s.c_str()));return s;
}
void note(const string& s);
void error(const string& s){MessageBoxW(win,wide(s).c_str(),caption.c_str(),MB_OK|MB_ICONWARNING);}
void layout();
void navigate(string url,bool remember=true);
void createTab(string url,bool background=false,bool temporary=false,int afterId=0);
void tabMenu(int id,POINT point);
void moveTab(int from,int to);
void resetAddress();
void rememberSelection();
void showPage();
void tryExit();
#ifdef MB_CEF
extensions::Manager extensionManager;
// Only a pristine, argument-free first launch can enter this state. Until
// Chromium starts, the window owns blank tabs and native edit controls only.
bool nativeOnly=false;
MSG firstCommand{};
bool deferFirstCommand(UINT message,WPARAM w,LPARAM l){
    if(!nativeOnly)return false;
    if(message==WM_COMMAND){
        int id=LOWORD(w);
        if(id==Address||id==SearchBox||id==FocusAddress||id==Add||id==Remove||
           id==NextTab||id==PrevTab||id==MovePrevious||id==MoveNext||
           (id>=SelectAt&&id<CloseAt+64))return false;
    }else if(message==SubmitEdit||message==SubmitNew){
        auto input=reinterpret_cast<HWND>(l);
        if((input!=bar&&input!=search)||pages.empty()||current().id!=int(w))return true;
        if(value(input).find_first_not_of(L" \t\r\n　")==wstring::npos){SetFocus(input);return true;}
    }else return false;
    if(!firstCommand.message){
        firstCommand={win,message,w,l};
        // Wake GetMessage even for synchronous SendMessage from a native control.
        PostMessageW(win,WM_NULL,0,0);
    }
    return true;
}
// Host-only diagnostics keep Chromium's production logging level and never record URLs.
void checkpoint(const char* stage,int tab=0,ULONGLONG when=0){
    static const bool enabled=GetEnvironmentVariableW(L"MB_STARTUP_TRACE",nullptr,0)>0||
                              GetEnvironmentVariableW(L"MB_CEF_TEST_LOG",nullptr,0)>0;
    if(!enabled)return;
    std::ofstream log(root.parent_path()/L"startup.log",std::ios::app);
    log<<(when?when:GetTickCount64())<<" "<<stage;
    if(tab)log<<" tab="<<tab;
    log<<"\n";
}
#endif
namespace suggestions { void hide(); bool key(int); }
int toolbarInset{};
void bookmarksChanged();
void scheduleSleep(bool restart=false);
#include "toolbar.inl"
int pageTop(){return px(desktop.bookmarkBar?126:94);}
#include "find.inl"
constexpr UINT_PTR StatusTimer=25;
void note(const string& s){
    if(!status)return;
    KillTimer(win,StatusTimer);
    if(s.empty()){ShowWindow(status,SW_HIDE);return;}
    auto line=wide(s);
    SetWindowTextW(status,line.c_str());
    RECT r{};GetClientRect(win,&r);
    auto dc=GetDC(status);
    auto old=SelectObject(dc,smallFont);
    SIZE size{};GetTextExtentPoint32W(dc,line.c_str(),int(line.size()),&size);
    SelectObject(dc,old);ReleaseDC(status,dc);
    int bottom=r.bottom-(links&&IsWindowVisible(links)?px(46):0);
    SetWindowPos(status,HWND_TOP,0,bottom-px(24),std::min(int(r.right),int(size.cx)+px(22)),px(24),
                 SWP_NOACTIVATE|SWP_SHOWWINDOW);
    SetTimer(win,StatusTimer,3500,nullptr);
}
void retitle(){
    InvalidateRect(tabs,nullptr,FALSE);
}
bool writingBar=false;
int displayedId{};
void rememberSelection(){
    if(auto t=findTab(displayedId);t&&t->editing)
        SendMessageW(bar,EM_GETSEL,(WPARAM)&t->selectionStart,(LPARAM)&t->selectionEnd);
}
void resetAddress(){
    suggestions::hide();
    current().editing=false;current().typed.clear();
}
void updateBar(){
    auto& tab=current();
    bool changed=displayedId!=tab.id;
    if(changed){suggestions::hide();rememberSelection();}
    if(changed||!tab.editing){
        displayedId=tab.id;
        auto text=tab.editing?tab.typed:wide(tab.url);
        writingBar=true;
        if(value(bar)!=text)SetWindowTextW(bar,text.c_str());
        if(tab.editing)SendMessageW(bar,EM_SETSEL,tab.selectionStart,tab.selectionEnd);
        writingBar=false;
    }
    marked=std::find(config.bookmarks.begin(),config.bookmarks.end(),current().url)!=config.bookmarks.end();
    InvalidateRect(GetDlgItem(win,Star),nullptr,FALSE);
    retitle();
}
#include "sites.inl"
#include "library.inl"
#include "omnibox.inl"
#include "update_menu.inl"
#ifdef MB_CEF
#include "popup.inl"
#include "downloads.inl"
#include "navigation.inl"
class BrowserApp final : public CefApp {
    const wstring folders;
    const bool reuseSites;
public:
    BrowserApp(wstring paths,bool reuse):folders(std::move(paths)),reuseSites(reuse){}
    void OnBeforeCommandLineProcessing(const CefString& type,CefRefPtr<CefCommandLine> cmd) override{
        if(!type.empty())return;
        // Unbranded Chromium otherwise enables the upstream field trial test suite.
        cmd->AppendSwitch("disable-field-trial-config");
        // This portable host has no consumer for Chromium's sampled heap reports.
        auto disabled=cmd->GetSwitchValue("disable-features").ToString();
        if(!disabled.empty())disabled+=",";
        disabled+="HeapProfilerReporting";
        // Leave Chromium's frame limit, memory checks and process locks intact.
        if(reuseSites)disabled+=",ProcessPerSiteForDSE";
        cmd->AppendSwitchWithValue("disable-features",disabled);
        if(!folders.empty())cmd->AppendSwitchWithValue("load-extension",CefString(folders));
    }
    IMPLEMENT_REFCOUNTING(BrowserApp);
};
void hideBackgroundWindow(const Tab& tab){
    if(quitting||pages.empty()||&tab==&current()||!tab.web)return;
    auto host=tab.web->GetHost();
    auto h=host?host->GetWindowHandle():nullptr;
    if(h&&(GetWindowLongPtrW(h,GWL_STYLE)&WS_VISIBLE))ShowWindow(h,SW_HIDE);
}
CefRect webBounds(){
    RECT r{};GetClientRect(win,&r);
    int top=pageTop();
    return CefRect(0,top,std::max(1,int(r.right)),std::max(1,int(r.bottom)-top));
}
void fitWeb(HWND child){
    auto bounds=webBounds();
    RECT actual{};
    if(GetWindowRect(child,&actual)){
        MapWindowPoints(nullptr,win,reinterpret_cast<POINT*>(&actual),2);
        if(actual.left==bounds.x&&actual.top==bounds.y&&
           actual.right==bounds.x+bounds.width&&actual.bottom==bounds.y+bounds.height)return;
    }
    MoveWindow(child,bounds.x,bounds.y,bounds.width,bounds.height,TRUE);
}
void attachWeb(Tab& p){
    auto host=p.web?p.web->GetHost():nullptr;
    HWND child=host?host->GetWindowHandle():nullptr;
    if(child!=visibleWeb){
        if(visibleWeb&&IsWindow(visibleWeb))ShowWindow(visibleWeb,SW_HIDE);
        visibleWeb=child;
        if(child)ShowWindow(child,SW_SHOW);
    }
    EnableWindow(GetDlgItem(win,Back),p.web&&p.web->CanGoBack());
    EnableWindow(GetDlgItem(win,Next),p.web&&p.web->CanGoForward());
    if(host&&!(p.editing&&GetFocus()==bar)&&!inpage::strip)host->SetFocus(true);
}
class Client final : public CefClient,public CefFocusHandler,public CefDisplayHandler,public CefLifeSpanHandler,
                     public CefFindHandler,public CefKeyboardHandler,public CefLoadHandler,public CefRequestHandler,public CefJSDialogHandler {
    int id;
public:
    explicit Client(int id):id(id){}
    CefRefPtr<CefFocusHandler> GetFocusHandler() override{return this;}
    bool OnSetFocus(CefRefPtr<CefBrowser>,FocusSource source) override{
        return quitting||pages.empty()||current().id!=id||
               (source==FOCUS_SOURCE_NAVIGATION&&GetFocus()==bar&&current().editing);
    }
    CefRefPtr<CefFindHandler> GetFindHandler() override{return this;}
    void OnFindResult(CefRefPtr<CefBrowser>,int,int count,const CefRect&,int ordinal,bool final) override{
        if(final||ordinal>0)inpage::result(id,ordinal,count);
    }
    void OnStatusMessage(CefRefPtr<CefBrowser>,const CefString& message) override{
        if(!quitting&&!pages.empty()&&findTab(id)==&current()){
            auto url=message.ToString();
            if(is_url(url))note(url);
            else if(url.empty()&&is_url(utf8(value(status))))note("");
        }
    }
    CefRefPtr<CefDownloadHandler> GetDownloadHandler() override{return downloads;}
    CefRefPtr<CefDisplayHandler> GetDisplayHandler() override{return this;}
    CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override{return this;}
    CefRefPtr<CefLoadHandler> GetLoadHandler() override{return this;}
    CefRefPtr<CefRequestHandler> GetRequestHandler() override{return this;}
    CefRefPtr<CefJSDialogHandler> GetJSDialogHandler() override{return this;}
    CefRefPtr<CefKeyboardHandler> GetKeyboardHandler() override{return this;}
    bool OnPreKeyEvent(CefRefPtr<CefBrowser>,const CefKeyEvent& event,CefEventHandle,bool*) override{
        if(event.type!=KEYEVENT_RAWKEYDOWN)return false;
        // Be conservative with pages that might contain edited form fields.
        if(event.focus_on_editable_field)if(auto p=findTab(id))p->interactive=true;
        if(event.windows_key_code==VK_ESCAPE&&inpage::owner==id&&
           !(event.modifiers&(EVENTFLAG_SHIFT_DOWN|EVENTFLAG_CONTROL_DOWN|EVENTFLAG_ALT_DOWN))){
            inpage::dismiss(true);return true;
        }
        int id=shortcut(event.windows_key_code,event.modifiers&EVENTFLAG_CONTROL_DOWN,
                        event.modifiers&EVENTFLAG_SHIFT_DOWN,event.modifiers&EVENTFLAG_ALT_DOWN);
        if(!id)return false;
        PostMessageW(win,WM_COMMAND,id,0);return true;
    }
    bool OnBeforeUnloadDialog(CefRefPtr<CefBrowser>,const CefString&,bool,
                              CefRefPtr<CefJSDialogCallback> callback) override{
        if(auto p=findTab(id);p&&p->automaticClose){
            p->automaticClose=false;p->discarding=false;p->interactive=true;
            callback->Continue(false,CefString());
            if(quitting)PostMessageW(win,WM_APP+9,0,0);
            return true;
        }
        const bool leave=MessageBoxW(win,L"此页面可能有尚未保存的内容。确定离开？",caption.c_str(),
                                      MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)==IDYES;
        if(!leave){
            if(quitting){
                closingId=0;quitting=false;
                PostMessageW(win,WM_APP+8,0,0);
            }
            if(auto p=findTab(id))p->discarding=false;
        }
        callback->Continue(leave,CefString());
        return true;
    }
    bool OnBeforePopup(CefRefPtr<CefBrowser>,CefRefPtr<CefFrame>,int,const CefString& url,
                       const CefString&,CefLifeSpanHandler::WindowOpenDisposition disposition,bool gesture,const CefPopupFeatures&,
                       CefWindowInfo&,CefRefPtr<CefClient>&,CefBrowserSettings&,
                       CefRefPtr<CefDictionaryValue>&,bool*) override{
        return routeLink(id,url,disposition,gesture);
    }
    bool OnOpenURLFromTab(CefRefPtr<CefBrowser>,CefRefPtr<CefFrame>,const CefString& url,
                          CefRequestHandler::WindowOpenDisposition disposition,bool gesture) override{
        if(disposition==CEF_WOD_CURRENT_TAB)return !is_url(url.ToString());
        return routeLink(id,url,disposition,gesture);
    }
    void OnMediaAccessChange(CefRefPtr<CefBrowser>,bool video,bool audio) override{
        if(auto p=findTab(id))p->mediaAccess=video||audio;
    }
    void OnFaviconURLChange(CefRefPtr<CefBrowser> b,const std::vector<CefString>& icons) override{
        auto p=findTab(id);
        if(!p||quitting||p->sleeping||siteOf(p->url).empty())return;
        for(auto& icon:icons){
            auto path=icon.ToString();
            auto origin=siteOf(p->url);
            // Chromium already probes this implicit path even if a page declares no icon.
            if(siteOf(path)!=origin||path==origin+"/favicon.ico")continue;
            if(path!=p->iconUrl){
                p->iconUrl=path;
                b->GetHost()->DownloadImage(icon,true,32,false,new Favicon(id,path));
            }
            return;
        }
    }
    void OnLoadingStateChange(CefRefPtr<CefBrowser>,bool loading,bool back,bool forward) override{
        if(auto p=findTab(id)){
            p->loading=loading;
            // Chrome runtime may show its widget after OnAfterCreated returns.
            if(p!=&current())hideBackgroundWindow(*p);
            if(p==&current()){
                EnableWindow(GetDlgItem(win,Back),back);EnableWindow(GetDlgItem(win,Next),forward);
                InvalidateRect(GetDlgItem(win,Reload),nullptr,FALSE);
            }
            retitle();
        }
    }
    void OnAfterCreated(CefRefPtr<CefBrowser> b) override{
        if(auto* p=findTab(id)){
            checkpoint("created",id);
            p->web=b;p->pending=false;
            if(quitting){PostMessageW(win,WM_APP+9,0,0);return;}
            if(p->muted)b->GetHost()->SetAudioMuted(true);
            if(!p->queued.empty()){
                auto pending=std::move(p->queued);p->queued.clear();
                if(auto frame=b->GetMainFrame())frame->LoadURL(pending);
            }
            if(p==&current()){
                // The tab was already selected and laid out when navigation began.
                // Recheck the viewport in case the user resized during creation.
                if(!IsIconic(win))fitWeb(b->GetHost()->GetWindowHandle());
                attachWeb(*p);
                retitle();
            }
            else{
                ShowWindow(b->GetHost()->GetWindowHandle(),SW_HIDE);
                PostMessageW(win,WM_APP+12,id,0);
            }
        } else b->GetHost()->CloseBrowser(true);
    }
    void OnAddressChange(CefRefPtr<CefBrowser>,CefRefPtr<CefFrame> f,const CefString& s) override{
        if(auto* p=findTab(id);p&&f->IsMain()){
            if(siteOf(p->url)!=siteOf(s.ToString())){
                p->iconUrl.clear();p->icon={};
            }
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
        if(f->IsMain()){
            checkpoint("before browse",id);
            if(r->GetMethod().ToString()!="GET")if(auto p=findTab(id))p->interactive=true;
        }
        return f->IsMain()&&!is_url(r->GetURL().ToString());
    }
    void OnLoadStart(CefRefPtr<CefBrowser>,CefRefPtr<CefFrame> frame,CefLoadHandler::TransitionType) override{
        if(frame&&frame->IsMain())checkpoint("load started",id);
    }
    void OnLoadError(CefRefPtr<CefBrowser>,CefRefPtr<CefFrame> frame,CefLoadHandler::ErrorCode,
                     const CefString&,const CefString&) override{
        if(frame&&frame->IsMain())checkpoint("load failed",id);
    }
    void OnRenderProcessTerminated(CefRefPtr<CefBrowser>,TerminationStatus status,int code,
                                   const CefString& message) override{
        checkpoint("renderer stopped",id);
        if(GetEnvironmentVariableW(L"MB_CEF_TEST_LOG",nullptr,0)>0){
            std::ofstream log(root.parent_path()/L"renderer.log",std::ios::app);
            log<<"Renderer error: "<<status<<" "<<code<<" "<<message.ToString()<<"\n";
        }
        if(!pages.empty()&&findTab(id)==&current())note("Renderer stopped: "+message.ToString());
    }
    void OnLoadEnd(CefRefPtr<CefBrowser> b,CefRefPtr<CefFrame> f,int code) override{
        if(f&&f->IsMain())checkpoint("load ended",id);
        if(auto tab=findTab(id);tab&&!tab->temporary&&f&&f->IsMain()&&code>=200&&code<400)visit(f->GetURL().ToString());
        if(f && f->IsMain() && !pages.empty() && findTab(id)==&current()){
            b->GetHost()->SetZoomLevel(std::log(config.zoom/100.0)/std::log(1.2));
            note("HTTP "+std::to_string(code)+"   ·   Chromium");
        }
    }
    void OnBeforeClose(CefRefPtr<CefBrowser> b) override{
        auto* p=findTab(id);
        if(!p||!p->web||!p->web->IsSame(b))return;
        if(visibleWeb==b->GetHost()->GetWindowHandle())visibleWeb=nullptr;
        p->web=nullptr;
        p->automaticClose=false;p->mediaAccess=false;p->interactive=false;
        p->loading=false;
        if(quitting){
            if(closingId==id)closingId=0;
            p->discarding=false;p->sleeping=is_url(p->url);
            PostMessageW(win,WM_APP+9,0,0);return;
        }
        if(p->discarding){
            p->discarding=false;p->sleeping=true;
            PostMessageW(win,WM_APP+7,id,0);
        }else PostMessageW(win,WM_APP+2,id,0);
    }
    IMPLEMENT_REFCOUNTING(Client);
};
#endif
void markViewed(){
    if(!current().temporary&&!current().url.empty())current().lastViewed=++viewSequence;
}
void showPage(){
    static int previous=0;
    if(previous!=current().id){
        if(auto p=findTab(previous))p->backgroundSince=GetTickCount64();
        current().backgroundSince=0;
        previous=current().id;
    }
    markViewed();
    if(inpage::strip&&inpage::owner!=current().id)inpage::dismiss(false);
    if(current().sleeping){
        auto url=current().url;
        current().sleeping=false;
        try{navigate(url,false);current().deferred=false;}catch(...){current().sleeping=true;current().url=url;throw;}
    }
    scheduleSleep();
    if(activity.restore)queueActivity();
#ifdef MB_CEF
    EnableWindow(GetDlgItem(win,Star),!current().temporary);
#endif
    updateBar();
    InvalidateRect(GetDlgItem(win,Reload),nullptr,FALSE);
    const auto draft=current().draft;
    SetWindowTextW(search,draft.c_str());
    layout();
    auto& p=current();
#ifdef MB_CEF
    attachWeb(p);
    // Publish the scope change after restoring the matching address and widget.
    SetWindowTextW(win,current().temporary?(caption+L"   ·   临时浏览").c_str():caption.c_str());
#else
    EnableWindow(GetDlgItem(win,Back),!p.history.empty());
    EnableWindow(GetDlgItem(win,Next),!p.future.empty());
    if(p.url.empty())return;
    const auto& text=p.page.text;
    string shown;shown.reserve(text.size());
    for(char c:text){ if(c=='\n')shown+='\r';shown+=c; }
    SetWindowTextW(view,wide(shown).c_str());
    SendMessageW(links,CB_RESETCONTENT,0,0);
    size_t i=0;
    for(auto& url:p.page.links){
        auto line=wide("["+std::to_string(++i)+"] "+url);
        SendMessageW(links,CB_ADDSTRING,0,(LPARAM)line.c_str());
    }
    SendMessageW(links,CB_SETCURSEL,0,0);
    if(i)note(std::to_string(i)+" links   ·   Reader");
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
#ifdef MB_CEF
void createWeb(Tab& p,const string& url,bool background){
    CefWindowInfo info;
    info.SetAsChild(win,webBounds());
    info.style|=WS_CLIPSIBLINGS;
    if(background)info.style&=~WS_VISIBLE;
    info.runtime_style=CEF_RUNTIME_STYLE_CHROME;
    CefBrowserSettings opts;
    opts.javascript=config.javascript?STATE_ENABLED:STATE_DISABLED;
    checkpoint(background?"create background":"create foreground",p.id);
    if(p.temporary&&!p.context)throw Error("临时浏览环境不可用");
    p.pending=CefBrowserHost::CreateBrowser(info,new Client(p.id),url,opts,nullptr,p.context);
    if(!p.pending)throw Error("Cannot create browser");
}
#endif
void navigate(string url,bool remember){
    if(!is_url(url)) throw Error("Use an HTTP(S) URL");
    inpage::dismiss(false);
    auto& p=current();
    bool fromStart=p.url.empty();
    if(!fromStart)note("正在加载…");
#ifdef MB_CEF
    if(p.discarding)throw Error("Tab is going to sleep");
    if(p.web){
        auto frame=p.web->GetMainFrame();
        if(!frame || !frame->IsValid())throw Error("Tab is closing");
        checkpoint("navigate existing",p.id);
        frame->LoadURL(url);return;
    }
    if(p.pending){p.queued=url;p.url=url;updateBar();return;}
    createWeb(p,url,false);
    p.url=url;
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
#ifndef MB_CEF
    // Never leave a previous document visible under the destination URL.
    SetWindowTextW(view,L"");SendMessageW(links,CB_RESETCONTENT,0,0);
#endif
    if(fromStart){
        markViewed();scheduleSleep();p.draft.clear();layout();
#ifdef MB_CEF
        if(activity.restore)queueActivity();
        // Show feedback while CEF is creating the first native widget.
        note("正在打开网页…");
#endif
    }
    updateBar();
}
void createTab(string url,bool background,bool temporary,int afterId){
    if(pages.size()>=64) throw Error("64 tabs open");
    Tab tab{++lastId};
#ifdef MB_CEF
    if(temporary){
        tab.temporary=true;
        for(auto& other:pages)if(other.temporary){tab.context=other.context;break;}
        if(!tab.context)tab.context=CefRequestContext::CreateContext(CefRequestContextSettings{},nullptr);
        if(!tab.context||tab.context->IsGlobal()||!tab.context->GetCachePath().empty()||
           tab.context->IsSharingWith(CefRequestContext::GetGlobalContext()))
            throw Error("无法创建独立的临时浏览环境");
    }
    if(background&&!url.empty()&&!pages.empty()){
        pages.push_back(std::move(tab));
        auto& t=pages.back();t.url=url;
        if(desktop.lazyBackground&&!desktop.protectedSites.contains(siteOf(url))){
            t.sleeping=true;t.deferred=true;
            checkpoint("deferred",t.id);
        }else{
            try{createWeb(t,url,true);}catch(...){pages.pop_back();throw;}
        }
        layout();if(activity.restore)queueActivity();return;
    }
#endif
    int previous=selected;
    int pos=int(pages.size());
    if(auto source=findTab(afterId)){
        pos=int(source-pages.data())+1;
        while(pos<int(pages.size())&&pages[pos].pinned)++pos;
    }
    pages.insert(pages.begin()+pos,std::move(tab));selected=pos;
    try{if(!url.empty())navigate(url);}
    catch(...){pages.erase(pages.begin()+pos);selected=previous;throw;}
    showPage();
    if(url.empty())SetFocus(bar);
}
void eraseTab(int id){
    auto p=findTab(id);if(!p)return;
    if(pages.size()==1){PostMessageW(win,WM_CLOSE,0,0);return;}
    if(!p->temporary&&is_url(p->url)){
        recentlyClosed.push_back(p->url);
        if(recentlyClosed.size()>20)recentlyClosed.erase(recentlyClosed.begin());
    }
    if(activity.restore)queueActivity();
    bool active=p==&current();
    int i=int(p-pages.data());pages.erase(pages.begin()+i);
    if(i<selected||selected>=int(pages.size()))--selected;
    if(active)showPage();else {scheduleSleep();layout();}
}
void tryExit(){
    if(!quitting||workers)return;
#ifdef MB_CEF
    if(actionWindow)return;
    for(auto& p:pages) if(p.pending||p.web)return;
#endif
    PostMessageW(win,WM_APP+3,0,0);
}
HWND widget(HWND parent,const wchar_t* kind,int id,const wchar_t* title,DWORD style,int x,int y,int w,int h){
    if(parent==panel){x=px(x);y=px(y);w=px(w);h=px(h);}
    HWND hnd=CreateWindowExW(0,kind,title,WS_CHILD|WS_VISIBLE|style,x,y,w,h,parent,(HMENU)(INT_PTR)id,GetModuleHandleW(nullptr),nullptr);
    SendMessageW(hnd,WM_SETFONT,(WPARAM)font,TRUE);
    return hnd;
}
#include "bookmark_bar.inl"
void layout(){
    if(!win||!tabs||IsIconic(win))return;
    suggestions::hide();
    RECT r{};GetClientRect(win,&r);
    int w=r.right,h=r.bottom;
    layoutTabs(w);layoutBookmarks(w);
    for(int i=0;i<4;++i)MoveWindow(GetDlgItem(win,Back+i),px(6+i*38),px(50),px(36),px(36),TRUE);
#ifdef MB_CEF
    const auto& actions=extensionManager.actions;
    int pinned=int(std::count_if(actions.begin(),actions.end(),[](const auto& action){return action.pinned;}));
    int slots=!pages.empty()&&current().temporary?0:std::clamp((w-px(550))/px(36),0,pinned);
    int shown=0;
    for(int n=0;n<int(actions.size());++n){
        auto b=GetDlgItem(win,ActionFirst+n);
        bool display=actions[n].pinned&&shown<slots;
        if(display){
            auto& item=extensionManager.actions[n];
            if(!item.decoded){item.decode();item.decoded=true;}
            MoveWindow(b,w-px(135+(slots-shown)*36),px(51),px(34),px(34),TRUE);
            ++shown;
        }
        ShowWindow(b,display?SW_SHOWNA:SW_HIDE);
    }
    int inset=-px(36*slots+40);
#else
    int inset=px(42);
#endif
    toolbarInset=inset;
    MoveWindow(bar,px(177),px(58),w-px(328)+inset,px(22),TRUE);
    MoveWindow(GetDlgItem(win,Star),w-px(145)+inset,px(53),px(30),px(30),TRUE);
    MoveWindow(GetDlgItem(win,Menu),w-px(44),px(50),px(36),px(36),TRUE);
#ifdef MB_CEF
    MoveWindow(GetDlgItem(win,Downloads),w-px(126),px(50),px(36),px(36),TRUE);
    MoveWindow(GetDlgItem(win,Extensions),w-px(86),px(50),px(36),px(36),TRUE);
    constexpr int count=3;
#else
    constexpr int count=2;
#endif
    bool start=!pages.empty()&&current().url.empty();
    RECT sr=art::searchRect(w,h);
    MoveWindow(search,sr.left+px(55),sr.top+px(20),sr.right-sr.left-px(123),px(26),TRUE);
    MoveWindow(GetDlgItem(win,SearchSubmit),sr.right-px(52),sr.top+px(12),px(40),px(40),TRUE);
    int x=(w-px(count*124-12))/2;
    for(int id:{StartHome,Saved,Manage}){
        if(auto button=GetDlgItem(win,id)){
            MoveWindow(button,x,sr.bottom+px(24),px(112),px(43),TRUE);
            x+=px(124);
        }
    }
    int sites=desktop.showSites?int(desktop.sites.size()):0;
    for(int id:{SearchBox,SearchSubmit,StartHome,Saved,Manage})
        if(auto child=GetDlgItem(win,id))
            ShowWindow(child,start&&(!sites||id==SearchBox||id==SearchSubmit)?SW_SHOWNA:SW_HIDE);
    int step=std::min(px(105),(w-px(30))/std::max(1,sites));
    for(int n=0;n<6;++n){
        int id=SiteFirst+n;
        auto b=GetDlgItem(win,id);
        if(!start||n>=sites){if(b)ShowWindow(b,SW_HIDE);continue;}
        if(!b){
            b=widget(win,L"BUTTON",id,L"",BS_OWNERDRAW|WS_TABSTOP,0,0,0,0);
            SetWindowSubclass(b,controlProc,1,0);
        }
        SetWindowTextW(b,wide(desktop.sites[n].name).c_str());
        MoveWindow(b,(w-step*sites)/2+n*step+px(2),sr.bottom+px(9),step-px(4),px(62),TRUE);
        ShowWindow(b,SW_SHOWNA);
    }
    if(auto b=GetDlgItem(win,Customize)){
        MoveWindow(b,w-px(127),h-px(48),px(110),px(34),TRUE);
        ShowWindow(b,start&&h>sr.bottom+px(123)?SW_SHOWNA:SW_HIDE);
    }
    note("");
    inpage::position();
#ifdef MB_CEF
    if(!pages.empty()&&current().web)
        if(auto host=current().web->GetHost())
            fitWeb(host->GetWindowHandle());
#else
    MoveWindow(view,px(16),pageTop()+px(2),w-px(32),h-pageTop()-px(50),TRUE);
    MoveWindow(links,px(16),h-px(40),w-px(32),px(390),TRUE);
    for(auto child:{view,links})ShowWindow(child,start?SW_HIDE:SW_SHOWNA);
#endif
    InvalidateRect(win,nullptr,TRUE);
}
void paintWindow(HWND h,HDC target,RECT dirty){
    RECT r{};GetClientRect(h,&r);
    int w=r.right,height=r.bottom;
    if(w<1||height<1)return;
    auto dc=CreateCompatibleDC(target);
    if(dirty.right<=dirty.left||dirty.bottom<=dirty.top){DeleteDC(dc);return;}
    auto buffer=CreateCompatibleBitmap(target,dirty.right-dirty.left,dirty.bottom-dirty.top);
    SetViewportOrgEx(dc,-dirty.left,-dirty.top,nullptr);
    auto old=SelectObject(dc,buffer);
    bool start=!pages.empty()&&current().url.empty();
    box(dc,r,white);
    box(dc,{0,0,w,px(43)},strip);
    int right=w-px(98)+toolbarInset;
    bool temporary=!pages.empty()&&current().temporary;
    if(temporary)box(dc,{0,px(42),w,px(45)},dark?RGB(182,146,255):RGB(109,67,186));
    if(GetFocus()==bar)box(dc,{px(158),px(47),right+px(2),px(90)},accent,18);
    box(dc,{px(160),px(49),right,px(88)},field,16);
    box(dc,{0,px(92),w,px(93)},strip);
    if(desktop.bookmarkBar)box(dc,{0,pageTop()-px(1),w,pageTop()},strip);
    if(start && dirty.bottom>=pageTop()){
        box(dc,{0,pageTop(),w,height},art::sky);
        RECT sr=art::searchRect(w,height);
        if(!desktop.plain&&dirty.bottom>=sr.top+px(136))art::landscape(dc,w,height);
        int y=sr.top-px(58);
        if(temporary&&sr.top>pageTop()+px(138))
            label(dc,{0,sr.top-px(138),w,sr.top-px(111)},
                  L"关闭所有临时标签后清除本次网站数据。下载的文件会保留。",smallFont,muted);
        SIZE size{};auto prev=SelectObject(dc,brand);
        wstring heading=current().temporary?L"临时浏览":L"My Browser";
        GetTextExtentPoint32W(dc,heading.c_str(),int(heading.size()),&size);SelectObject(dc,prev);
        int left=(w-size.cx-px(67))/2;
        art::icon(dc,Tabs,left+px(25),y+px(2),px(54),accent);
        label(dc,{left+px(67),y-px(34),w,y+px(34)},heading,brand,ink,DT_LEFT);
        RECT shadow=sr;InflateRect(&shadow,px(3),px(3));OffsetRect(&shadow,0,px(5));
        box(dc,shadow,dark?RGB(12,21,35):RGB(230,239,252),29);
        box(dc,sr,GetFocus()==search?accent:dark?RGB(60,83,118):RGB(193,212,238),26);
        int edge=px(GetFocus()==search?2:1);
        InflateRect(&sr,-edge,-edge);box(dc,sr,white,25);
        art::icon(dc,SearchBox,sr.left+px(29),(sr.top+sr.bottom)/2,px(23),muted);
    }
    BitBlt(target,dirty.left,dirty.top,dirty.right-dirty.left,dirty.bottom-dirty.top,
           dc,dirty.left,dirty.top,SRCCOPY);
    SelectObject(dc,old);DeleteObject(buffer);DeleteDC(dc);
}
void focusBorder(HWND input){
    RECT r{};GetClientRect(win,&r);
    if(input==search)r=art::searchRect(r.right,r.bottom);
    else r.bottom=px(92);
    InvalidateRect(win,&r,FALSE);
}
void choosePage(){
    HMENU menu=CreatePopupMenu();
    std::vector<int> ids;
    AppendMenuW(menu,MF_STRING,SearchTabs,L"搜索标签页…\tCtrl+Shift+A");
    AppendMenuW(menu,MF_SEPARATOR,0,nullptr);
    for(int i=0;i<int(pages.size());++i){
        auto& p=pages[i];wstring title=p.url.empty()?L"新标签页":wide(p.title.empty()?p.url:p.title);
        if(p.temporary)title=L"[临时] "+title;
        if(p.pinned)title=L"[固定] "+title;
        if(p.sleeping)title=(p.deferred?L"[待加载] ":L"[休眠] ")+title;
        title=title.substr(0,90);
        for(size_t pos=0;(pos=title.find(L'&',pos))!=wstring::npos;pos+=2)title.insert(pos,1,L'&');
        ids.push_back(p.id);
        AppendMenuW(menu,MF_STRING|(i==selected?MF_CHECKED:0),SelectAt+i,title.c_str());
    }
    RECT rc{};GetWindowRect(GetDlgItem(win,TabList),&rc);
    int key=TrackPopupMenu(menu,TPM_RIGHTALIGN|TPM_RETURNCMD,rc.right,rc.bottom,0,win,nullptr);
    DestroyMenu(menu);
    if(key==SearchTabs)PostMessageW(win,WM_COMMAND,SearchTabs,0);
    if(key>=SelectAt&&key<SelectAt+int(ids.size()))PostMessageW(win,SelectTabId,ids[key-SelectAt],0);
}
bool canDiscard(const Tab& t){
    if(&t==&current()||t.pinned||t.sleeping||t.loading||!is_url(t.url)||
       desktop.protectedSites.contains(siteOf(t.url)))return false;
#ifdef MB_CEF
    return t.web&&!t.pending&&!t.discarding&&!t.web->IsLoading()&&!downloads->busy(t.web->GetIdentifier());
#else
    return !t.page.text.empty()||!t.page.title.empty();
#endif
}
bool outsideRecent(const Tab& tab){
    // Unread background links and temporary tabs never enter the recent list.
    if(tab.temporary||!tab.lastViewed||tab.sleeping)return false;
    int newer=0;
    for(const auto& other:pages)
        if(!other.temporary&&!other.sleeping&&other.lastViewed>tab.lastViewed&&
           is_url(other.url)&&++newer==3)return true;
    return false;
}
bool olderPage(const Tab& tab){return outsideRecent(tab)&&canDiscard(tab);}
void discardPage(Tab& tab,bool automatic){
#ifdef MB_CEF
    tab.discarding=true;
    tab.automaticClose=automatic;
    tab.web->GetHost()->CloseBrowser(false);
#else
    tab.page={};tab.sleeping=true;
#endif
}
#include "idle_sleep.inl"
void sleepBackground(int only=0,bool keepRecent=false){
    if(pages.size()<2&&!keepRecent)return;
    struct Candidate {int id;ULONGLONG viewed;string url;};
    std::vector<Candidate> candidates;
    for(const auto& t:pages)
        if((!only||t.id==only)&&(keepRecent?olderPage(t):canDiscard(t)))
            candidates.push_back({t.id,t.lastViewed,t.url});
    if(keepRecent&&candidates.empty()){
        MessageBoxW(win,L"已保留最近查看的 3 个普通网页，没有可休眠的更早页面。",L"保留最近网页",MB_OK);
        return;
    }
    wstring prompt=only?L"释放这个标签页，可能丢失表单和播放进度。继续吗？":L"释放未固定的后台网页并保留网址。切回时将重新加载，可能丢失表单、播放进度和页面状态。继续吗？";
    if(keepRecent)prompt=L"保留最近查看的 3 个普通网页，休眠更早的 "+std::to_wstring(candidates.size())+
        L" 个后台网页。切回时将重新加载，表单和播放进度可能丢失。继续吗？";
    if(MessageBoxW(win,prompt.c_str(),keepRecent?L"保留最近网页":L"休眠后台标签",
                   MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)!=IDYES)return;
    for(const auto& candidate:candidates){
        auto p=findTab(candidate.id);
        if(!p||quitting||p->url!=candidate.url||p->lastViewed!=candidate.viewed||
           !(keepRecent?olderPage(*p):canDiscard(*p)))continue;
        discardPage(*p,false);
    }
    retitle();
}
#include "resources.inl"
#include "tab_actions.inl"
#ifdef MB_CEF
#include "permissions.inl"
#endif
#include "preferences.inl"
void settingsMenu(){
    HMENU popup=CreatePopupMenu();
    auto item=[&](int id,const wchar_t* label){AppendMenuW(popup,MF_STRING,id,label);};
    item(Add,current().temporary?L"新临时标签页\tCtrl+T":L"新标签页\tCtrl+T");
#ifdef MB_CEF
    if(current().temporary)item(NormalTab,L"新普通标签页");
    else item(PrivateTab,L"新临时标签页\tCtrl+Shift+N");
#endif
    item(Remove,L"关闭标签页\tCtrl+W");
    item(Reopen,L"恢复关闭的标签页\tCtrl+Shift+T");
    item(FindPage,L"在页面中查找…\tCtrl+F");
    item(History,L"历史记录…\tCtrl+H");
    item(Saved,L"书签管理…\tCtrl+Shift+O");AppendMenuW(popup,MF_SEPARATOR,0,nullptr);
    AppendMenuW(popup,MF_STRING|(desktop.bookmarkBar?MF_CHECKED:0),ToggleBookmarks,L"显示书签栏\tCtrl+Shift+B");
    item(Customize,L"自定义新标签页…");
    if(!current().temporary)item(SetHome,L"将当前页设为首页");
    item(ResourceView,L"标签页资源…\tShift+Esc");
    item(SleepOlder,L"保留最近 3 个网页，休眠更早的…");
    item(SleepTabs,L"休眠后台标签…");
#ifdef MB_CEF
    item(Downloads,L"下载管理…\tCtrl+J");
    if(!SitePermissions::target().empty())item(SiteAccess,L"当前网站权限…");
    if(current().temporary||extensionManager.actions.empty())item(Extensions,L"本地扩展…\tCtrl+Shift+E");
    else{
        HMENU actions=CreatePopupMenu();
        AppendMenuW(actions,MF_STRING,Extensions,L"管理扩展…\tCtrl+Shift+E");
        for(size_t i=0;i<extensionManager.actions.size();++i)
            AppendMenuW(actions,MF_STRING,ActionFirst+int(i),extensionManager.actions[i].title.c_str());
        AppendMenuW(popup,MF_POPUP,(UINT_PTR)actions,L"本地扩展");
    }
    HMENU zoom=CreatePopupMenu();
    AppendMenuW(zoom,MF_STRING,ZoomIn,L"放大网页\tCtrl++");
    AppendMenuW(zoom,MF_STRING,ZoomOut,L"缩小网页\tCtrl+-");
    AppendMenuW(zoom,MF_STRING,ResetZoom,L"重置缩放\tCtrl+0");
    AppendMenuW(popup,MF_POPUP,(UINT_PTR)zoom,(L"网页缩放    "+std::to_wstring(config.zoom)+L"%").c_str());
#endif
    AppendMenuW(popup,MF_SEPARATOR,0,nullptr);
    item(Preferences,L"设置…\tCtrl+,");
    HMENU data=CreatePopupMenu();
    AppendMenuW(data,MF_STRING,RestoreProfile,L"从桌面备份导入…");
    AppendMenuW(data,MF_STRING,ImportChrome,L"导入 Chrome 书签…");
    AppendMenuW(data,MF_STRING,BackupProfile,L"备份桌面配置…");
    AppendMenuW(data,MF_SEPARATOR,0,nullptr);
    AppendMenuW(data,MF_STRING,Import,L"导入跨端配置…");AppendMenuW(data,MF_STRING,Export,L"导出跨端配置…");
    AppendMenuW(data,MF_SEPARATOR,0,nullptr);
    AppendMenuW(data,MF_STRING,Sync,L"WebDAV 同步…");AppendMenuW(data,MF_STRING,Pull,L"采用远端…");
    AppendMenuW(data,MF_STRING,Push,L"采用本机…");
    AppendMenuW(popup,MF_POPUP,(UINT_PTR)data,L"配置与同步");
    RECT r{};GetWindowRect(GetDlgItem(win,Menu),&r);
    TrackPopupMenu(popup,TPM_RIGHTALIGN,r.right,r.bottom,0,win,nullptr);
    DestroyMenu(popup);
}
#include "migration.inl"
void dav(int mode){
    if(panel){SetForegroundWindow(panel);return;}
    davMode=mode;
    RECT r;GetWindowRect(win,&r);
    panel=CreateWindowW(L"MBSettings",mode==Sync?L"WebDAV · 同步配置":mode==Pull?L"采用远端配置":L"采用本机配置",
        WS_CAPTION|WS_SYSMENU|WS_POPUP,r.left+100,r.top+100,px(510),px(292),win,nullptr,GetModuleHandleW(nullptr),nullptr);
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
void submitInput(HWND input,bool newTab=false){
    if(quitting||pages.empty()||!IsWindowVisible(input))return;
    auto text=value(input);
    auto first=text.find_first_not_of(L" \t\r\n　");
    if(first==wstring::npos){SetFocus(input);return;}
    auto url=address(utf8(text.substr(first,text.find_last_not_of(L" \t\r\n　")-first+1)));
    if(newTab){
        if(pages.size()>=64)throw Error("64 tabs open");
        resetAddress();updateBar();
        createTab(url,false,current().temporary);
    }else {resetAddress();navigate(url);}
}
void command(int id,int change){
    if(quitting||pages.empty())return;
    auto& p=current();
    if(id==Address||id==SearchBox){
        if(change==EN_SETFOCUS||change==EN_KILLFOCUS)focusBorder(id==Address?bar:search);
        if(id==Address&&change==EN_CHANGE&&!writingBar){
            p.editing=true;p.typed=value(bar);suggestions::update();
        }
        if(id==Address&&change==EN_KILLFOCUS){suggestions::hide();rememberSelection();}
        if(change==EN_CHANGE)InvalidateRect(id==Address?bar:search,nullptr,TRUE);
        if(id==SearchBox&&change==EN_CHANGE&&p.url.empty())p.draft=value(search);
        return;
    }
    if(change!=BN_CLICKED&&id!=Link)return;
    if(id==NextTab||id==PrevTab)id=SelectAt+(selected+(id==NextTab?1:-1)+int(pages.size()))%int(pages.size());
    if(id>=SelectAt&&id<SelectAt+int(pages.size())){
        selected=id-SelectAt;showPage();
    }
    else if(id==MovePrevious||id==MoveNext){
        int to=selected+(id==MoveNext?1:-1);
        if(to>=0&&to<int(pages.size())&&pages[to].pinned==p.pinned)moveTab(selected,to);
    }
    else if(id>=FindPage&&id<=FindPreviousPage)inpage::open(id);
    else if(id==SearchTabs)TabSearch{}.show();
    else if(id==Customize)SiteEditor{}.show();
    else if(id==ToggleBookmarks){
        auto next=desktop;next.bookmarkBar=!next.bookmarkBar;saveDesktop(std::move(next));
        buildBookmarks();layout();
    }
    else if(id>=BookmarkFirst&&id<=BookmarkFirst+10)openBookmark(id);
    else if(id>=SiteFirst&&id<SiteFirst+int(desktop.sites.size())&&p.url.empty()){
        resetAddress();navigate(desktop.sites[id-SiteFirst].url);
    }
    else if(id==TabList)choosePage();
    else if(id==Preferences)PreferenceCenter{}.show();
    else if(id==ResourceView)resources.show();
    else if(id==SleepTabs)sleepBackground();
    else if(id==SleepOlder)sleepBackground(0,true);
    else if(id==UpdateNow)checkUpdates(false);
    else if(id==UpdateAuto)toggleUpdates();
    else if(id==ThemeDark||id==ThemeLight){
        save(root/L"theme.txt",id==ThemeDark?"dark":"light");
        theme(id==ThemeDark);
    }
    else if(id==History||id==Saved)Library{id==Saved}.show();
    else if(id==Reopen){
        if(!recentlyClosed.empty()){createTab(recentlyClosed.back());recentlyClosed.pop_back();}
        else note("没有最近关闭的标签页");
    }
    else if(id==FocusAddress){SetFocus(bar);SendMessageW(bar,EM_SETSEL,0,-1);}
    else if(id==Go||id==SearchSubmit)submitInput(id==Go?bar:search);
#ifdef MB_CEF
    else if(id==SiteAccess)SitePermissions{}.show();
    else if(id==PrivateTab)createTab("",false,true);
    else if(id==NormalTab)createTab("");
    else if(id>=ActionFirst&&id<ActionFirst+int(extensionManager.actions.size())&&!p.temporary)
        openExtensionPage(extensionManager.actions[id-ActionFirst],id-ActionFirst);
    else if(id==Downloads)downloads->show();
    else if(id==Extensions||id==Manage){
        auto options=extensionManager.show(win,!p.temporary);
        layout();
        if(!options.url.empty()&&!quitting&&!pages.empty()&&!current().temporary)openExtensionPage(options,-1);
    }
#endif
    else if(id==Home||id==StartHome){resetAddress();navigate(config.home);}
    else if(id==Add)createTab("",false,p.temporary);
    else if(p.temporary&&(id==SetHome||id==Star)){note("临时标签页不保存首页和书签");return;}
    else if(id==Menu)settingsMenu();
    else if((id==Star||id==Reload)&&p.url.empty())return;
    else if(id==Remove||(id>=CloseAt&&id<CloseAt+int(pages.size()))){
        auto& closing=id==Remove?p:pages[id-CloseAt];
#ifdef MB_CEF
        if(closing.discarding){note("标签页正在休眠，请稍后再关闭。");return;}
        if(closing.web&&downloads->busy(closing.web->GetIdentifier())){
            downloads->show();note("请等待下载完成或先取消下载，再关闭来源标签。");return;
        }
        if(closing.web){closing.web->GetHost()->CloseBrowser(false);return;}
        if(closing.pending)return;
#endif
        eraseTab(closing.id);
    }
#ifdef MB_CEF
    else if(id==Back && p.web)p.web->GoBack();
    else if(id==Next && p.web)p.web->GoForward();
    else if(id==StopPage&&p.web)p.web->StopLoad();
    else if(id==Reload&&p.web){
        if(p.loading)p.web->StopLoad();else p.web->Reload();
    }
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
    else if(syncing)return;
    else if(id==Import||id==Export||id==BackupProfile||id==RestoreProfile||id==ImportChrome)importExport(id);
    else if(id==Sync||id==Pull||id==Push)dav(id);
    else if(id==SetHome||id==Star||id==ZoomIn||id==ZoomOut||id==ResetZoom||id==ToggleJS){
        auto updated=config;
        if(id==SetHome){if(!is_url(p.url))return;updated.home=p.url;}
        if(id==Star)updated.toggle(p.url);
        if(id==ResetZoom)updated.zoom=100;
        if(id==ToggleJS)updated.javascript=!updated.javascript;
        if(id==ZoomIn||id==ZoomOut)updated.zoom=std::clamp(config.zoom+(id==ZoomIn?10:-10),50,200);
        save(file,updated.dump());if(id==SetHome)save(root/L"start-home","1");config=updated;if(id==Star)bookmarksChanged();updateBar();note("已保存配置");
#ifdef MB_CEF
        if(p.web)p.web->GetHost()->SetZoomLevel(std::log(config.zoom/100.0)/std::log(1.2));
#endif
    }
}
LRESULT CALLBACK windowProc(HWND h,UINT m,WPARAM w,LPARAM l)try{
#ifdef MB_CEF
    if(nativeOnly&&h==win&&deferFirstCommand(m,w,l))return 0;
#endif
    switch(m){
    case WM_GETMINMAXINFO: ((MINMAXINFO*)l)->ptMinTrackSize={px(640),px(420)};return 0;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{PAINTSTRUCT ps{};auto dc=BeginPaint(h,&ps);paintWindow(h,dc,ps.rcPaint);EndPaint(h,&ps);return 0;}
    case WM_PRINTCLIENT:{RECT r{};GetClientRect(h,&r);paintWindow(h,(HDC)w,r);return 0;}
    case WM_LBUTTONDOWN:
        if(!pages.empty() && current().url.empty()){
            RECT r{};GetClientRect(h,&r);auto sr=art::searchRect(r.right,r.bottom);
            if(PtInRect(&sr,{LOWORD(l),HIWORD(l)})){SetFocus(search);return 0;}
        }
        break;
    case WM_TIMER:
        if(w==IdleTimer){sleepIdlePages();return 0;}
        if(w==StatusTimer){note("");return 0;}
        if(w==UpdateTimer){checkUpdateResult();return 0;}
        if(w==ActivityTimer){
            try{persistActivity();activityRetries=0;}
            catch(const std::exception&){
                // A scanner or another reader can briefly prevent atomic replacement.
                if(!quitting&&activityRetries<3)SetTimer(win,ActivityTimer,250u<<activityRetries++,nullptr);
                else note("无法保存历史或会话。");
            }
            return 0;
        }
        break;
    case SelectTabId:
        if(auto p=findTab(int(w));p&&!quitting){selected=int(p-pages.data());showPage();}
        return 0;
    case SubmitNew:
        if(!pages.empty()&&current().id==int(w)&&(HWND)l==bar)submitInput(bar,true);
        return 0;
    case SubmitEdit:
        if(!pages.empty() && current().id==int(w) && ((HWND)l==bar||(HWND)l==search))submitInput((HWND)l);
        return 0;
    case WM_MEASUREITEM:
        if(w==suggestions::ListId){reinterpret_cast<MEASUREITEMSTRUCT*>(l)->itemHeight=px(38);return TRUE;}
        break;
    case WM_DRAWITEM:
        if(w==suggestions::ListId)suggestions::draw(*reinterpret_cast<DRAWITEMSTRUCT*>(l));
        else paintButton(*reinterpret_cast<DRAWITEMSTRUCT*>(l));
        return TRUE;
    case WM_CTLCOLORLISTBOX:
        if((HWND)l==suggestions::list){
            SetBkColor((HDC)w,white);SetTextColor((HDC)w,ink);SetDCBrushColor((HDC)w,white);
            return (LRESULT)GetStockObject(DC_BRUSH);
        }break;
    case WM_CTLCOLOREDIT:
        if((HWND)l==bar||(HWND)l==search){
            auto color=(HWND)l==bar?field:white;
            SetBkColor((HDC)w,color);SetTextColor((HDC)w,ink);SetDCBrushColor((HDC)w,color);
            return (LRESULT)GetStockObject(DC_BRUSH);
        }break;
    case WM_SIZE:layout();return 0;
    case WM_CTLCOLORSTATIC:
        SetBkColor((HDC)w,white);SetTextColor((HDC)w,ink);SetDCBrushColor((HDC)w,white);
        return (LRESULT)GetStockObject(DC_BRUSH);
    case WM_COMMAND:command(LOWORD(w),HIWORD(w));return 0;
    case DONE:{
        std::unique_ptr<Result> r((Result*)l);
        --workers;
        if(quitting){tryExit();return 0;}
        if(!r->id){
            syncing=false;
            if(!r->error.empty())error(r->error);
            else {config=load(file);bookmarksChanged();updateBar();note("WebDAV · "+r->notice);}
        }
#ifndef MB_CEF
        else if(auto* p=findTab(r->id);p && p->seq==r->seq){
            if(r->error.empty()){p->url=r->url;p->page=std::move(r->page);p->title=p->page.title;visit(p->url);}
            else p->page.text=r->error;
            if(p==&current())showPage();else retitle();
        }
#endif
        return 0;}
    case WM_APP+11:inpage::dismiss(true);return 0;
    case WM_APP+10:
        if(auto t=findTab(int(w));t&&!quitting)command(CloseAt+int(t-pages.data()),BN_CLICKED);
        return 0;
    case WM_APP+2:if(!quitting)eraseTab(int(w));return 0;
    case WM_APP+3:if(quitting)DestroyWindow(h);return 0;
    case WM_APP+4:{
        std::unique_ptr<string> target((string*)l);
        if(auto source=findTab(int(w>>1));source&&!quitting)
            createTab(*target,(w&1)!=0,source->temporary);
        return 0;}
#ifdef MB_CEF
    case WM_APP+12:if(auto p=findTab(int(w)))hideBackgroundWindow(*p);return 0;
    case WM_APP+8:
        if(!quitting){
            showPage();
            note("已取消退出，先前关闭的页面将在选中时重新载入。");
        }
        return 0;
    case WM_APP+9:advanceShutdown();return 0;
    case WM_APP+7:
        if(!quitting&&!pages.empty()&&findTab(int(w))==&current()&&current().sleeping)showPage();
        else retitle();
        return 0;
    case WM_APP+6:
        if(actionWindow && !actionBrowser){
            DestroyWindow(actionWindow);actionWindow=nullptr;actionClosing=false;
            tryExit();
        }
        return 0;
#endif
    case WM_CLOSE:
        if(quitting)return 0;
#ifdef MB_CEF
        if(nativeOnly){quitting=true;DestroyWindow(h);return 0;}
        if(downloads&&downloads->busy()&&MessageBoxW(win,L"仍有下载任务，确定取消下载并退出？",L"退出浏览器",
            MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)!=IDYES)return 0;
#endif
        if(activity.restore||KillTimer(win,ActivityTimer)){
            try{persistActivity();}catch(const std::exception&){note("无法保存历史或会话。");}
        }
        inpage::dismiss(false);
        quitting=true;
#ifdef MB_CEF
        advanceShutdown();return 0;
#endif
        tryExit();return 0;
    case WM_DESTROY:
        if(updateProcess){CloseHandle(updateProcess);updateProcess=nullptr;}
#ifdef MB_CEF
        if(nativeOnly)PostQuitMessage(0);else CefQuitMessageLoop();
#else
        PostQuitMessage(0);
#endif
        return 0;
    }
    return DefWindowProcW(h,m,w,l);
}catch(const std::exception& e){error(e.what());return 0;}
void createWindowUI(HINSTANCE instance){
    INITCOMMONCONTROLSEX init{sizeof(init),ICC_STANDARD_CLASSES};
    init.dwICC|=ICC_WIN95_CLASSES;
    InitCommonControlsEx(&init);
#ifdef MB_CEF
    if(!nativeOnly)
#endif
    config=load(file);
    desktop.pruneBookmarks(config.bookmarks);
    try{if(fs::exists(root/L"theme.txt"))theme(read(root/L"theme.txt")=="dark");}
    catch(const std::exception&){theme(false);}
    paper=CreateSolidBrush(white);
    HDC screen=GetDC(nullptr);dpi=GetDeviceCaps(screen,LOGPIXELSX);ReleaseDC(nullptr,screen);
    auto face=[](int size,const wchar_t* family,int weight=FW_NORMAL){
        return CreateFontW(-px(size),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,family);
    };
    font=face(16,L"Segoe UI");smallFont=face(14,L"Segoe UI");
    searchFont=face(19,L"Segoe UI");brand=face(42,L"Segoe UI",FW_SEMIBOLD);
    WNDCLASSW cls{};
    cls.hInstance=instance;cls.lpfnWndProc=windowProc;cls.hbrBackground=paper;
    cls.hCursor=LoadCursorW(nullptr,IDC_ARROW);cls.lpszClassName=L"MyNewBrowser";RegisterClassW(&cls);
#ifdef MB_CEF
    cls.lpszClassName=L"MBAction";cls.lpfnWndProc=actionProc;RegisterClassW(&cls);
#endif
    cls.lpszClassName=L"MBSettings";cls.lpfnWndProc=settingsProc;RegisterClassW(&cls);
    cls.lpszClassName=L"MBTabs";cls.lpfnWndProc=stripProc;RegisterClassW(&cls);
    caption=L"My New Browser   "+wide(version());
#ifndef MB_CEF
    caption+=L"   ·   Reader";
#endif
    win=CreateWindowW(L"MyNewBrowser",caption.c_str(),WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,
        CW_USEDEFAULT,CW_USEDEFAULT,px(1140),px(780),nullptr,nullptr,instance,nullptr);
    if(!win)throw Error("Cannot create window");
    tabs=widget(win,L"MBTabs",Tabs,L"标签页",0,0,0,0,0);
    auto tips=CreateWindowExW(WS_EX_TOPMOST,TOOLTIPS_CLASSW,nullptr,WS_POPUP|TTS_ALWAYSTIP|TTS_NOPREFIX,
        CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,CW_USEDEFAULT,win,nullptr,instance,nullptr);
    auto button=[tips](int id,const wchar_t* label){
        auto h=widget(win,L"BUTTON",id,label,BS_OWNERDRAW|WS_TABSTOP,0,0,0,0);
        SetWindowSubclass(h,controlProc,1,0);
        TOOLINFOW tip{sizeof(tip)};
        tip.uFlags=TTF_IDISHWND|TTF_SUBCLASS;
        tip.hwnd=win;tip.uId=(UINT_PTR)h;
        tip.lpszText=const_cast<wchar_t*>(label);
        SendMessageW(tips,TTM_ADDTOOLW,0,(LPARAM)&tip);
    };
    button(Add,L"新标签页");button(TabList,L"所有标签页");
    button(Back,L"后退");button(Next,L"前进");button(Reload,L"刷新");button(Home,L"首页");
    auto input=[](int id){
        auto h=widget(win,L"EDIT",id,L"",ES_AUTOHSCROLL|WS_TABSTOP,0,0,0,0);
        SendMessageW(h,EM_SETLIMITTEXT,8192,0);
        if(!SetWindowSubclass(h,controlProc,1,0))throw Error("Cannot initialize input");
        return h;
    };
    bar=input(Address);
    button(Star,L"收藏");
#ifdef MB_CEF
    for(size_t i=0;i<extensionManager.actions.size();++i){
        auto& item=extensionManager.actions[i];
        button(ActionFirst+int(i),item.title.c_str());
    }
    button(Downloads,L"下载管理");
    button(Extensions,L"本地扩展");
#endif
    button(Menu,L"菜单");
    button(Customize,L"自定义新标签页");
    auto corners=CreateRoundRectRgn(0,0,px(110)+1,px(34)+1,px(34),px(34));
    if(corners&&!SetWindowRgn(GetDlgItem(win,Customize),corners,FALSE))DeleteObject(corners);
    search=input(SearchBox);
    SendMessageW(search,WM_SETFONT,(WPARAM)searchFont,TRUE);
    button(SearchSubmit,L"搜索");button(StartHome,L"打开首页");button(Saved,L"我的书签");
#ifdef MB_CEF
    button(Manage,L"本地扩展");
#endif
    status=widget(win,L"STATIC",0,L"",SS_CENTER|SS_CENTERIMAGE|SS_NOPREFIX|SS_ENDELLIPSIS|WS_CLIPSIBLINGS,0,0,0,0);
    SendMessageW(status,WM_SETFONT,(WPARAM)smallFont,TRUE);
#ifndef MB_CEF
    view=widget(win,L"EDIT",0,L"",ES_READONLY|ES_MULTILINE|ES_NOHIDESEL|WS_VSCROLL|ES_AUTOVSCROLL|WS_CLIPSIBLINGS,0,0,0,0);
    links=widget(win,L"COMBOBOX",Link,L"",CBS_DROPDOWNLIST|WS_VSCROLL,0,0,0,0);
#endif
    if(view)SetWindowSubclass(view,controlProc,1,0);
    if(links)SetWindowSubclass(links,controlProc,1,0);
    // Publish the window only after the selected tab and its edit controls
    // agree. A first keystroke must not race the initial address update.
    buildBookmarks(); // startSession lays out the selected tab once.
#ifdef MB_CEF
    checkpoint("window ready");
    if(nativeOnly)createTab("");else
#endif
    startSession();
    ShowWindow(win,SW_SHOW);
    if(current().url.empty())SetFocus(bar);
}
void releaseWindowUI(){
    for(auto f:{font,searchFont,smallFont,brand})DeleteObject(f);
    DeleteObject(paper);
}
int run(HINSTANCE instance){
    if(!win)createWindowUI(instance);
    if(automaticUpdates())checkUpdates(true);
#ifdef MB_CEF
    if(firstCommand.message){
        note("");
        PostMessageW(win,firstCommand.message,firstCommand.wParam,firstCommand.lParam);
    }
    checkpoint("message loop");
    CefRunMessageLoop();
    pages.clear(); // Release the last temporary request context before CefShutdown.
#else
    MSG msg;
    while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
#endif
    releaseWindowUI();
    return 0;
}
void paths(){
    wchar_t path[32768]={};GetModuleFileNameW(nullptr,path,32768);
    root=fs::path(path).parent_path()/L"data";file=root/L"settings.json";
    try{if(fs::exists(root/L"desktop.json"))desktop=Desktop::parse(read(root/L"desktop.json"));}
    catch(const std::exception&){desktop={};}
}
}
// Keep theme drawing in the UI module. Other dialogs retain native input semantics.
void mb::styleDialog(HWND dialog,int titleId,int primaryId){
    HIGHCONTRASTW hc{sizeof(hc)};
    if(SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0)&&(hc.dwFlags&HCF_HIGHCONTRASTON))return;
    SetPropW(dialog,L"MBStyled",reinterpret_cast<HANDLE>(1));
    for(auto child=GetWindow(dialog,GW_CHILD);child;child=GetWindow(child,GW_HWNDNEXT)){
        wchar_t name[32]{};
        GetClassNameW(child,name,32);
        if(lstrcmpiW(name,L"Button")==0)
            SetWindowSubclass(child,PreferenceCenter::buttonProc,1,primaryId);
        else SendMessageW(child,WM_SETFONT,(WPARAM)(GetDlgCtrlID(child)==titleId?searchFont:smallFont),TRUE);
    }
}
INT_PTR mb::dialogColors(HWND dialog,UINT message,WPARAM w,LPARAM l){
    if(message==WM_NCDESTROY){RemovePropW(dialog,L"MBStyled");return FALSE;}
    if(message!=WM_CTLCOLORDLG&&message!=WM_CTLCOLORSTATIC&&message!=WM_CTLCOLORLISTBOX&&
       message!=WM_CTLCOLOREDIT)return FALSE;
    if(!GetPropW(dialog,L"MBStyled"))return FALSE;
    wchar_t name[32]{};
    if(message!=WM_CTLCOLORDLG)GetClassNameW(reinterpret_cast<HWND>(l),name,32);
    auto bg=message==WM_CTLCOLORLISTBOX||lstrcmpiW(name,L"Edit")==0?field:white;
    auto dc=reinterpret_cast<HDC>(w);
    SetTextColor(dc,ink);SetBkColor(dc,bg);SetDCBrushColor(dc,bg);
    return (INT_PTR)GetStockObject(DC_BRUSH);
}
#ifdef MB_CEF
CEF_BOOTSTRAP_EXPORT int RunWinMain(HINSTANCE h,LPWSTR,int,void* sandbox,cef_version_info_t*)try{
    auto entry=GetTickCount64();
    // Do not load shell or UI libraries in a sandbox child. Anything except
    // the bare executable path follows CEF's normal dispatcher immediately.
    wchar_t exe[32768]{};
    DWORD length=GetModuleFileNameW(nullptr,exe,32768);
    const wchar_t* line=GetCommandLineW();
    if(sandbox&&length&&length<32768&&line&&
       (!wcscmp(line,exe)||wstring(line)==L"\""+wstring(exe)+L"\"")){
        auto data=fs::path(exe).parent_path()/L"data";
        if(!fs::exists(data)){
            root=data;file=root/L"settings.json";
            nativeOnly=true;
            checkpoint("native start");
            createWindowUI(h);
            checkpoint("native input");
            MSG msg{};
            while(!firstCommand.message&&!quitting&&GetMessageW(&msg,nullptr,0,0)>0){
                TranslateMessage(&msg);DispatchMessageW(&msg);
            }
            if(quitting||!firstCommand.message){
                pages.clear();releaseWindowUI();return 0;
            }
            if(fs::exists(root))throw Error("配置目录已由其他进程创建，请重新打开浏览器。");
            note("首次启动 Chromium，正在准备网页…");
            UpdateWindow(status);
        }
    }
    auto dispatch=GetTickCount64();
    CefMainArgs args(h);
    int code=CefExecuteProcess(args,nullptr,sandbox);
    if(code>=0)return code;
    if(!sandbox)return 2;
    auto browser=GetTickCount64();
    paths();
    checkpoint("host entry",0,entry);
    checkpoint("dispatch",0,dispatch);
    checkpoint("browser process",0,browser);
    checkpoint("paths");
    mb::cef_files::prepare(root.parent_path());
    checkpoint("prepared");
    CefSettings settings;
    CefString(&settings.root_cache_path)=(root/L"chromium").wstring();
    CefString(&settings.cache_path)=(root/L"chromium"/L"default").wstring();
    settings.command_line_args_disabled=true;
    if(GetEnvironmentVariableW(L"MB_CEF_TEST_LOG",nullptr,0)>0){
        CefString(&settings.log_file)=(root.parent_path()/L"cef-test.log").wstring();
        settings.log_severity=LOGSEVERITY_VERBOSE;
    }
    auto folders=extensionManager.startup(root);
    checkpoint(folders.empty()?"init":"init with extensions");
    CefRefPtr<CefApp> app=new BrowserApp(std::move(folders),desktop.reuseSiteProcesses);
    if(!CefInitialize(args,settings,app,sandbox))return CefGetExitCode();
    checkpoint("initialized");
    if(quitting){CefShutdown();releaseWindowUI();return 0;}
    nativeOnly=false;
    downloads=new DownloadManager;
    int statusCode=run(h);
    downloads=nullptr;
    checkpoint("closing");
    CefShutdown();
    checkpoint("closed");
    return statusCode;
#else
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,PWSTR,int)try{
    SetProcessDPIAware();paths();return run(h);
#endif
}catch(const std::exception& e){error(e.what());return 1;}
