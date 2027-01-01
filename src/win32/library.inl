Activity activity;
std::vector<string> recentlyClosed;
constexpr UINT_PTR ActivityTimer=21;
unsigned activityRetries{};
Activity snapshotActivity(){
    auto state=activity;
    state.tabs.clear();state.pinned.clear();
    state.selected=0;
    if(state.restore){
        for(const auto& tab:pages){
            if(tab.temporary)continue;
            if(&tab==&current())state.selected=int(state.tabs.size());
            if(tab.pinned)state.pinned.push_back(int(state.tabs.size()));
            state.tabs.push_back(is_url(tab.url)?tab.url:"");
        }
    }
    return state;
}
void persistActivity(){
    KillTimer(win,ActivityTimer);
    auto state=snapshotActivity();
    save(root/L"activity.json",state.dump());
    activity=std::move(state);
}
void queueActivity(){
    if(!quitting){activityRetries=0;SetTimer(win,ActivityTimer,600,nullptr);}
}
void visit(const string& url){
    if(quitting||!is_url(url))return;
    activity.visit(url);
    if(activity.record||activity.restore)queueActivity();
}
bool startAtHome(){
    if(activity.startup!=Activity::Startup::Automatic)return activity.startup==Activity::Startup::Home;
    return config.home!=Config{}.home||fs::exists(root/L"start-home");
}
void startSession(){
    try{
        auto path=root/L"activity.json";
        if(fs::exists(path))activity=Activity::parse(read(path));
    }catch(const std::exception&){note("本地历史文件无效，已跳过恢复。");}
    if(activity.restore&&!activity.tabs.empty()){
        for(const auto& url:activity.tabs){
            Tab t{++lastId};t.url=url;t.sleeping=!url.empty();
            pages.push_back(std::move(t));
        }
        for(int i:activity.pinned)pages[i].pinned=true;
        int active=pages[activity.selected].id;
        std::stable_partition(pages.begin(),pages.end(),[](const Tab& t){return t.pinned;});
        selected=int(findTab(active)-pages.data());showPage();
    }else createTab(startAtHome()?config.home:"");
}
struct Library {
    bool saved;
    string target;
    HWND dialog{};
    std::vector<string> visible;
    string selectedUrl(){
        int row=int(SendDlgItemMessageW(dialog,IDC_LIBRARY_LIST,LB_GETCURSEL,0,0));
        return row>=0&&row<int(visible.size())?visible[row]:"";
    }
    void describe(){
        auto url=selectedUrl();
        SetDlgItemTextW(dialog,IDC_LIBRARY_DETAIL,url.empty()?L"没有匹配的网址":wide(url).c_str());
        if(saved){
            auto it=desktop.folders.find(url);
            SetDlgItemTextW(dialog,IDC_FOLDER_NAME,it==desktop.folders.end()?L"":wide(it->second).c_str());
            EnableWindow(GetDlgItem(dialog,IDC_FOLDER_APPLY),!url.empty());
        }
        EnableWindow(GetDlgItem(dialog,IDOK),!url.empty());
        EnableWindow(GetDlgItem(dialog,IDC_LIBRARY_DELETE),!url.empty()&&(!saved||!syncing));
        EnableWindow(GetDlgItem(dialog,IDC_HISTORY_CLEAR),!activity.history.empty()||!recentlyClosed.empty());
    }
    void refresh(){
        auto filter=value(GetDlgItem(dialog,IDC_LIBRARY_FILTER));
        HWND list=GetDlgItem(dialog,IDC_LIBRARY_LIST);
        SendMessageW(list,WM_SETREDRAW,FALSE,0);
        SendMessageW(list,LB_RESETCONTENT,0,0);
        visible.clear();
        for(auto& url:saved?config.bookmarks:activity.history){
            auto line=wide(url);
            if(saved&&desktop.titles.contains(url))line=wide(desktop.titles.at(url))+L"   ·   "+line;
            if(saved&&desktop.folders.contains(url))line=L"["+wide(desktop.folders.at(url))+L"]   "+line;
            if(!filter.empty()&&FindStringOrdinal(FIND_FROMSTART,line.c_str(),-1,filter.c_str(),-1,TRUE)<0)continue;
            SendMessageW(list,LB_ADDSTRING,0,(LPARAM)line.c_str());
            visible.push_back(url);
        }
        if(!visible.empty())SendMessageW(list,LB_SETCURSEL,0,0);
        SendMessageW(list,WM_SETREDRAW,TRUE,0);
        InvalidateRect(list,nullptr,TRUE);describe();
    }
    void checks(){
        CheckDlgButton(dialog,IDC_HISTORY_RECORD,activity.record?BST_CHECKED:BST_UNCHECKED);
        CheckDlgButton(dialog,IDC_SESSION_RESTORE,activity.restore?BST_CHECKED:BST_UNCHECKED);
    }
    void handle(int id,int change){
        if(id==IDCANCEL){EndDialog(dialog,IDCANCEL);return;}
        if(id==IDC_LIBRARY_FILTER){if(change==EN_CHANGE)refresh();return;}
        if(id==IDC_LIBRARY_LIST&&change!=LBN_DBLCLK){describe();return;}
        auto url=selectedUrl();
        if(id==IDOK||id==IDC_LIBRARY_LIST){
            if(!url.empty()){target=url;EndDialog(dialog,IDOK);}
            return;
        }
        if(id==IDC_FOLDER_APPLY&&saved&&!url.empty()){
            auto next=desktop;
            auto folder=utf8(value(GetDlgItem(dialog,IDC_FOLDER_NAME)));
            if(folder.empty())next.folders.erase(url);else next.folders[url]=folder;
            saveDesktop(std::move(next));bookmarksChanged();refresh();return;
        }
        if(id==IDC_LIBRARY_DELETE&&saved&&!url.empty()&&!syncing){
            auto next=config;std::erase(next.bookmarks,url);
            save(file,next.dump());config=std::move(next);bookmarksChanged();updateBar();refresh();return;
        }
        auto previous=activity;
        if(id==IDC_HISTORY_RECORD)activity.record=!activity.record;
        else if(id==IDC_SESSION_RESTORE)activity.restore=!activity.restore;
        else if(id==IDC_HISTORY_CLEAR&&!saved){
            if(MessageBoxW(dialog,L"清除本地访问列表和最近关闭的标签记录？已打开的标签和内核缓存会保留。",
                    L"清空历史",MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return;
            activity.history.clear();
        }else if(id==IDC_LIBRARY_DELETE&&!saved)std::erase(activity.history,url);
        else return;
        try{persistActivity();}
        catch(...){activity=std::move(previous);checks();throw;}
        if(id==IDC_HISTORY_CLEAR)recentlyClosed.clear();
        if(id==IDC_LIBRARY_DELETE)std::erase(recentlyClosed,url);
        checks();refresh();
    }
    static INT_PTR CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l)try{
        if(m==WM_INITDIALOG){
            auto self=reinterpret_cast<Library*>(l);
            SetWindowLongPtrW(h,DWLP_USER,l);
            self->dialog=h;
            if(self->saved){
                SetWindowTextW(h,L"我的书签");
                for(int id:{IDC_HISTORY_RECORD,IDC_HISTORY_CLEAR,IDC_SESSION_RESTORE})ShowWindow(GetDlgItem(h,id),SW_HIDE);
                SendDlgItemMessageW(h,IDC_FOLDER_NAME,EM_SETLIMITTEXT,32,0);
            }else for(int id:{591,IDC_FOLDER_NAME,IDC_FOLDER_APPLY})ShowWindow(GetDlgItem(h,id),SW_HIDE);
            self->checks();self->refresh();return TRUE;
        }
        auto self=reinterpret_cast<Library*>(GetWindowLongPtrW(h,DWLP_USER));
        if(m==WM_COMMAND&&self){self->handle(LOWORD(w),HIWORD(w));return TRUE;}
        if(m==WM_CLOSE){EndDialog(h,IDCANCEL);return TRUE;}
        return FALSE;
    }catch(const std::exception& e){MessageBoxW(h,wide(e.what()).c_str(),L"无法保存",MB_ICONWARNING);return TRUE;}
    void show(){
        auto result=DialogBoxParamW(reinterpret_cast<HINSTANCE>(&__ImageBase),MAKEINTRESOURCEW(IDD_LIBRARY),
                                    win,proc,reinterpret_cast<LPARAM>(this));
        if(result==-1)throw Error("Cannot open library");
        if(result==IDOK&&!target.empty()&&!quitting)createTab(target,false,current().temporary);
    }
};
