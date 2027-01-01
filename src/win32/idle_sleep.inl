// One window timer for all tabs. No task manager observer or page scripts.
constexpr UINT_PTR IdleTimer=27;
void scheduleSleep(bool restart){
    KillTimer(win,IdleTimer);
    if(!desktop.sleepMinutes||quitting)return;
    const auto now=GetTickCount64();
    const ULONGLONG interval=desktop.sleepMinutes*60000ULL;
    ULONGLONG delay=interval;
    bool waiting=false;
    for(auto& p:pages){
        if(!p.backgroundSince||p.temporary||p.sleeping||!p.lastViewed||&p==&current())continue;
        if(restart)p.backgroundSince=now;
        if(pages.size()<4||p.pinned||p.editing||!outsideRecent(p)||
           desktop.protectedSites.contains(siteOf(p.url)))continue;
#ifdef MB_CEF
        if(p.interactive||p.discarding)continue;
#endif
        auto idle=now-p.backgroundSince;
        waiting=true;
        // An overdue page may still be loading or protected. Retry slowly.
        delay=std::min(delay,idle>=interval?15000ULL:interval-idle);
    }
    if(waiting&&!SetTimer(win,IdleTimer,UINT(std::max(1000ULL,delay)),nullptr))
        note("系统未能启动自动休眠计时器");
}
void sleepIdlePages(){
    KillTimer(win,IdleTimer);
    if(!desktop.sleepMinutes||quitting||pages.empty())return;
    const auto now=GetTickCount64();
    if(IsWindowEnabled(win)){
        for(auto& p:pages){
            if(!p.backgroundSince||now-p.backgroundSince<desktop.sleepMinutes*60000ULL||
               p.editing||!olderPage(p))continue;
#ifdef MB_CEF
            if(p.interactive||p.mediaAccess)continue;
#endif
            discardPage(p,true);
        }
        retitle();
    }
    scheduleSleep();
}

struct IdleOptions {
    static constexpr int minutes[]={0,1,10,30,60};
    static INT_PTR CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l)try{
        if(msg==WM_INITDIALOG){
            styleDialog(h,IDC_IDLE_TITLE,IDOK);
            for(int i=0;i<5;++i)if(minutes[i]==desktop.sleepMinutes)
                CheckRadioButton(h,IDC_IDLE_OFF,IDC_IDLE_HOUR,IDC_IDLE_OFF+i);
            return TRUE;
        }
        if(msg==WM_CLOSE||(msg==WM_COMMAND&&LOWORD(w)==IDCANCEL)){
            EndDialog(h,0);return TRUE;
        }
        if(msg==WM_COMMAND&&LOWORD(w)==IDOK){
            for(int i=0;i<5;++i)if(IsDlgButtonChecked(h,IDC_IDLE_OFF+i)==BST_CHECKED){
                auto next=desktop;
                next.sleepMinutes=minutes[i];
                saveDesktop(std::move(next));
                EndDialog(h,1);break;
            }
            return TRUE;
        }
        return dialogColors(h,msg,w,l);
    }catch(const std::exception& e){
        MessageBoxW(h,wide(e.what()).c_str(),L"无法保存自动休眠设置",MB_ICONWARNING);
        return TRUE;
    }
};
