// Native controls keep keyboard focus and accessible button names. Only the
// tab strip and button faces are drawn here. All coordinates use system DPI.
constexpr COLORREF ink=RGB(32,33,36),accent=RGB(24,90,188),strip=RGB(221,231,245),
    field=RGB(237,242,250),white=RGB(255,255,255),muted=RGB(88,99,116);
int dpi=96,firstTab=0;
int px(int v){return MulDiv(v,dpi,96);}
HFONT symbol{},brand{},small{};
HWND visibleWeb{};
bool marked=false;
int tabWidth(int w){return std::clamp(w/std::max(1,int(pages.size())),px(120),px(232));}
int tabSlots(int w){return std::max(1,w/tabWidth(w));}
void box(HDC dc,RECT rc,COLORREF color,int radius=0){
    auto brush=SelectObject(dc,GetStockObject(DC_BRUSH));
    auto pen=SelectObject(dc,GetStockObject(NULL_PEN));
    SetDCBrushColor(dc,color);
    if(radius)RoundRect(dc,rc.left,rc.top,rc.right,rc.bottom,px(radius*2),px(radius*2));
    else Rectangle(dc,rc.left,rc.top,rc.right+1,rc.bottom+1);
    SelectObject(dc,pen);SelectObject(dc,brush);
}
void label(HDC dc,RECT rc,const wstring& s,HFONT face,COLORREF color,UINT align=DT_CENTER){
    auto old=SelectObject(dc,face);
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,color);
    DrawTextW(dc,s.c_str(),int(s.size()),&rc,align|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
    SelectObject(dc,old);
}
void layoutTabs(int w){
    int width=std::max(px(120),w-px(102));
    int slots=tabSlots(width);
    firstTab=std::clamp(firstTab,std::max(0,selected-slots+1),selected);
    firstTab=std::min(firstTab,std::max(0,int(pages.size())-slots));
    int used=tabWidth(width)*std::min(int(pages.size()),slots);
    MoveWindow(tabs,px(8),0,used,px(43),TRUE);
    MoveWindow(GetDlgItem(win,Add),px(12)+used,px(5),px(34),px(34),TRUE);
    MoveWindow(GetDlgItem(win,TabList),w-px(42),px(5),px(34),px(34),TRUE);
    InvalidateRect(tabs,nullptr,FALSE);
}
void paintTabs(HWND h){
    PAINTSTRUCT ps{};auto dc=BeginPaint(h,&ps);
    RECT r{};GetClientRect(h,&r);
    auto mem=CreateCompatibleDC(dc);
    auto bitmap=CreateCompatibleBitmap(dc,r.right,r.bottom);auto old=SelectObject(mem,bitmap);
    box(mem,r,strip);
    int visible=std::min(int(pages.size())-firstTab,tabSlots(r.right));
    int width=r.right/std::max(1,visible);
    POINT mouse{};GetCursorPos(&mouse);ScreenToClient(h,&mouse);
    for(int n=0;n<visible;++n){
        int i=firstTab+n,x=n*width;
        auto& p=pages[i];
        RECT cell{x,px(6),x+width-px(2),r.bottom};
        if(i==selected){
            box(mem,cell,white,12);box(mem,{x,px(26),cell.right,r.bottom},white);
        }else if(PtInRect(&cell,mouse))box(mem,cell,field,12);
        else box(mem,{cell.right-px(1),px(13),cell.right,px(32)},RGB(185,198,217));
        label(mem,{x+px(9),cell.top,x+px(32),r.bottom},L"\uE774",symbol,i==selected?accent:muted);
        auto title=p.url.empty()?L"新标签页":wide(p.title.empty()?p.url:p.title);
        label(mem,{x+px(37),cell.top,cell.right-px(29),r.bottom},title,small,ink,DT_LEFT);
        label(mem,{cell.right-px(29),cell.top,cell.right-px(3),r.bottom},L"×",font,ink);
    }
    BitBlt(dc,0,0,r.right,r.bottom,mem,0,0,SRCCOPY);
    SelectObject(mem,old);DeleteObject(bitmap);DeleteDC(mem);EndPaint(h,&ps);
}
LRESULT CALLBACK stripProc(HWND h,UINT m,WPARAM w,LPARAM l){
    switch(m){
    case TCM_GETITEMCOUNT:return int(pages.size());
    case TCM_GETCURSEL:return selected;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:paintTabs(h);return 0;
    case WM_MOUSEMOVE:{
        TRACKMOUSEEVENT ev{sizeof(ev),TME_LEAVE,h,0};TrackMouseEvent(&ev);
        InvalidateRect(h,nullptr,FALSE);return 0;}
    case WM_MOUSELEAVE:InvalidateRect(h,nullptr,FALSE);return 0;
    case WM_MBUTTONUP:case WM_LBUTTONUP:{
        RECT r{};GetClientRect(h,&r);
        int visible=std::min(int(pages.size())-firstTab,tabSlots(r.right));
        if(visible<=0)return 0;
        int width=std::max(1,int(r.right)/visible),x=LOWORD(l);
        int i=firstTab+x/width;
        if(i>=firstTab+visible)return 0;
        if(m==WM_MBUTTONUP||x%width>=width-px(31))PostMessageW(win,WM_COMMAND,CloseAt+i,0);
        else PostMessageW(win,WM_COMMAND,SelectAt+i,0);
        return 0;}
    }
    return DefWindowProcW(h,m,w,l);
}
void paintButton(const DRAWITEMSTRUCT& d){
    int id=d.CtlID;auto dc=d.hDC;RECT r=d.rcItem;
    bool chip=id==SearchBox||id==StartHome||id==Saved;
    COLORREF bg=id==Add||id==TabList?strip:id==Star?field:white;
    POINT mouse{};GetCursorPos(&mouse);ScreenToClient(d.hwndItem,&mouse);
    bool hot=PtInRect(&r,mouse);
    box(dc,r,bg);
    if(chip||hot||d.itemState&ODS_SELECTED)
        box(dc,r,(d.itemState&ODS_SELECTED)?RGB(195,217,251):hot?RGB(217,229,247):field,chip?24:18);
    const wchar_t* icon=nullptr;
    switch(id){
    case Back:icon=L"\uE72B";break;
    case Next:icon=L"\uE72A";break;
    case Reload:icon=L"\uE72C";break;
    case Home:icon=L"\uE80F";break;
    case Star:icon=marked?L"\uE735":L"\uE734";break;
    case Add:icon=L"\uE710";break;
    case TabList:icon=L"\uE70D";break;
    case Menu:
        for(int y:{-6,0,6}){
            int x=r.right/2,cy=r.bottom/2+px(y);
            box(dc,{x-px(2),cy-px(2),x+px(2),cy+px(2)},ink,2);
        }
        return;
    }
    if(icon)label(dc,r,icon,symbol,id==Star&&marked?accent:ink);
    else if(id==SearchBox){
        label(dc,{px(14),0,px(52),r.bottom},L"\uE721",symbol,muted);
        r.left+=px(60);label(dc,r,value(d.hwndItem),font,muted,DT_LEFT);
    }else label(dc,r,value(d.hwndItem),font,accent);
}
int shortcut(int key,bool ctrl,bool shift,bool alt){
    if(ctrl){
        if(key=='L')return SearchBox;
        if(key=='T')return Add;
        if(key=='W')return Remove;
        if(key=='R')return Reload;
        if(key=='D')return Star;
        if(key==VK_TAB)return shift?PrevTab:NextTab;
        if(key>='1'&&key<='9')return SelectAt+(key=='9'?int(pages.size())-1:key-'1');
    }
    if(alt&&key==VK_LEFT)return Back;
    if(alt&&key==VK_RIGHT)return Next;
    return key==VK_F5?Reload:0;
}
LRESULT CALLBACK controlProc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR){
    if(m==WM_KEYDOWN||m==WM_SYSKEYDOWN){
        int id=shortcut(int(w),GetKeyState(VK_CONTROL)<0,GetKeyState(VK_SHIFT)<0,GetKeyState(VK_MENU)<0);
        if(id){PostMessageW(win,WM_COMMAND,id,0);return 0;}
        if(h==bar&&w==VK_RETURN){PostMessageW(win,WM_COMMAND,Go,0);return 0;}
        if(h==bar&&w==VK_ESCAPE&&!pages.empty()){
            SetWindowTextW(bar,wide(current().url).c_str());SendMessageW(bar,EM_SETSEL,0,-1);return 0;
        }
    }
    if(m==WM_CHAR&&h==bar&&(w==VK_RETURN||w==VK_ESCAPE||w==VK_TAB))return 0;
    if(m==WM_MOUSEMOVE&&h!=bar){
        TRACKMOUSEEVENT ev{sizeof(ev),TME_LEAVE,h,0};TrackMouseEvent(&ev);
        InvalidateRect(h,nullptr,FALSE);
    }
    if(m==WM_MOUSELEAVE)InvalidateRect(h,nullptr,FALSE);
    return DefSubclassProc(h,m,w,l);
}
