// A small owned top-level window hosts a Chrome-style child with the same profile.
// It has a separate client so extension origins never enter normal tab navigation.
HWND actionWindow{};
CefRefPtr<CefBrowser> actionBrowser;
bool actionClosing=false,optionsWindow=false;
string activeExtensionPage;
void closeAction(){
    if(!actionWindow||actionClosing)return;
    actionClosing=true;
    ShowWindow(actionWindow,SW_HIDE);
    if(actionBrowser)actionBrowser->GetHost()->CloseBrowser(true);
}
LRESULT CALLBACK actionProc(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_CLOSE){closeAction();return 0;}
    if(m==WM_SIZE && actionBrowser){
        auto host=actionBrowser->GetHost();
        if(host)MoveWindow(host->GetWindowHandle(),0,0,LOWORD(l),HIWORD(l),TRUE);
        return 0;
    }
    if(!optionsWindow && m==WM_ACTIVATE && LOWORD(w)==WA_INACTIVE && (HWND)l==win)
        PostMessageW(h,WM_CLOSE,0,0);
    if(m==WM_KEYDOWN && w==VK_ESCAPE){closeAction();return 0;}
    return DefWindowProcW(h,m,w,l);
}
class PopupClient final : public CefClient,public CefLifeSpanHandler,public CefRequestHandler,
                          public CefKeyboardHandler,public CefDisplayHandler {
    const string origin;
public:
    explicit PopupClient(string value):origin(std::move(value)){}
    CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override{return this;}
    CefRefPtr<CefRequestHandler> GetRequestHandler() override{return this;}
    CefRefPtr<CefKeyboardHandler> GetKeyboardHandler() override{return this;}
    CefRefPtr<CefDisplayHandler> GetDisplayHandler() override{return this;}
    void OnTitleChange(CefRefPtr<CefBrowser>,const CefString& title) override{
        if(actionWindow&&!title.empty())SetWindowTextW(actionWindow,(L"扩展 · "+title.ToWString().substr(0,100)).c_str());
    }
    bool OnBeforeBrowse(CefRefPtr<CefBrowser>,CefRefPtr<CefFrame> frame,CefRefPtr<CefRequest> req,bool,bool) override{
        return frame->IsMain()&&!req->GetURL().ToString().starts_with(origin);
    }
    bool OnBeforePopup(CefRefPtr<CefBrowser>,CefRefPtr<CefFrame>,int,const CefString&,const CefString&,
                       CefLifeSpanHandler::WindowOpenDisposition,bool,const CefPopupFeatures&,CefWindowInfo&,
                       CefRefPtr<CefClient>&,CefBrowserSettings&,CefRefPtr<CefDictionaryValue>&,bool*) override{
        return true;
    }
    bool OnPreKeyEvent(CefRefPtr<CefBrowser>,const CefKeyEvent& event,CefEventHandle,bool*) override{
        if(event.type!=KEYEVENT_RAWKEYDOWN || event.windows_key_code!=VK_ESCAPE)return false;
        PostMessageW(actionWindow,WM_CLOSE,0,0);return true;
    }
    void OnAfterCreated(CefRefPtr<CefBrowser> browser) override{
        actionBrowser=browser;
        if(quitting||actionClosing){browser->GetHost()->CloseBrowser(true);return;}
        RECT r{};GetClientRect(actionWindow,&r);
        MoveWindow(browser->GetHost()->GetWindowHandle(),0,0,r.right,r.bottom,TRUE);
        browser->GetHost()->SetFocus(true);
    }
    void OnBeforeClose(CefRefPtr<CefBrowser>) override{
        actionBrowser=nullptr;
        PostMessageW(win,WM_APP+6,0,0);
    }
    IMPLEMENT_REFCOUNTING(PopupClient);
};
void openExtensionPage(const extensions::Action& item,int index){
    bool options=index<0;
    if(actionWindow){
        if(optionsWindow){
            if(activeExtensionPage!=item.url)note("请先保存并关闭已打开的扩展选项。");
            SetForegroundWindow(actionWindow);
        }
        else closeAction();
        return;
    }
    if(item.url.empty()){
        MessageBoxW(win,L"此扩展未提供可用的本地 default_popup 页面。",item.title.c_str(),MB_OK);
        return;
    }
    RECT anchor{};HWND button=GetDlgItem(win,options?Extensions:ActionFirst+index);
    GetWindowRect(IsWindowVisible(button)?button:GetDlgItem(win,Extensions),&anchor);
    MONITORINFO monitor{sizeof(monitor)};
    GetMonitorInfoW(MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST),&monitor);
    auto area=monitor.rcWork;
    int width=std::min<int>(px(options?780:390),area.right-area.left),height=std::min<int>(px(options?640:490),area.bottom-area.top);
    int x=std::clamp<LONG>(anchor.right-width,area.left,area.right-width);
    int y=std::clamp<LONG>(anchor.bottom+px(5),area.top,area.bottom-height);
    if(options){
        x=area.left+(area.right-area.left-width)/2;
        y=area.top+(area.bottom-area.top-height)/2;
    }
    activeExtensionPage=item.url;
    optionsWindow=options;
    actionClosing=false;
    actionWindow=CreateWindowExW(options?0:WS_EX_TOOLWINDOW,L"MBAction",item.title.c_str(),
        WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_THICKFRAME|WS_CLIPCHILDREN,x,y,width,height,
        win,nullptr,GetModuleHandleW(nullptr),nullptr);
    if(!actionWindow)throw Error("无法创建扩展弹窗。");
    ShowWindow(actionWindow,SW_SHOW);
    CefWindowInfo info;
    info.SetAsChild(actionWindow,CefRect(0,0,width,height));
    info.runtime_style=CEF_RUNTIME_STYLE_CHROME;
    if(!CefBrowserHost::CreateBrowser(info,new PopupClient(item.origin),item.url,CefBrowserSettings{},nullptr,nullptr)){
        DestroyWindow(actionWindow);actionWindow=nullptr;
        throw Error("无法打开扩展页面。");
    }
}
