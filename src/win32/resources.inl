// Hold the CEF task observer only while the resource dialog is open.
struct Resources {
    HWND h{},returnFocus{};
    std::vector<int> ids;
    std::vector<wstring> rows;
    ULONGLONG opened{};
#ifdef MB_CEF
    CefRefPtr<CefTaskManager> manager;
#endif
    Tab* chosen(){
        int row=int(SendDlgItemMessageW(h,IDC_TASKS,LB_GETCURSEL,0,0));
        return row>=0&&row<int(ids.size())?findTab(ids[row]):nullptr;
    }
    wstring measurement(Tab& p){
#ifdef MB_CEF
        if(!manager||!p.web)return L"—";
        auto key=manager->GetTaskIdForBrowserId(p.web->GetIdentifier());
        CefTaskInfo info;
        if(key<0||!manager->GetTaskInfo(key,info)||info.memory<=0)
            return GetTickCount64()-opened<5000?L"采样中":L"暂无数据";
        return std::to_wstring(info.memory/1048576)+L" MiB    CPU "+
               std::to_wstring(int(std::round(info.cpu_usage)))+L"%";
#else
        return std::to_wstring((p.page.text.size()+1023)/1024)+L" KiB 文本";
#endif
    }
    void describe(){
        auto p=chosen();
        auto origin=p?siteOf(p->url):string();
        bool keep=desktop.protectedSites.contains(origin);
        SetDlgItemTextW(h,IDC_PROTECT,keep?L"解除站点保护":L"保护此站点");
        EnableWindow(GetDlgItem(h,IDC_PROTECT),p&&!p->temporary&&!origin.empty());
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
        std::vector<int> nextIds;
        std::vector<wstring> nextRows;
        for(auto& tab:pages){
            nextIds.push_back(tab.id);
            wstring state=&tab==&current()?L"当前":tab.deferred?L"待加载":tab.sleeping?L"已休眠":tab.url.empty()?L"本地":L"后台";
            if(tab.temporary)state+=L" · 临时";
            if(tab.pinned)state+=L" · 固定";
            if(desktop.protectedSites.contains(siteOf(tab.url)))state+=L" · 保护";
            if(tab.loading)state+=L" · 加载中";
            auto title=wide(tab.url.empty()?"新标签页":tab.title.empty()?tab.url:tab.title);
            for(auto& ch:title)if(ch<' ')ch=L' ';
            nextRows.push_back(state+L"\t"+measurement(tab)+L"\t"+title);
        }
        if(nextIds==ids&&nextRows==rows){describe();return;}
        SendMessageW(list,WM_SETREDRAW,FALSE,0);
        SendMessageW(list,LB_RESETCONTENT,0,0);
        rows.swap(nextRows);ids.swap(nextIds);
        for(const auto& line:rows)SendMessageW(list,LB_ADDSTRING,0,(LPARAM)line.c_str());
        SendMessageW(list,LB_SETCURSEL,index,0);SendMessageW(list,LB_SETTOPINDEX,top,0);
        SendMessageW(list,WM_SETREDRAW,TRUE,0);InvalidateRect(list,nullptr,TRUE);
        describe();
    }
    void close(){
        if(!h)return;
        auto dialog=h;
        EnableWindow(win,TRUE);
        DestroyWindow(dialog);
        SetForegroundWindow(win);
        if(returnFocus&&IsChild(win,returnFocus)&&IsWindowVisible(returnFocus)&&IsWindowEnabled(returnFocus)){
            SetFocus(returnFocus);return;
        }
#ifdef MB_CEF
        if(!quitting&&!pages.empty()&&current().web)current().web->GetHost()->SetFocus(true);
#endif
    }
    static LRESULT CALLBACK keys(HWND child,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){
        if(m==WM_NCDESTROY)RemoveWindowSubclass(child,keys,1);
        if(m==WM_KEYDOWN){
            HWND top=GetParent(child);
            if(w==VK_ESCAPE){PostMessageW(top,WM_CLOSE,0,0);return 0;}
            if(w==VK_TAB){SetFocus(GetNextDlgTabItem(top,child,GetKeyState(VK_SHIFT)<0));return 0;}
            if(w==VK_RETURN){
                int id=GetDlgCtrlID(child);
                PostMessageW(top,WM_COMMAND,id==IDC_TASKS?IDOK:id,0);return 0;
            }
        }
        return DefSubclassProc(child,m,w,l);
    }
    static INT_PTR CALLBACK proc(HWND hwnd,UINT m,WPARAM w,LPARAM l)try{
        if(m==WM_INITDIALOG){
            auto self=reinterpret_cast<Resources*>(l);
            self->h=hwnd;SetWindowLongPtrW(hwnd,DWLP_USER,l);
            self->opened=GetTickCount64();
            int stops[]={112,222};
            SendDlgItemMessageW(hwnd,IDC_TASKS,LB_SETTABSTOPS,2,(LPARAM)stops);
            for(int id:{IDC_TASKS,IDC_DISCARD,IDC_PROTECT,IDC_LAZY_BACKGROUND,IDOK,IDCANCEL})
                SetWindowSubclass(GetDlgItem(hwnd,id),keys,1,0);
#ifdef MB_CEF
            CheckDlgButton(hwnd,IDC_LAZY_BACKGROUND,desktop.lazyBackground?BST_CHECKED:BST_UNCHECKED);
            self->manager=CefTaskManager::GetTaskManager();
            SetTimer(hwnd,1,1500,nullptr);
#else
            ShowWindow(GetDlgItem(hwnd,IDC_LAZY_BACKGROUND),SW_HIDE);
#endif
            self->refresh();return TRUE;
        }
        auto self=reinterpret_cast<Resources*>(GetWindowLongPtrW(hwnd,DWLP_USER));
        if(!self)return FALSE;
        if(m==WM_NCDESTROY){
#ifdef MB_CEF
            self->manager=nullptr;
#endif
            self->ids.clear();self->rows.clear();self->h=nullptr;return FALSE;
        }
        if(m==WM_TIMER&&w==1){self->refresh();return TRUE;}
        if(m==WM_CLOSE||(m==WM_COMMAND&&LOWORD(w)==IDCANCEL)){self->close();return TRUE;}
        if(m!=WM_COMMAND)return FALSE;
        auto p=self->chosen();
        int id=LOWORD(w);
        if(id==IDC_LAZY_BACKGROUND){
            auto next=desktop;
            next.lazyBackground=!next.lazyBackground;
            try{saveDesktop(std::move(next));}
            catch(...){CheckDlgButton(hwnd,id,desktop.lazyBackground?BST_CHECKED:BST_UNCHECKED);throw;}
            CheckDlgButton(hwnd,id,desktop.lazyBackground?BST_CHECKED:BST_UNCHECKED);
            return TRUE;
        }
        if(!p)return FALSE;
        if(id==IDC_TASKS&&HIWORD(w)==LBN_SELCHANGE){self->describe();return TRUE;}
        if(id==IDC_PROTECT&&!p->temporary){
            auto key=siteOf(p->url);
            if(key.empty())return TRUE;
            auto next=desktop;
            if(!next.protectedSites.erase(key))next.protectedSites.insert(key);
            saveDesktop(std::move(next));self->refresh();return TRUE;
        }
        if(id==IDOK||(id==IDC_TASKS&&HIWORD(w)==LBN_DBLCLK)||id==IDC_DISCARD){
            int target=p->id;
            self->close();
            p=findTab(target);
            if(!p||quitting)return TRUE;
            if(id==IDC_DISCARD){if(canDiscard(*p))sleepBackground(target);}
            else {selected=int(p-pages.data());showPage();}
            return TRUE;
        }
        return FALSE;
    }catch(const std::exception& e){MessageBoxW(hwnd,wide(e.what()).c_str(),L"标签页资源",MB_ICONWARNING);return TRUE;}
    void show(){
        if(h){SetForegroundWindow(h);return;}
        auto focused=GetFocus();
        returnFocus=focused==bar||focused==search||(inpage::strip&&IsChild(inpage::strip,focused))?focused:nullptr;
        // A modal Win32 message loop can starve Chromium's sampling work.
        if(!CreateDialogParamW(reinterpret_cast<HINSTANCE>(&__ImageBase),MAKEINTRESOURCEW(IDD_RESOURCES),
                               win,proc,(LPARAM)this))throw Error("Cannot open resources");
        EnableWindow(win,FALSE);
        ShowWindow(h,SW_SHOW);SetFocus(GetDlgItem(h,IDC_TASKS));
    }
};
Resources resources;
