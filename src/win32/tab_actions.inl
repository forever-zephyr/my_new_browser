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
    int target=boundary-(p->pinned?1:0);
    if(target==from)layout();else moveTab(from,target);
    scheduleSleep();
    retitle();if(activity.restore)queueActivity();
}
void tabMenu(int id,POINT where){
    auto p=findTab(id);
    if(!p||quitting)return;
    enum {Pin=1,Duplicate,Unload,Mute,CloseTab,Others,Right,Restore,NewRight,Left};
    HMENU popup=CreatePopupMenu();
    auto item=[&](int key,const wchar_t* label,bool enabled=true){
        AppendMenuW(popup,MF_STRING|(enabled?0:MF_GRAYED),key,label);
    };
    auto unpinned=[](const Tab& t){return !t.pinned;};
    auto here=pages.begin()+(p-pages.data());
    bool left=std::any_of(pages.begin(),here,unpinned);
    bool right=std::any_of(here+1,pages.end(),unpinned);
    item(NewRight,L"在右侧新建标签页(&N)",pages.size()<64);
    item(Pin,p->pinned?L"取消固定(&P)":L"固定标签页(&P)");
    item(Duplicate,L"复制标签页",!p->url.empty()&&pages.size()<64);
    item(Unload,L"休眠此标签页…",canDiscard(*p));
#ifdef MB_CEF
    item(Mute,p->muted?L"取消静音":L"静音此标签页",p->web!=nullptr);
#endif
    AppendMenuW(popup,MF_SEPARATOR,0,nullptr);
    item(CloseTab,L"关闭标签页\tCtrl+W");
    item(Others,L"关闭其他未固定标签页",left||right);
    item(Left,L"关闭左侧未固定标签页(&L)",left);
    item(Right,L"关闭右侧未固定标签页(&R)",right);
    item(Restore,L"重新打开关闭的标签页\tCtrl+Shift+T",!recentlyClosed.empty());
    auto action=TrackPopupMenu(popup,TPM_RETURNCMD|TPM_RIGHTBUTTON,where.x,where.y,0,win,nullptr);
    DestroyMenu(popup);
    p=findTab(id);if(!p||quitting)return;
    if(action==Pin)pinTab(id);
    else if(action==Duplicate||action==NewRight){
        createTab(action==Duplicate?p->url:string{},false,p->temporary);
        if(auto source=findTab(id)){
            int pos=int(source-pages.data())+1;
            while(pos<int(pages.size())&&pages[pos].pinned)++pos;
            moveTab(selected,pos);
        }
    }
    else if(action==Unload)sleepBackground(id);
#ifdef MB_CEF
    else if(action==Mute&&p->web){
        p->muted=!p->muted;p->web->GetHost()->SetAudioMuted(p->muted);retitle();
    }
#endif
    else if(action==Restore)PostMessageW(win,WM_COMMAND,Reopen,0);
    else if(action==CloseTab||action==Others||action==Left||action==Right){
        for(int i=int(pages.size())-1;i>=0;--i){
            const auto& other=pages[i];
            if(action==CloseTab?other.id==id:
                (!other.pinned&&other.id!=id&&(action==Others||(action==Left?i<int(p-pages.data()):i>int(p-pages.data())))))
                PostMessageW(win,WM_APP+10,other.id,0);
        }
    }
}
