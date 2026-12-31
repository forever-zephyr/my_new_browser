// Use the same saved preferences as the history, toolbar and resource commands.
struct PreferenceCenter {
    HWND h{};
    int section=IDC_PREF_START;
    void check(int id,bool on){CheckDlgButton(h,id,on?BST_CHECKED:BST_UNCHECKED);}
#ifdef MB_CEF
    // Only boolean preferences are read. The host does not handle login data.
    void loginOption(int id,bool write){
        const char* key=id==IDC_PREF_SAVE_PROMPT?"credentials_enable_service":"credentials_enable_autosignin";
        auto context=CefRequestContext::GetGlobalContext();
        auto pref=context&&!current().temporary&&context->HasPreference(key)?context->GetPreference(key):nullptr;
        bool available=pref&&pref->GetType()==VTYPE_BOOL;
        bool editable=available&&context->CanSetPreference(key);
        EnableWindow(GetDlgItem(h,id),editable);
        if(!write){check(id,available&&pref->GetBool());return;}
        if(!editable)throw Error("内核未提供可修改的登录偏好");
        auto next=CefValue::Create();
        next->SetBool(IsDlgButtonChecked(h,id)==BST_CHECKED);
        CefString reason;
        if(!context->SetPreference(key,next,reason))throw Error("无法写入 Chromium 登录偏好");
        auto updated=context->GetPreference(key);
        if(!updated||updated->GetType()!=VTYPE_BOOL||updated->GetBool()!=next->GetBool())
            throw Error("内核未应用此项修改");
    }
#endif
    void syncControls(){
        CheckRadioButton(h,IDC_PREF_LOCAL,IDC_PREF_RESTORE,activity.restore?IDC_PREF_RESTORE:
                         startAtHome()?IDC_PREF_HOME:IDC_PREF_LOCAL);
        check(IDC_PREF_RECORD,activity.record);
        check(IDC_PREF_DARK,dark);
        check(IDC_PREF_BAR,desktop.bookmarkBar);
        check(IDC_PREF_PLAIN,desktop.plain);
        check(IDC_PREF_SITES,desktop.showSites);
        check(IDC_PREF_LAZY,desktop.lazyBackground);
        check(IDC_PREF_REUSE,desktop.reuseSiteProcesses);
        check(IDC_PREF_SCRIPT,config.javascript);
        check(IDC_PREF_AUTO,automaticUpdates());
#ifdef MB_CEF
        for(int id:{IDC_PREF_SAVE_PROMPT,IDC_PREF_AUTO_SIGNIN})loginOption(id,false);
#endif
        for(int id:{IDC_PREF_SAVE,IDC_PREF_URL,IDC_PREF_SCRIPT})EnableWindow(GetDlgItem(h,id),!syncing);
        bool updater=fs::is_regular_file(root.parent_path()/L"mb-update.exe");
        for(int id:{IDC_PREF_AUTO,IDC_PREF_UPDATE})EnableWindow(GetDlgItem(h,id),updater);
    }
    void select(int id){
        section=id;
        const wchar_t* notes[]={
            L"恢复会话会在本机保存网址和标签顺序。启动时只载入上次选中的网页。首页按钮始终使用上面保存的网址。",
            L"这些选项只保存在本机。新标签页由原生控件绘制，不会预先访问常用网站。",
#ifdef MB_CEF
            L"受保护站点照常加载。复用进程可能节省内存，同站网页也可能互相拖慢。手动休眠前请保存内容。",
#else
            L"阅读版只显示提取的文字和链接。手动休眠会释放后台文本，切回时重新加载。",
#endif
#ifdef MB_CEF
            L"关闭记录不会清除历史和网站数据。普通模式的登录偏好由 Chromium 管理。关闭保存提示不会删除密码或停用填充。",
#else
            L"关闭记录后，已有历史与恢复的标签仍会保留。书签和打开的标签仍可用于本地联想。",
#endif
            L"自动更新默认关闭。启用后，启动时连接 GitHub 下载新版，正常退出后安装。"
        };
        for(int n=IDC_PREF_LOCAL;n<=IDC_PREF_VERSION;++n){
            auto control=GetDlgItem(h,n);if(!control)continue;
            bool shown=(n-IDC_PREF_LOCAL)/10==id-IDC_PREF_START;
            if(n==IDC_PREF_SAVE_PROMPT||n==IDC_PREF_AUTO_SIGNIN){
#ifdef MB_CEF
                if(current().temporary)shown=false;
#else
                shown=false;
#endif
            }
#ifndef MB_CEF
            if(n==IDC_PREF_PERMISSIONS||n==IDC_PREF_LAZY||n==IDC_PREF_REUSE||n==IDC_PREF_SCRIPT||n==IDC_PREF_DOWNLOADS||n==IDC_PREF_EXTENSIONS)shown=false;
#endif
#ifdef MB_CEF
            if(n==IDC_PREF_PERMISSIONS)EnableWindow(control,!SitePermissions::target().empty());
#endif
            ShowWindow(control,shown?SW_SHOWNA:SW_HIDE);
        }
        auto title=value(GetDlgItem(h,id));
        SetDlgItemTextW(h,IDC_PREF_HEADING,title.c_str());
        SetDlgItemTextW(h,IDC_PREF_NOTE,notes[id-IDC_PREF_START]);
        for(int i=IDC_PREF_START;i<=IDC_PREF_TOOLS;++i)InvalidateRect(GetDlgItem(h,i),nullptr,TRUE);
    }
    void updateActivity(int id){
        auto previous=activity;
        if(id==IDC_PREF_RECORD)activity.record=!activity.record;
        else{
            activity.restore=id==IDC_PREF_RESTORE;
            if(!activity.restore)
                activity.startup=id==IDC_PREF_HOME?Activity::Startup::Home:Activity::Startup::Local;
        }
        try{persistActivity();}catch(...){activity=std::move(previous);throw;}
    }
    void handle(int id){
        if(id>=IDC_PREF_START&&id<=IDC_PREF_TOOLS){select(id);return;}
        if(id==IDOK||id==IDCANCEL){EndDialog(h,0);return;}
        if((id>=IDC_PREF_LOCAL&&id<=IDC_PREF_RESTORE)||id==IDC_PREF_RECORD)updateActivity(id);
#ifdef MB_CEF
        else if(id==IDC_PREF_SAVE_PROMPT||id==IDC_PREF_AUTO_SIGNIN)loginOption(id,true);
#endif
        else if(id==IDC_PREF_SAVE||id==IDC_PREF_SCRIPT){
            if(syncing)throw Error("同步结束后再修改此项");
            auto next=config;
            if(id==IDC_PREF_SAVE){
                auto raw=utf8(value(GetDlgItem(h,IDC_PREF_URL)));
                if(!is_url(raw))throw Error("请填写包含 http:// 或 https:// 的完整首页网址");
                // Preserve the effective legacy startup choice when changing only the URL.
                if(activity.startup==Activity::Startup::Automatic&&!activity.restore)
                    updateActivity(startAtHome()?IDC_PREF_HOME:IDC_PREF_LOCAL);
                next.home=raw;
            }else next.javascript=!config.javascript;
            save(file,next.dump());config=std::move(next);
            if(id==IDC_PREF_SAVE)SetDlgItemTextW(h,IDC_PREF_NOTE,L"已保存首页网址。点击工具栏的首页按钮即可访问。");
        }else if(id==IDC_PREF_DARK){
            save(root/L"theme.txt",dark?"light":"dark");theme(!dark);
            RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
        }else if(id==IDC_PREF_AUTO)toggleUpdates(h);
        else if(id==IDC_PREF_BAR||id==IDC_PREF_PLAIN||id==IDC_PREF_SITES||id==IDC_PREF_LAZY||id==IDC_PREF_REUSE){
            auto next=desktop;
            if(id==IDC_PREF_BAR)next.bookmarkBar=!next.bookmarkBar;
            if(id==IDC_PREF_PLAIN)next.plain=!next.plain;
            if(id==IDC_PREF_SITES)next.showSites=!next.showSites;
            if(id==IDC_PREF_REUSE)next.reuseSiteProcesses=!next.reuseSiteProcesses;
            if(id==IDC_PREF_LAZY)next.lazyBackground=!next.lazyBackground;
            saveDesktop(std::move(next));buildBookmarks();layout();
        }else{
            int action=id==IDC_PREF_PERMISSIONS?SiteAccess:id==IDC_PREF_TASKS?ResourceView:id==IDC_PREF_SLEEP?SleepTabs:
                id==IDC_PREF_EDIT?Customize:id==IDC_PREF_HISTORY?History:id==IDC_PREF_DOWNLOADS?Downloads:
                id==IDC_PREF_EXTENSIONS?Extensions:id==IDC_PREF_UPDATE?UpdateNow:0;
            if(action)EndDialog(h,action);
            return;
        }
        syncControls();
    }
    static INT_PTR CALLBACK proc(HWND hwnd,UINT m,WPARAM w,LPARAM l)try{
        if(m==WM_INITDIALOG){
            auto self=reinterpret_cast<PreferenceCenter*>(l);
            self->h=hwnd;SetWindowLongPtrW(hwnd,DWLP_USER,l);
            SendDlgItemMessageW(hwnd,IDC_PREF_URL,EM_SETLIMITTEXT,8192,0);
            SetDlgItemTextW(hwnd,IDC_PREF_URL,wide(config.home).c_str());
            SetDlgItemTextW(hwnd,IDC_PREF_VERSION,caption.c_str());
            SendDlgItemMessageW(hwnd,IDC_PREF_HEADING,WM_SETFONT,(WPARAM)searchFont,TRUE);
            self->syncControls();self->select(IDC_PREF_START);return TRUE;
        }
        auto self=reinterpret_cast<PreferenceCenter*>(GetWindowLongPtrW(hwnd,DWLP_USER));
        if(!self)return FALSE;
        if(m==WM_CLOSE){EndDialog(hwnd,0);return TRUE;}
        if(m==WM_DRAWITEM){
            auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(l);
            bool active=d.CtlID==self->section;
            auto r=d.rcItem;
            box(d.hDC,r,white);
            if(active||(d.itemState&ODS_SELECTED))box(d.hDC,r,field,14);
            r.left+=px(15);
            label(d.hDC,r,value(d.hwndItem),font,active?accent:ink,DT_LEFT);
            if(d.itemState&ODS_FOCUS)DrawFocusRect(d.hDC,&d.rcItem);
            return TRUE;
        }
        if(m==WM_CTLCOLORDLG||m==WM_CTLCOLORSTATIC||m==WM_CTLCOLOREDIT||m==WM_CTLCOLORBTN){
            auto dc=(HDC)w;
            COLORREF bg=m==WM_CTLCOLOREDIT?field:white;
            SetTextColor(dc,GetDlgCtrlID((HWND)l)==IDC_PREF_NOTE?muted:ink);
            SetBkColor(dc,bg);SetDCBrushColor(dc,bg);
            return (INT_PTR)GetStockObject(DC_BRUSH);
        }
        if(m==WM_COMMAND&&HIWORD(w)==BN_CLICKED){
            self->handle(LOWORD(w));return TRUE;
        }
        return FALSE;
    }catch(const std::exception& e){
        if(auto self=reinterpret_cast<PreferenceCenter*>(GetWindowLongPtrW(hwnd,DWLP_USER))){
            try{self->syncControls();}catch(...){EndDialog(hwnd,0);}
        }
        MessageBoxW(hwnd,wide(e.what()).c_str(),L"无法保存设置",MB_ICONWARNING);return TRUE;
    }
    void show(){
        auto action=DialogBoxParamW(reinterpret_cast<HINSTANCE>(&__ImageBase),MAKEINTRESOURCEW(IDD_PREFERENCES),
                                   win,proc,reinterpret_cast<LPARAM>(this));
        if(action<0)throw Error("无法打开设置窗口");
        if(action&&!quitting)PostMessageW(win,WM_COMMAND,action,0);
    }
};
