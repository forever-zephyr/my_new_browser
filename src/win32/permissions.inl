// Only change an explicit, loaded top-level origin in the selected profile.
// Grants are left to Chromium's own permission prompts and system policy.
struct SitePermissions {
    static constexpr cef_content_setting_types_t types[]={
        CEF_CONTENT_SETTING_TYPE_NOTIFICATIONS,
        CEF_CONTENT_SETTING_TYPE_MEDIASTREAM_MIC,
        CEF_CONTENT_SETTING_TYPE_MEDIASTREAM_CAMERA
    };
    CefRefPtr<CefRequestContext> context;
    string origin;
    int tab{};
    static string target(){
        if(pages.empty()||!current().web||current().web->IsLoading())return {};
        auto frame=current().web->GetMainFrame();
        if(!frame||!frame->IsValid())return {};
        auto site=siteOf(frame->GetURL().ToString());
        if(site.empty()||site!=siteOf(current().url))return {};
        if(site.starts_with("https://"))return site;
        for(string local:{"http://localhost","http://127.0.0.1","http://[::1]"})
            if(site==local||site.starts_with(local+":"))return site;
        return {};
    }
    static INT_PTR CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){
        if(msg==WM_INITDIALOG){
            auto self=reinterpret_cast<SitePermissions*>(l);
            SetDlgItemTextW(h,IDC_SITE_ORIGIN,wide(self->origin).c_str());
            SetDlgItemTextW(h,IDC_SITE_SCOPE,current().temporary?
                L"临时浏览。更改仅用于本次临时会话。刷新网页后再试，系统或管理员仍可能限制权限。":
                L"仅更改此来源的 Chromium 设置。刷新网页后再试。恢复默认会清除此项网站例外，系统或管理员仍可能限制权限。");
            for(int i=0;i<3;++i){
                auto state=self->context->GetContentSetting(self->origin,self->origin,types[i]);
                auto name=state==CEF_CONTENT_SETTING_VALUE_BLOCK?L"已阻止":
                          state==CEF_CONTENT_SETTING_VALUE_ALLOW?L"已允许":
                          state==CEF_CONTENT_SETTING_VALUE_ASK?L"询问":L"默认";
                SetDlgItemTextW(h,IDC_NOTIFY_STATE+i,name);
                EnableWindow(GetDlgItem(h,IDC_NOTIFY_BLOCK+i),state!=CEF_CONTENT_SETTING_VALUE_BLOCK);
            }
            return TRUE;
        }
        if(msg==WM_CLOSE){EndDialog(h,0);return TRUE;}
        if(msg==WM_COMMAND){
            int id=LOWORD(w);
            if(id==IDCANCEL){EndDialog(h,0);return TRUE;}
            if(id>=IDC_NOTIFY_BLOCK&&id<=IDC_CAMERA_DEFAULT){EndDialog(h,id);return TRUE;}
        }
        return FALSE;
    }
    void show(){
        origin=target();
        if(origin.empty()){note("请在 HTTPS 或本地网页加载完成后管理网站权限");return;}
        tab=current().id;
        context=current().web->GetHost()->GetRequestContext();
        if(!context||current().temporary!=context->GetCachePath().empty())
            throw Error("无法确认网站权限的存储范围");
        int id=int(DialogBoxParamW(reinterpret_cast<HINSTANCE>(&__ImageBase),MAKEINTRESOURCEW(IDD_PERMISSIONS),
                                   win,proc,reinterpret_cast<LPARAM>(this)));
        if(id<0)throw Error("无法打开网站权限");
        if(!id||quitting)return;
        if(pages.empty()||current().id!=tab||target()!=origin||
           !context->IsSame(current().web->GetHost()->GetRequestContext())){
            note("页面已改变，未修改权限");return;
        }
        int index=(id-IDC_NOTIFY_BLOCK)%3;
        context->SetContentSetting(origin,origin,types[index],id>=IDC_NOTIFY_DEFAULT?
            CEF_CONTENT_SETTING_VALUE_DEFAULT:CEF_CONTENT_SETTING_VALUE_BLOCK);
        note("已提交权限更改。刷新网页后生效，可重新打开网站权限查看结果。");
    }
};
