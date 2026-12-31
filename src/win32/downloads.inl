// All methods, including CEF notifications, run on the browser UI thread.
class DownloadManager final : public CefDownloadHandler {
    struct Transfer {
        uint32_t id;
        int owner;
        wstring name,path,progress;
        CefRefPtr<CefDownloadItemCallback> control;
        bool active=true,paused=false,complete=false,announced=false;
        int percent=-1;
        bool dirty=false;
    };
    std::vector<Transfer> jobs;
    HWND dialog{};
    bool scheduled=false;
    int selection(){
        return dialog?int(SendDlgItemMessageW(dialog,IDC_DL_LIST,LB_GETCURSEL,0,0)):-1;
    }
    int selectedJob(){
        int i=selection();
        return i>=0&&i<int(jobs.size())?int(jobs[i].id):-1;
    }
    int indexOf(int job){
        for(int n=0;n<int(jobs.size());++n)if(int(jobs[n].id)==job)return n;
        return 0;
    }
    void badge(){
        int level=-1;
        for(auto& t:jobs)if(t.active){level=std::max(0,t.percent);break;}
        if(level!=downloadLevel){
            downloadLevel=level;
            if(auto b=GetDlgItem(win,Downloads))InvalidateRect(b,nullptr,FALSE);
        }
    }
    void details(){
        int i=selection();
        Transfer* job=i>=0&&i<int(jobs.size())?&jobs[i]:nullptr;
        bool canControl=job&&job->active&&job->control;
        EnableWindow(GetDlgItem(dialog,IDC_DL_PAUSE),canControl);
        EnableWindow(GetDlgItem(dialog,IDC_DL_CANCEL),canControl);
        EnableWindow(GetDlgItem(dialog,IDC_DL_FOLDER),job&&job->complete&&!job->path.empty());
        EnableWindow(GetDlgItem(dialog,IDC_DL_CLEAR),std::any_of(jobs.begin(),jobs.end(),[](auto& t){return !t.active;}));
        SetDlgItemTextW(dialog,IDC_DL_PAUSE,job&&job->paused?L"继续":L"暂停");
        SetDlgItemTextW(dialog,IDC_DL_INFO,job?(job->progress+L"\r\n"+job->path).c_str():L"暂无下载记录。清除记录会保留磁盘上的文件。");
    }
    void refresh(int index,bool rebuild=true){
        badge();
        if(!dialog)return;
        if(scheduled){KillTimer(dialog,1);scheduled=false;}
        HWND list=GetDlgItem(dialog,IDC_DL_LIST);
        int top=int(SendMessageW(list,LB_GETTOPINDEX,0,0));
        SendMessageW(list,WM_SETREDRAW,FALSE,0);
        if(rebuild)SendMessageW(list,LB_RESETCONTENT,0,0);
        for(int n=0;n<int(jobs.size());++n){
            auto& t=jobs[n];
            if(!rebuild&&!t.dirty)continue;
            auto line=t.progress+L"    "+t.name;
            if(!rebuild)SendMessageW(list,LB_DELETESTRING,n,0);
            SendMessageW(list,LB_INSERTSTRING,n,(LPARAM)line.c_str());
            t.dirty=false;
        }
        if(!jobs.empty()){
            SendMessageW(list,LB_SETTOPINDEX,top,0);
            SendMessageW(list,LB_SETCURSEL,std::clamp(index,0,int(jobs.size())-1),0);
        }
        SendMessageW(list,WM_SETREDRAW,TRUE,0);
        InvalidateRect(list,nullptr,TRUE);
        details();
    }
    void command(int id){
        if(id==IDOK||id==IDCANCEL){DestroyWindow(dialog);return;}
        if(id==IDC_DL_LIST){details();return;}
        int i=selection();
        if(id==IDC_DL_CLEAR){
            int job=selectedJob();
            std::erase_if(jobs,[](const auto& t){return !t.active;});
            refresh(indexOf(job));return;
        }
        if(i<0||i>=int(jobs.size()))return;
        const auto& t=jobs[i];
        auto control=t.control;
        if(id==IDC_DL_FOLDER&&t.complete&&!t.path.empty()){
            auto folder=fs::path(t.path).parent_path();
            std::error_code ec;
            if(!folder.is_absolute() || !fs::is_directory(folder,ec) ||
               (INT_PTR)ShellExecuteW(dialog,L"open",folder.c_str(),nullptr,nullptr,SW_SHOW)<=32)
                MessageBoxW(dialog,L"无法打开保存目录。",L"下载管理",MB_ICONWARNING);
        }else if(control&&id==IDC_DL_CANCEL)control->Cancel();
        else if(control&&id==IDC_DL_PAUSE){
            if(t.paused)control->Resume();else control->Pause();
        }
    }
    static INT_PTR CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
        if(m==WM_INITDIALOG){
            auto self=reinterpret_cast<DownloadManager*>(l);
            SetWindowLongPtrW(h,DWLP_USER,l);
            self->dialog=h;self->refresh(0);return TRUE;
        }
        auto self=reinterpret_cast<DownloadManager*>(GetWindowLongPtrW(h,DWLP_USER));
        if(!self)return FALSE;
        if(m==WM_CLOSE){DestroyWindow(h);return TRUE;}
        if(m==WM_NCDESTROY){self->dialog=nullptr;self->scheduled=false;}
        if(m==WM_TIMER&&w==1){self->refresh(self->selection(),false);return TRUE;}
        if(m==WM_COMMAND){self->command(LOWORD(w));return TRUE;}
        return FALSE;
    }
    Transfer* lookup(uint32_t id){
        for(auto& t:jobs)if(t.id==id)return &t;
        return nullptr;
    }
public:
    void show(){
        if(!dialog)CreateDialogParamW(reinterpret_cast<HINSTANCE>(&__ImageBase),MAKEINTRESOURCEW(IDD_DOWNLOADS),
                                      win,proc,reinterpret_cast<LPARAM>(this));
        if(dialog){ShowWindow(dialog,SW_SHOW);SetForegroundWindow(dialog);}
        else note("无法打开下载管理器");
    }
    bool busy(int owner=-1)const{
        for(const auto& t:jobs)if(t.active&&(owner<0||t.owner==owner))return true;
        return false;
    }
    void cancelAll(){
        for(auto& t:jobs)if(t.control)t.control->Cancel();
    }
    bool CanDownload(CefRefPtr<CefBrowser>,const CefString&,const CefString&) override{
        return !quitting&&jobs.size()<128;
    }
    bool OnBeforeDownload(CefRefPtr<CefBrowser> b,CefRefPtr<CefDownloadItem> item,const CefString& suggested,
                          CefRefPtr<CefBeforeDownloadCallback> callback) override{
        if(quitting||!item->IsValid())return true;
        int previous=selectedJob();
        if(jobs.size()>=100)std::erase_if(jobs,[](const auto& t){return !t.active;});
        jobs.insert(jobs.begin(),Transfer{item->GetId(),b->GetIdentifier(),suggested.ToWString(),{},L"选择保存位置"});
        refresh(indexOf(previous));
        // Chromium supplies a sanitized filename and handles Save As cancellation.
        callback->Continue(CefString(),true);
        return true;
    }
    void OnDownloadUpdated(CefRefPtr<CefBrowser>,CefRefPtr<CefDownloadItem> item,
                           CefRefPtr<CefDownloadItemCallback> control) override{
        if(!item->IsValid())return;
        auto t=lookup(item->GetId());
        if(!t)return; // May be notified before OnBeforeDownload or after clearing.
        bool immediate=t->paused!=item->IsPaused()||!item->IsInProgress()||!t->announced;
        t->active=item->IsInProgress();
        t->paused=item->IsPaused();
        t->complete=item->IsComplete();
        t->control=t->active?control:nullptr;
        t->path=item->GetFullPath().ToWString();
        if(t->complete&&!t->path.empty())t->name=fs::path(t->path).filename().wstring();
        t->progress=t->complete?L"已完成":item->IsCanceled()?L"已取消":item->IsInterrupted()?L"已中断":
                    t->paused?L"已暂停":t->path.empty()?L"等待保存":L"下载中";
        int pct=item->GetPercentComplete();
        t->percent=pct;
        if(pct>=0)t->progress+=L"  "+std::to_wstring(pct)+L"%";
        t->progress+=L"  "+std::to_wstring(item->GetReceivedBytes())+L" B";
        if(t->active&&!t->paused)t->progress+=L"  "+std::to_wstring(item->GetCurrentSpeed()/1024)+L" KiB/s";
        if(!quitting&&!t->announced&&(!t->path.empty()||t->complete)){
            t->announced=true;
            note(t->complete?"下载完成":"下载已开始，可按 Ctrl+J 查看进度");
        }
        t->dirty=true;
        if(!dialog){badge();return;}
        if(immediate)refresh(selection(),false);
        else if(!scheduled){
            scheduled=SetTimer(dialog,1,250,nullptr)!=0;
            if(!scheduled)refresh(selection(),false);
        }
    }
    IMPLEMENT_REFCOUNTING(DownloadManager);
};
CefRefPtr<DownloadManager> downloads;
