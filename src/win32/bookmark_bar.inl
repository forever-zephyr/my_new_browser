// The bar reuses native buttons. Folder names are local metadata, never synced.
struct BookmarkItem {wstring name;std::vector<string> urls;bool folder;};
std::vector<BookmarkItem> bookmarkItems;
void buildBookmarks(){
    bookmarkItems.clear();
    if(!desktop.bookmarkBar)return;
    std::map<string,size_t> indices;
    for(auto& url:config.bookmarks){
        auto it=desktop.folders.find(url);
        if(it!=desktop.folders.end()){
            auto [entry,inserted]=indices.emplace(it->second,bookmarkItems.size());
            if(inserted)bookmarkItems.push_back({L"▸ "+wide(it->second),{},true});
            bookmarkItems[entry->second].urls.push_back(url);
        }else{
            auto start=url.find("://")+3;
            auto end=url.find_first_of("/?#",start);
            auto title=desktop.titles.find(url);
            bookmarkItems.push_back({wide(title==desktop.titles.end()?url.substr(start,end-start):title->second),{url},false});
        }
    }
}
void layoutBookmarks(int width){
    int count=desktop.bookmarkBar?std::min(int(bookmarkItems.size()),std::clamp((width-px(138))/px(136),0,10)):0;
    for(int n=0;n<=10;++n){
        int id=BookmarkFirst+n;
        auto b=GetDlgItem(win,id);
        if(!desktop.bookmarkBar||n>count){if(b)ShowWindow(b,SW_HIDE);continue;}
        if(!b){
            b=widget(win,L"BUTTON",id,L"",BS_OWNERDRAW|WS_TABSTOP|WS_CLIPSIBLINGS,0,0,0,0);
            SetWindowSubclass(b,controlProc,1,0);
        }
        if(n==count){
            SetWindowTextW(b,L"全部书签");SetWindowLongPtrW(b,GWLP_USERDATA,-1);
            MoveWindow(b,width-px(113),px(96),px(105),px(27),TRUE);
        }else{
            SetWindowTextW(b,bookmarkItems[n].name.c_str());SetWindowLongPtrW(b,GWLP_USERDATA,n);
            MoveWindow(b,px(8+136*n),px(96),px(133),px(27),TRUE);
        }
        ShowWindow(b,SW_SHOWNA);
    }
}
void openBookmark(int id){
    auto b=GetDlgItem(win,id);
    if(!b||!IsWindowVisible(b))return;
    int index=int(GetWindowLongPtrW(b,GWLP_USERDATA));
    if(index<0){Library{true}.show();return;}
    if(index>=int(bookmarkItems.size()))return;
    auto item=bookmarkItems[index];
    int result=1;
    if(item.folder){
        auto popup=CreatePopupMenu();
        for(size_t i=0;i<item.urls.size();++i){
            auto label=wide(item.urls[i]);
            if(auto it=desktop.titles.find(item.urls[i]);it!=desktop.titles.end())label=wide(it->second)+L"   ·   "+label;
            for(size_t pos=0;(pos=label.find(L'&',pos))!=wstring::npos;pos+=2)label.insert(pos,1,L'&');
            AppendMenuW(popup,MF_STRING,i+1,label.substr(0,110).c_str());
        }
        RECT r{};GetWindowRect(b,&r);
        result=TrackPopupMenu(popup,TPM_RETURNCMD,r.left,r.bottom,0,win,nullptr);
        DestroyMenu(popup);
    }
    if(result>0&&result<=int(item.urls.size())&&!quitting){
        resetAddress();navigate(item.urls[result-1]);
    }
}
void bookmarksChanged(){
    auto next=desktop;
    next.pruneBookmarks(config.bookmarks);
    if(next.folders.size()!=desktop.folders.size()||next.titles.size()!=desktop.titles.size())
        saveDesktop(std::move(next));
    buildBookmarks();layout();
}
