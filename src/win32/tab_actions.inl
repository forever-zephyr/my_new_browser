// Menu and drag operations keep stable IDs across dialog loops and CEF callbacks.
void moveTab(int from,int to){
    if(from==to||from<0||to<0||from>=int(pages.size())||to>=int(pages.size()))return;
    auto active=current().id;
    if(from<to)std::rotate(pages.begin()+from,pages.begin()+from+1,pages.begin()+to+1);
    else std::rotate(pages.begin()+to,pages.begin()+from,pages.begin()+from+1);
    selected=int(findTab(active)-pages.data());
    layout();if(activity.restore)queueActivity();
}
void pinTab(int id){
    auto p=findTab(id);
    if(!p)return;
    int from=int(p-pages.data());
    p->pinned=!p->pinned;
    int boundary=int(std::count_if(pages.begin(),pages.end(),[](const auto& t){return t.pinned;}));
    moveTab(from,boundary-(p->pinned?1:0));
    retitle();if(activity.restore)queueActivity();
}
void tabMenu(int id,POINT where){
    auto p=findTab(id);
    if(!p||quitting)return;
    enum {Pin=1,Duplicate,Unload,Mute,CloseTab,Others,Right,Restore};
    HMENU popup=CreatePopupMenu();
    auto item=[&](int key,const wchar_t* label,bool enabled=true){
        AppendMenuW(popup,MF_STRING|(enabled?0:MF_GRAYED),key,label);
    };
    item(Pin,p->pinned?L"取消固定":L"固定标签页");
    item(Duplicate,L"复制标签页",!p->url.empty());
    item(Unload,L"休眠此标签页…",p!=&current()&&!p->sleeping&&!p->pinned&&!p->url.empty());
#ifdef MB_CEF
    item(Mute,p->muted?L"取消静音":L"静音此标签页",p->web!=nullptr);
#endif
    AppendMenuW(popup,MF_SEPARATOR,0,nullptr);
    item(CloseTab,L"关闭标签页\tCtrl+W");
    item(Others,L"关闭其他未固定标签页",pages.size()>1);
    item(Right,L"关闭右侧未固定标签页",p!=&pages.back());
    item(Restore,L"重新打开关闭的标签页\tCtrl+Shift+T",!recentlyClosed.empty());
    auto action=TrackPopupMenu(popup,TPM_RETURNCMD|TPM_RIGHTBUTTON,where.x,where.y,0,win,nullptr);
    DestroyMenu(popup);
    p=findTab(id);if(!p||quitting)return;
    if(action==Pin)pinTab(id);
    else if(action==Duplicate)createTab(p->url);
    else if(action==Unload)sleepBackground(id);
#ifdef MB_CEF
    else if(action==Mute&&p->web){
        p->muted=!p->muted;p->web->GetHost()->SetAudioMuted(p->muted);retitle();
    }
#endif
    else if(action==Restore)PostMessageW(win,WM_COMMAND,Reopen,0);
    else if(action==CloseTab||action==Others||action==Right){
        for(int i=int(pages.size())-1;i>=0;--i){
            const auto& other=pages[i];
            if(action==CloseTab?other.id==id:
                (!other.pinned&&other.id!=id&&(action==Others||i>int(p-pages.data()))))
                PostMessageW(win,WM_APP+10,other.id,0);
        }
    }
}
