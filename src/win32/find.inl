// One modeless strip, allocated only while searching the selected document.
namespace inpage {
HWND strip{};
int owner{};
wstring query;
#ifndef MB_CEF
std::vector<int> matches;
int cursor{};
#endif
void position(){
    if(!strip)return;
    RECT client{},r{};GetClientRect(win,&client);GetWindowRect(strip,&r);
    SetWindowPos(strip,HWND_TOP,std::max(px(4),int(client.right-r.right+r.left)-px(22)),pageTop(),0,0,
        SWP_NOSIZE|SWP_NOACTIVATE);
}
void result(int id,int index,int count){
    if(strip&&owner==id&&!query.empty())
        SetDlgItemTextW(strip,IDC_FIND_COUNT,count?(std::to_wstring(index)+L" / "+std::to_wstring(count)).c_str():L"无匹配");
}
void dismiss(bool focus){
    if(!strip)return;
    auto h=strip;strip=nullptr;
    auto p=findTab(owner);owner=0;query.clear();
    DestroyWindow(h);
#ifdef MB_CEF
    if(p&&p->web){
        auto host=p->web->GetHost();
        host->StopFinding(true);
        if(focus)host->SetFocus(true);
    }
#else
    matches.clear();cursor=0;
    SendMessageW(view,EM_SETSEL,-1,0);
    if(focus&&p)SetFocus(view);
#endif
}
void searchFor(bool forward,bool next){
    auto p=findTab(owner);
    if(!strip||!p||p!=&current())return;
    KillTimer(strip,1);
    auto word=value(GetDlgItem(strip,IDC_FIND_INPUT));
    next=next&&query==word;
    query=word;
    if(!next)SetDlgItemTextW(strip,IDC_FIND_COUNT,word.empty()?L"查找":L"…");
#ifdef MB_CEF
    if(!p->web)return;
    if(word.empty())p->web->GetHost()->StopFinding(true);
    // CEF 150 passes its final argument to Chromium as find_match. Text
    // changes start new sessions automatically, including the first query.
    else p->web->GetHost()->Find(word,forward,false,true);
#else
    if(!next){
        matches.clear();cursor=0;
        if(word.empty()){SendMessageW(view,EM_SETSEL,-1,0);return;}
        auto content=value(view);
        for(int pos=0;pos<int(content.size());){
            auto delta=FindStringOrdinal(FIND_FROMSTART,content.data()+pos,int(content.size())-pos,
                                         word.data(),int(word.size()),TRUE);
            if(delta<0)break;
            matches.push_back(pos+delta);
            pos+=delta+int(word.size());
        }
    }
    int count=int(matches.size());
    if(count){
        if(next)cursor=(cursor+(forward?1:count-1))%count;
        SendMessageW(view,EM_SETSEL,matches[cursor],matches[cursor]+word.size());
        SendMessageW(view,EM_SCROLLCARET,0,0);
    }else SendMessageW(view,EM_SETSEL,-1,0);
    result(owner,cursor+1,count);
#endif
}
LRESULT CALLBACK keys(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){
    if(m==WM_NCDESTROY)RemoveWindowSubclass(h,keys,1);
    if(m==WM_IME_STARTCOMPOSITION)composing=h;
    if((m==WM_IME_ENDCOMPOSITION||m==WM_KILLFOCUS)&&composing==h)composing=nullptr;
    if(composing!=h&&m==WM_KEYDOWN){
        if(w==VK_ESCAPE&&GetKeyState(VK_SHIFT)>=0&&GetKeyState(VK_CONTROL)>=0&&GetKeyState(VK_MENU)>=0){
            dismiss(true);return 0;
        }
        if(w==VK_F3||(w==VK_RETURN&&GetDlgCtrlID(h)==IDC_FIND_INPUT)){
            searchFor(GetKeyState(VK_SHIFT)>=0,true);return 0;
        }
        if(w==VK_TAB){SetFocus(GetNextDlgTabItem(strip,h,GetKeyState(VK_SHIFT)<0));return 0;}
        int id=shortcut(int(w),GetKeyState(VK_CONTROL)<0,GetKeyState(VK_SHIFT)<0,GetKeyState(VK_MENU)<0);
        if(id){PostMessageW(win,WM_COMMAND,id,0);return 0;}
        if(w==VK_RETURN){SendMessageW(h,BM_CLICK,0,0);return 0;}
    }
    if(m==WM_CHAR&&composing!=h&&(w==VK_RETURN||w==VK_ESCAPE||w==VK_TAB))return 0;
    return DefSubclassProc(h,m,w,l);
}
INT_PTR CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_CTLCOLORDLG||m==WM_CTLCOLORSTATIC||m==WM_CTLCOLOREDIT){
        auto dc=(HDC)w;
        SetTextColor(dc,m==WM_CTLCOLORSTATIC?muted:ink);
        SetBkColor(dc,field);SetDCBrushColor(dc,field);
        return (INT_PTR)GetStockObject(DC_BRUSH);
    }
    if(m==WM_DRAWITEM){
        auto& d=*(DRAWITEMSTRUCT*)l;
        auto r=d.rcItem;
        box(d.hDC,r,field);
        if(d.itemState&(ODS_FOCUS|ODS_SELECTED)){
            InflateRect(&r,-px(1),-px(1));box(d.hDC,r,white,13);
        }
        art::icon(d.hDC,d.CtlID==IDCANCEL?StopPage:d.CtlID==IDC_FIND_PREV?IDC_FIND_PREV:TabList,
                  r.right/2,r.bottom/2,px(17),d.itemState&ODS_FOCUS?accent:ink);
        return TRUE;
    }
    if(m==WM_TIMER&&w==1){searchFor(true,false);return TRUE;}
    if(m==WM_COMMAND&&h==strip){
        int id=LOWORD(w);
        if(id==IDCANCEL)dismiss(true);
        else if(id==IDC_FIND_INPUT&&HIWORD(w)==EN_CHANGE)SetTimer(h,1,120,nullptr);
        else if(id==IDC_FIND_NEXT||id==IDC_FIND_PREV)searchFor(id==IDC_FIND_NEXT,true);
        else return FALSE;
        return TRUE;
    }
    return FALSE;
}
void open(int id){
    if(current().url.empty()){SetFocus(search);return;}
#ifdef MB_CEF
    if(!current().web)return;
#endif
    if(strip&&id!=FindPage){searchFor(id==FindNextPage,true);return;}
    if(!strip){
        strip=CreateDialogParamW(reinterpret_cast<HINSTANCE>(&__ImageBase),MAKEINTRESOURCEW(IDD_FIND),win,proc,0);
        if(!strip){note("无法打开页内查找");return;}
        owner=current().id;
        SendDlgItemMessageW(strip,IDC_FIND_INPUT,WM_SETFONT,(WPARAM)font,FALSE);
        SendDlgItemMessageW(strip,IDC_FIND_COUNT,WM_SETFONT,(WPARAM)smallFont,FALSE);
        RECT r{};GetWindowRect(strip,&r);
        auto region=CreateRoundRectRgn(0,-px(14),r.right-r.left+1,r.bottom-r.top+1,px(22),px(22));
        if(region&&!SetWindowRgn(strip,region,FALSE))DeleteObject(region);
        for(int n:{IDC_FIND_INPUT,IDC_FIND_PREV,IDC_FIND_NEXT,IDCANCEL})
            SetWindowSubclass(GetDlgItem(strip,n),keys,1,0);
        SendDlgItemMessageW(strip,IDC_FIND_INPUT,EM_SETLIMITTEXT,512,0);
        position();ShowWindow(strip,SW_SHOWNA);
    }
    SetFocus(GetDlgItem(strip,IDC_FIND_INPUT));
    SendDlgItemMessageW(strip,IDC_FIND_INPUT,EM_SETSEL,0,-1);
}
}
