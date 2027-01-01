// Use the same saved preferences as the history, toolbar and resource commands.
struct PreferenceCenter {
    HWND h{};
    int section=IDC_PREF_START;
    bool highContrast=false;
    static COLORREF rail(){return dark?strip:art::sky;}
    static COLORREF highlight(){return dark?RGB(40,67,104):RGB(213,230,255);}
    static void background(HWND hwnd,HDC dc){
        RECT r{};GetClientRect(hwnd,&r);
        box(dc,r,white);
        RECT railRect{0,0,120,0};MapDialogRect(hwnd,&railRect);
        railRect.bottom=r.bottom;
        box(dc,railRect,rail());
        RECT heading{132,38,427,39};MapDialogRect(hwnd,&heading);
        heading.bottom=heading.top+px(1);
        box(dc,heading,dark?field:strip);
        auto input=GetDlgItem(hwnd,IDC_PREF_URL);
        if(input&&(GetWindowLongPtrW(input,GWL_STYLE)&WS_VISIBLE)){
            RECT rect{132,137,353,158};MapDialogRect(hwnd,&rect);
            bool focused=GetFocus()==input;
            box(dc,rect,focused?accent:dark?field:strip,12);
            int edge=px(focused?2:1);
            InflateRect(&rect,-edge,-edge);box(dc,rect,field,11);
        }
        RECT brandRect{12,10,112,35};MapDialogRect(hwnd,&brandRect);
        art::icon(dc,Tabs,brandRect.left+px(18),(brandRect.top+brandRect.bottom)/2,px(32),accent);
        brandRect.left+=px(44);
        label(dc,brandRect,L"My Browser",searchFont,ink,DT_LEFT);
    }
    static void paintButton(HWND child,HDC dc,int primaryId){
        RECT r{};GetClientRect(child,&r);
        int id=GetDlgCtrlID(child);
        auto style=GetWindowLongPtrW(child,GWL_STYLE)&BS_TYPEMASK;
        bool radio=style==BS_AUTORADIOBUTTON;
        bool enabled=IsWindowEnabled(child)!=FALSE;
        bool down=(SendMessageW(child,BM_GETSTATE,0,0)&BST_PUSHED)!=0;
        bool focused=GetFocus()==child;
        bool keyboard=focused&&!(SendMessageW(child,WM_QUERYUISTATE,0,0)&UISF_HIDEFOCUS);
        box(dc,r,white);
        if(radio||style==BS_AUTOCHECKBOX){
            if(keyboard)box(dc,r,field,10);
            bool checked=SendMessageW(child,BM_GETCHECK,0,0)==BST_CHECKED;
            auto tint=!enabled?muted:checked||focused?accent:muted;
            int mid=r.bottom/2;
            RECT mark{px(2),mid-px(9),px(20),mid+px(9)};
            if(keyboard)OffsetRect(&mark,px(4),0);
            box(dc,mark,tint,radio?9:5);
            InflateRect(&mark,-px(2),-px(2));
            if(!checked||radio)box(dc,mark,down?highlight():white,radio?7:3);
            if(checked&&radio){
                InflateRect(&mark,-px(3),-px(3));box(dc,mark,tint,4);
            }else if(checked){
                art::Canvas g(dc,mark.left,mark.top,mark.right-mark.left,mark.bottom-mark.top,4,14,14);
                auto pen=CreatePen(PS_SOLID,g.X(2),white);
                auto old=SelectObject(g.dc,pen);
                art::PointF points[]={{2,7},{5,10},{12,3}};
                g.path(points,3,false);SelectObject(g.dc,old);DeleteObject(pen);
            }
            r.left=px(34);
            label(dc,r,value(child),font,enabled?ink:muted,DT_LEFT);
        }else{
            bool primary=enabled&&(primaryId?id==primaryId:id==IDOK||id==IDC_PREF_SAVE);
            if(keyboard){
                box(dc,r,accent,20);InflateRect(&r,-px(2),-px(2));
                box(dc,r,white,18);InflateRect(&r,-px(2),-px(2));
            }
            box(dc,r,primary?accent:down||focused?highlight():field,20);
            if(primary&&down){
                InflateRect(&r,-px(3),-px(3));box(dc,r,highlight(),17);
            }
            label(dc,r,value(child),font,!enabled?muted:primary&&!down?white:accent);
        }
    }
    // Only replace painting. Win32 still handles focus, keyboard, accessibility and BM_CLICK.
    static LRESULT CALLBACK buttonProc(HWND child,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR primaryId){
        if(m==WM_NCDESTROY)RemoveWindowSubclass(child,buttonProc,1);
        if(m==WM_ERASEBKGND)return 1;
        if(m==WM_PAINT||m==WM_PRINTCLIENT){
            PAINTSTRUCT ps{};
            HDC dc=m==WM_PAINT?BeginPaint(child,&ps):reinterpret_cast<HDC>(w);
            int saved=SaveDC(dc);
            paintButton(child,dc,int(primaryId));
            RestoreDC(dc,saved);
            if(m==WM_PAINT)EndPaint(child,&ps);
            return 0;
        }
        auto result=DefSubclassProc(child,m,w,l);
        if(m==WM_SETTEXT||m==BM_SETCHECK||m==BM_SETSTATE||m==BM_SETSTYLE||m==WM_ENABLE||
           m==WM_SETFOCUS||m==WM_KILLFOCUS||m==WM_UPDATEUISTATE)
            InvalidateRect(child,nullptr,FALSE);
        return result;
    }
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
        wstring idle=desktop.sleepMinutes?L"自动休眠    ·    "+std::to_wstring(desktop.sleepMinutes)+L" 分钟后…":
                                           L"自动休眠    ·    已关闭…";
        SetDlgItemTextW(h,IDC_PREF_IDLE,idle.c_str());
        check(IDC_PREF_SCRIPT,config.javascript);
        check(IDC_PREF_AUTO,automaticUpdates());
#ifdef MB_CEF
        for(int id:{IDC_PREF_SAVE_PROMPT,IDC_PREF_AUTO_SIGNIN})loginOption(id,false);
#endif
        for(int id:{IDC_PREF_SAVE,IDC_PREF_URL,IDC_PREF_SCRIPT,IDC_PREF_BACKUP,IDC_PREF_RESTORE_FILE,IDC_PREF_SHARED_EXPORT,IDC_PREF_SHARED_IMPORT,IDC_PREF_CHROME})EnableWindow(GetDlgItem(h,id),!syncing);
        bool updater=fs::is_regular_file(root.parent_path()/L"mb-update.exe");
        for(int id:{IDC_PREF_AUTO,IDC_PREF_UPDATE})EnableWindow(GetDlgItem(h,id),updater);
    }
    void select(int id){
        section=id;
        const wchar_t* notes[]={
            L"恢复会话会在本机保存网址和标签顺序。启动时只载入上次选中的网页。首页按钮始终使用上面保存的网址。",
            L"这些选项只保存在本机。新标签页由原生控件绘制，不会预先访问常用网站。",
#ifdef MB_CEF
            L"同站网页共享进程可能互相拖慢。休眠前请保存表单。固定标签和受保护站点会保持打开。",
#else
            L"阅读版只显示提取的文字和链接。手动休眠会释放后台文本，切回时重新加载。",
#endif
#ifdef MB_CEF
            L"关闭记录不会清除历史和网站数据。普通模式的登录偏好由 Chromium 管理。关闭保存提示不会删除密码或停用填充。",
#else
            L"关闭记录后，已有历史与恢复的标签仍会保留。书签和打开的标签仍可用于本地联想。",
#endif
            L"自动更新默认关闭。启用后，启动时连接 GitHub 下载新版，正常退出后安装。",
            L"备份文件含明文网址，请妥善保管。不会导出历史、标签、密码、网站数据或扩展授权。导入前可选择只合并书签。"
        };
        for(int n=IDC_PREF_LOCAL;n<=IDC_PREF_CHROME;++n){
            auto control=GetDlgItem(h,n);if(!control)continue;
            bool shown=n>=IDC_PREF_BACKUP?id==IDC_PREF_TRANSFER:
                (n-IDC_PREF_LOCAL)/10==id-IDC_PREF_START;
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
        RedrawWindow(h,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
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
        if(id>=IDC_PREF_START&&id<=IDC_PREF_TRANSFER){select(id);return;}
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
        }else if(id==IDC_PREF_IDLE){
            if(DialogBoxParamW(reinterpret_cast<HINSTANCE>(&__ImageBase),MAKEINTRESOURCEW(IDD_IDLE),
                               h,IdleOptions::proc,0)<0)throw Error("无法打开自动休眠设置");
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
                id==IDC_PREF_RECENT?SleepOlder:id==IDC_PREF_EDIT?Customize:id==IDC_PREF_HISTORY?History:id==IDC_PREF_DOWNLOADS?Downloads:
                id==IDC_PREF_EXTENSIONS?Extensions:id==IDC_PREF_UPDATE?UpdateNow:
                id==IDC_PREF_BACKUP?BackupProfile:id==IDC_PREF_RESTORE_FILE?RestoreProfile:
                id==IDC_PREF_SHARED_EXPORT?Export:id==IDC_PREF_SHARED_IMPORT?Import:id==IDC_PREF_CHROME?ImportChrome:0;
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
            HIGHCONTRASTW hc{sizeof(hc)};
            self->highContrast=SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0)&&
                               (hc.dwFlags&HCF_HIGHCONTRASTON);
            if(!self->highContrast){
                auto input=GetDlgItem(hwnd,IDC_PREF_URL);
                SetWindowLongPtrW(input,GWL_STYLE,GetWindowLongPtrW(input,GWL_STYLE)&~WS_BORDER);
                SetWindowLongPtrW(input,GWL_EXSTYLE,GetWindowLongPtrW(input,GWL_EXSTYLE)&~WS_EX_CLIENTEDGE);
                RECT inner{139,143,346,154};MapDialogRect(hwnd,&inner);
                SetWindowPos(input,nullptr,inner.left,inner.top,inner.right-inner.left,inner.bottom-inner.top,
                             SWP_FRAMECHANGED|SWP_NOZORDER|SWP_NOACTIVATE);
                for(auto child=GetWindow(hwnd,GW_CHILD);child;child=GetWindow(child,GW_HWNDNEXT)){
                    if(GetDlgCtrlID(child)<IDC_PREF_LOCAL&&GetDlgCtrlID(child)!=IDOK)continue;
                    wchar_t name[32]{};
                    GetClassNameW(child,name,32);
                    if(lstrcmpiW(name,L"Button")==0)SetWindowSubclass(child,buttonProc,1,0);
                }
                for(int id:{IDC_PREF_NOTE,IDC_PREF_VERSION,IDC_PREF_URL_LABEL,IDC_PREF_URL,IDC_PREF_BACKUP_INFO,IDC_PREF_SHARED_INFO})
                    SendDlgItemMessageW(hwnd,id,WM_SETFONT,(WPARAM)smallFont,TRUE);
            }
            self->syncControls();self->select(IDC_PREF_START);return TRUE;
        }
        auto self=reinterpret_cast<PreferenceCenter*>(GetWindowLongPtrW(hwnd,DWLP_USER));
        if(!self)return FALSE;
        if(m==WM_CLOSE){EndDialog(hwnd,0);return TRUE;}
        if(m==WM_ERASEBKGND&&!self->highContrast){
            background(hwnd,reinterpret_cast<HDC>(w));return TRUE;
        }
        if(m==WM_DRAWITEM){
            auto& d=*reinterpret_cast<DRAWITEMSTRUCT*>(l);
            bool active=d.CtlID==self->section;
            auto r=d.rcItem;
            auto tint=active?accent:ink;
            if(self->highContrast){
                box(d.hDC,r,GetSysColor(active?COLOR_HIGHLIGHT:COLOR_BTNFACE));
                tint=GetSysColor(active?COLOR_HIGHLIGHTTEXT:COLOR_BTNTEXT);
            }else{
                box(d.hDC,r,rail());
                if((d.itemState&ODS_FOCUS)&&!(d.itemState&ODS_NOFOCUSRECT)){
                    box(d.hDC,r,accent,22);
                    InflateRect(&r,-px(2),-px(2));
                }
                box(d.hDC,r,active||(d.itemState&ODS_SELECTED)?highlight():rail(),22);
            }
            art::icon(d.hDC,d.CtlID==IDC_PREF_START?Home:d.CtlID,px(25),(r.top+r.bottom)/2,px(20),tint);
            r.left+=px(46);
            label(d.hDC,r,value(d.hwndItem),font,tint,DT_LEFT);
            if(self->highContrast&&(d.itemState&ODS_FOCUS))DrawFocusRect(d.hDC,&r);
            return TRUE;
        }
        if(m==WM_CTLCOLORDLG||m==WM_CTLCOLORSTATIC||m==WM_CTLCOLOREDIT||m==WM_CTLCOLORBTN){
            if(self->highContrast)return FALSE;
            auto dc=(HDC)w;
            COLORREF bg=m==WM_CTLCOLOREDIT?field:white;
            SetTextColor(dc,GetDlgCtrlID((HWND)l)==IDC_PREF_NOTE?muted:ink);
            SetBkColor(dc,bg);SetDCBrushColor(dc,bg);
            return (INT_PTR)GetStockObject(DC_BRUSH);
        }
        if(m==WM_COMMAND&&LOWORD(w)==IDC_PREF_URL&&(HIWORD(w)==EN_SETFOCUS||HIWORD(w)==EN_KILLFOCUS)){
            RECT rect{132,137,353,158};MapDialogRect(hwnd,&rect);
            RedrawWindow(hwnd,&rect,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
            return TRUE;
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
