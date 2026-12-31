// Hold the CEF task observer only while the resource dialog is open.
struct Resources {
    HWND h{};
    std::vector<int> ids;
    int target{};
#ifdef MB_CEF
    CefRefPtr<CefTaskManager> manager;
#endif
    Tab* chosen(){
        int row=int(SendDlgItemMessageW(h,IDC_TASKS,LB_GETCURSEL,0,0));
        return row>=0&&row<int(ids.size())?findTab(ids[row]):nullptr;
    }
    wstring measurement(Tab& p){
#ifdef MB_CEF
        if(!manager||!p.web)return L"";
        auto key=manager->GetTaskIdForBrowserId(p.web->GetIdentifier());
        CefTaskInfo info;
        if(key<0||!manager->GetTaskInfo(key,info)||info.memory<0)return L"采样中    ";
        return std::to_wstring(info.memory/1048576)+L" MiB    CPU "+
               std::to_wstring(int(std::round(info.cpu_usage)))+L"%    ";
#else
        return std::to_wstring((p.page.text.size()+1023)/1024)+L" KiB 文本    ";
#endif
    }
    void describe(){
        auto p=chosen();
        auto origin=p?siteOf(p->url):string();
        bool keep=desktop.protectedSites.contains(origin);
        SetDlgItemTextW(h,IDC_PROTECT,keep?L"解除站点保护":L"保护此站点");
        EnableWindow(GetDlgItem(h,IDC_PROTECT),!origin.empty());
        EnableWindow(GetDlgItem(h,IDC_DISCARD),p&&canDiscard(*p));
        EnableWindow(GetDlgItem(h,IDOK),p!=nullptr);
#ifdef MB_CEF
        wstring info=L"数据显示主任务的进程占用，多个标签可能共用进程，请勿相加。";
#else
        wstring info=L"阅读版显示提取文本的 UTF-8 字节数，不含链接、控件和进程开销。";
#endif
        info+=L"\n"+(origin.empty()?wstring(L"本地新标签页"):wide(origin));
        SetDlgItemTextW(h,IDC_TASK_INFO,info.c_str());
    }
    void refresh(){
        auto list=GetDlgItem(h,IDC_TASKS);
        int index=selected,top=int(SendMessageW(list,LB_GETTOPINDEX,0,0));
        if(auto p=chosen())index=int(p-pages.data());
        SendMessageW(list,WM_SETREDRAW,FALSE,0);
        SendMessageW(list,LB_RESETCONTENT,0,0);ids.clear();
        for(auto& tab:pages){
            ids.push_back(tab.id);
            wstring state=&tab==&current()?L"当前":tab.sleeping?L"已休眠":tab.url.empty()?L"本地":L"后台";
            if(tab.pinned)state+=L" · 固定";
            if(desktop.protectedSites.contains(siteOf(tab.url)))state+=L" · 保护";
            if(tab.loading)state+=L" · 加载中";
            auto line=state+L"    "+measurement(tab)+wide(tab.url.empty()?"新标签页":tab.title.empty()?tab.url:tab.title);
            SendMessageW(list,LB_ADDSTRING,0,(LPARAM)line.c_str());
        }
        SendMessageW(list,LB_SETCURSEL,index,0);SendMessageW(list,LB_SETTOPINDEX,top,0);
        SendMessageW(list,WM_SETREDRAW,TRUE,0);InvalidateRect(list,nullptr,TRUE);
        describe();
    }
    static INT_PTR CALLBACK proc(HWND hwnd,UINT m,WPARAM w,LPARAM l)try{
        if(m==WM_INITDIALOG){
            auto self=reinterpret_cast<Resources*>(l);
            self->h=hwnd;SetWindowLongPtrW(hwnd,DWLP_USER,l);
#ifdef MB_CEF
            self->manager=CefTaskManager::GetTaskManager();
            SetTimer(hwnd,1,1500,nullptr);
#endif
            self->refresh();return TRUE;
        }
        auto self=reinterpret_cast<Resources*>(GetWindowLongPtrW(hwnd,DWLP_USER));
        if(!self)return FALSE;
        if(m==WM_TIMER&&w==1){self->refresh();return TRUE;}
        if(m==WM_CLOSE||(m==WM_COMMAND&&LOWORD(w)==IDCANCEL)){EndDialog(hwnd,IDCANCEL);return TRUE;}
        if(m!=WM_COMMAND)return FALSE;
        auto p=self->chosen();
        int id=LOWORD(w);
        if(!p)return FALSE;
        if(id==IDC_TASKS&&HIWORD(w)==LBN_SELCHANGE){self->describe();return TRUE;}
        if(id==IDC_PROTECT){
            auto key=siteOf(p->url);
            if(key.empty())return TRUE;
            auto next=desktop;
            if(!next.protectedSites.erase(key))next.protectedSites.insert(key);
            saveDesktop(std::move(next));self->refresh();return TRUE;
        }
        if(id==IDOK||(id==IDC_TASKS&&HIWORD(w)==LBN_DBLCLK)||id==IDC_DISCARD){
            self->target=p->id;
            EndDialog(hwnd,id==IDC_DISCARD?IDC_DISCARD:IDOK);return TRUE;
        }
        return FALSE;
    }catch(const std::exception& e){MessageBoxW(hwnd,wide(e.what()).c_str(),L"标签页资源",MB_ICONWARNING);return TRUE;}
    void show(){
        auto action=DialogBoxParamW(reinterpret_cast<HINSTANCE>(&__ImageBase),MAKEINTRESOURCEW(IDD_RESOURCES),win,proc,(LPARAM)this);
#ifdef MB_CEF
        manager=nullptr;
#endif
        auto p=findTab(target);
        if(!p||quitting)return;
        if(action==IDOK){selected=int(p-pages.data());showPage();}
        else if(action==IDC_DISCARD&&canDiscard(*p))sleepBackground(target);
    }
};
