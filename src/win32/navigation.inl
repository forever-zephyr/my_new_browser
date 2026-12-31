// Only fetch an icon announced by this top-level page, using its own profile.
string siteOf(const string& url){
    if(!is_url(url))return {};
    return url.substr(0,url.find_first_of("/?#",url.find("://")+3));
}
struct Favicon final : CefDownloadImageCallback {
    int tab;
    string url;
    Favicon(int id,string path):tab(id),url(std::move(path)){}
    void OnDownloadImageFinished(const CefString&,int code,CefRefPtr<CefImage> image) override{
        auto p=findTab(tab);
        if(!p||p->iconUrl!=url||p->sleeping||code!=200||!image||image->GetWidth()>64||image->GetHeight()>64)return;
        p->icon.decodeImage(image.get());retitle();
    }
    IMPLEMENT_REFCOUNTING(Favicon);
};
bool routeLink(const CefString& target,cef_window_open_disposition_t disposition,bool gesture){
    if(gesture&&!quitting&&is_url(target.ToString())){
        auto next=std::make_unique<string>(target.ToString());
        if(PostMessageW(win,WM_APP+4,disposition==CEF_WOD_NEW_BACKGROUND_TAB,(LPARAM)next.get()))next.release();
    }
    return true;
}
int closingId{};
void advanceShutdown(){
    if(!quitting||closingId)return;
    // Ask pages one at a time. Keep download sources open for as long as possible.
    Tab* candidate=nullptr;
    for(auto& t:pages){
        if(t.pending||t.discarding)return;
        if(!t.web)continue;
        if(!candidate)candidate=&t;
        if(!downloads->busy(t.web->GetIdentifier())){candidate=&t;break;}
    }
    if(candidate){
        closingId=candidate->id;
        candidate->web->GetHost()->CloseBrowser(false);
    }else{
        downloads->cancelAll();
        closeAction();
        tryExit();
    }
}
