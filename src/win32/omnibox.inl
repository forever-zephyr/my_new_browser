// Search only existing in-memory, local data. No prefetch, DNS or remote suggest.
namespace suggestions {
struct Entry { int tab;string url;wstring line; };
std::vector<Entry> rows;
HWND list{};
constexpr int ListId=600;
bool contains(const wstring& text,const wstring& query){
    return query.empty()||FindStringOrdinal(FIND_FROMSTART,text.data(),int(text.size()),
                                             query.data(),int(query.size()),TRUE)>=0;
}
void hide(){
    if(list)ShowWindow(list,SW_HIDE);
    rows.clear();
}
void accept(int row){
    if(row<0||row>=int(rows.size()))return;
    auto target=rows[row];
    hide();
    if(target.tab){
        auto p=findTab(target.tab);
        if(!p||p->url!=target.url){note("该标签页已关闭或更新");return;}
        resetAddress();updateBar();selected=int(p-pages.data());showPage();
    }else {resetAddress();navigate(target.url);}
}
LRESULT CALLBACK mouse(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR)try{
    if(m==WM_LBUTTONDOWN){
        auto hit=SendMessageW(h,LB_ITEMFROMPOINT,0,l);
        if(!HIWORD(hit))accept(LOWORD(hit));
        return 0;
    }
    if(m==WM_NCDESTROY)RemoveWindowSubclass(h,mouse,1);
    return DefSubclassProc(h,m,w,l);
}catch(const std::exception& e){error(e.what());return 0;}
void update(){
    hide();
    if(GetFocus()!=bar||composing==bar||quitting)return;
    auto q=value(bar);
    if(q.empty())return;
    auto add=[&](int tab,const string& url,const wchar_t* type,const string& title){
        if(url.empty()||rows.size()>=6)return;
        auto line=wide(url);
        if(!contains(line,q)&&(title.empty()||!contains(wide(title),q)))return;
        for(auto& row:rows)if(row.url==url)return;
        rows.push_back({tab,url,type+(title.empty()?wstring():wide(title).substr(0,44)+L"  ·  ")+line});
    };
    for(auto& p:pages)if(&p!=&current())add(p.id,p.url,L"切换到标签页    ",p.title);
    for(auto& url:config.bookmarks){if(rows.size()==6)break;add(0,url,L"书签    ",{});}
    if(activity.record)for(auto& url:activity.history){if(rows.size()==6)break;add(0,url,L"历史记录    ",{});}
    if(rows.empty())return;
    if(!list){
        list=CreateWindowExW(0,L"LISTBOX",L"本地建议",WS_CHILD|WS_CLIPSIBLINGS|WS_BORDER|LBS_NOINTEGRALHEIGHT,
            0,0,0,0,win,(HMENU)(INT_PTR)ListId,GetModuleHandleW(nullptr),nullptr);
        if(!list){rows.clear();return;}
        SetWindowSubclass(list,mouse,1,0);
        SendMessageW(list,WM_SETFONT,(WPARAM)font,FALSE);
        SendMessageW(list,LB_SETITEMHEIGHT,0,px(30));
    }
    SendMessageW(list,LB_RESETCONTENT,0,0);
    for(auto& row:rows)SendMessageW(list,LB_ADDSTRING,0,(LPARAM)row.line.c_str());
    SendMessageW(list,LB_SETCURSEL,-1,0);
    RECT r{};GetWindowRect(bar,&r);
    SetWindowPos(list,HWND_TOP,px(160),px(90),r.right-r.left+px(68),
        int(rows.size())*px(30)+2,SWP_NOACTIVATE|SWP_SHOWWINDOW);
}
bool key(int k){
    if(rows.empty()||!list)return false;
    int index=int(SendMessageW(list,LB_GETCURSEL,0,0)),n=int(rows.size());
    if(k==VK_RETURN&&index>=0){accept(index);return true;}
    if(k==VK_ESCAPE){hide();return false;}
    if(k!=VK_UP&&k!=VK_DOWN)return false;
    index=k==VK_DOWN?(index+1)%n:index<=0?n-1:index-1;
    SendMessageW(list,LB_SETCURSEL,index,0);
    return true;
}
}

struct TabSearch {
    std::vector<int> matches;
    int target{};
    void filter(HWND h){
        auto query=value(GetDlgItem(h,IDC_LIBRARY_FILTER));
        HWND list=GetDlgItem(h,IDC_LIBRARY_LIST);
        matches.clear();SendMessageW(list,LB_RESETCONTENT,0,0);
        for(auto& page:pages){
            wstring line=page.url.empty()?L"新标签页":wide(page.title.empty()?page.url:page.title+"    "+page.url);
            if(!suggestions::contains(line,query))continue;
            matches.push_back(page.id);
            SendMessageW(list,LB_ADDSTRING,0,(LPARAM)line.c_str());
        }
        SendMessageW(list,LB_SETCURSEL,0,0);
        EnableWindow(GetDlgItem(h,IDOK),!matches.empty());
    }
    static INT_PTR CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
        if(m==WM_INITDIALOG){
            SetWindowLongPtrW(h,DWLP_USER,l);
            auto self=reinterpret_cast<TabSearch*>(l);
            self->filter(h);return TRUE;
        }
        auto self=reinterpret_cast<TabSearch*>(GetWindowLongPtrW(h,DWLP_USER));
        if(!self)return FALSE;
        if(m==WM_CLOSE||m==WM_COMMAND&&LOWORD(w)==IDCANCEL){EndDialog(h,IDCANCEL);return TRUE;}
        if(m!=WM_COMMAND)return FALSE;
        if(LOWORD(w)==IDC_LIBRARY_FILTER&&HIWORD(w)==EN_CHANGE){self->filter(h);return TRUE;}
        if(LOWORD(w)==IDOK||(LOWORD(w)==IDC_LIBRARY_LIST&&HIWORD(w)==LBN_DBLCLK)){
            int i=int(SendDlgItemMessageW(h,IDC_LIBRARY_LIST,LB_GETCURSEL,0,0));
            if(i>=0&&i<int(self->matches.size())){
                self->target=self->matches[i];EndDialog(h,IDOK);
            }
            return TRUE;
        }
        return FALSE;
    }
    void show(){
        DialogBoxParamW(reinterpret_cast<HINSTANCE>(&__ImageBase),MAKEINTRESOURCEW(IDD_TAB_SEARCH),
                        win,proc,reinterpret_cast<LPARAM>(this));
        if(auto page=findTab(target);page&&!quitting){selected=int(page-pages.data());showPage();}
    }
};
