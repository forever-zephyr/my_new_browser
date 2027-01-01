// Native controls preserve keyboard focus and accessible button names.
bool dark=false;
COLORREF ink=RGB(22,44,77),accent=RGB(34,96,220),strip=RGB(222,233,249),
    field=RGB(241,245,251),white=RGB(255,255,255),muted=RGB(75,96,124);
int dpi=96,firstTab=0;
int px(int v){return MulDiv(v,dpi,96);}
HFONT brand{},smallFont{},searchFont{};
HWND composing{};
bool marked=false;
int downloadLevel=-1;
#include "art.inl"
void theme(bool night){
    dark=night;
    ink=dark?RGB(229,237,252):RGB(22,44,77);
    accent=dark?RGB(111,176,255):RGB(34,96,220);
    strip=dark?RGB(18,26,41):RGB(222,233,249);
    field=dark?RGB(42,55,76):RGB(241,245,251);
    white=dark?RGB(29,40,58):RGB(255,255,255);
    muted=dark?RGB(168,189,217):RGB(75,96,124);
    art::sky=dark?RGB(18,28,46):RGB(241,247,255);
    if(win)RedrawWindow(win,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
}
HWND visibleWeb{};
struct TabCell { int index,left,right; };
std::vector<TabCell> tabCells;
void box(HDC dc,RECT rc,COLORREF color,int radius=0){
    if(radius){art::pill(dc,rc,radius,color);return;}
    auto brush=SelectObject(dc,GetStockObject(DC_BRUSH));
    auto pen=SelectObject(dc,GetStockObject(NULL_PEN));
    SetDCBrushColor(dc,color);
    Rectangle(dc,rc.left,rc.top,rc.right+1,rc.bottom+1);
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
    tabCells.clear();
    int count=int(pages.size()),pins=0,used=0;
    while(pins<count&&pages[pins].pinned)++pins;
    const int compact=px(46),minimum=px(120);
    // Reserve one ordinary cell when both groups overflow.
    int fixed=std::min(pins,(width-(pins<count?minimum:0))/compact);
    int start=selected<pins?std::max(0,selected-fixed+1):0;
    auto append=[&](int i,int size){
        tabCells.push_back({i,used,used+size});used+=size;
    };
    for(int i=0;i<fixed;++i)append(start+i,compact);
    if(count>pins){
        int available=width-used;
        int slots=std::min(count-pins,available/minimum);
        int size=std::min(px(232),available/slots);
        firstTab=std::clamp(firstTab,pins,count-slots);
        if(selected>=pins)firstTab=std::clamp(firstTab,selected-slots+1,selected);
        for(int i=0;i<slots;++i)append(firstTab+i,size);
    }else firstTab=pins;
    MoveWindow(tabs,px(8),0,used,px(43),TRUE);
    MoveWindow(GetDlgItem(win,Add),px(12)+used,px(5),px(34),px(34),TRUE);
    MoveWindow(GetDlgItem(win,TabList),w-px(42),px(5),px(34),px(34),TRUE);
    InvalidateRect(tabs,nullptr,FALSE);
}
int hovered=-1,draggedId=0,dropAt=-1;
POINT dragStart{};
int hitTab(HWND h,LPARAM l){
    RECT r{};GetClientRect(h,&r);
    int x=short(LOWORD(l));
    if(!PtInRect(&r,{x,short(HIWORD(l))}))return -1;
    for(auto cell:tabCells)
        if(x>=cell.left&&x<cell.right&&cell.index<int(pages.size()))return cell.index;
    return -1;
}
void paintTabs(HWND h,HDC dc){
    RECT r{};GetClientRect(h,&r);
    auto mem=CreateCompatibleDC(dc);
    auto bitmap=CreateCompatibleBitmap(dc,r.right,r.bottom);auto old=SelectObject(mem,bitmap);
    box(mem,r,strip);
    POINT mouse{};GetCursorPos(&mouse);ScreenToClient(h,&mouse);
    for(auto slot:tabCells){
        int i=slot.index,x=slot.left;
        if(i>=int(pages.size()))continue;
        auto& p=pages[i];
        RECT cell{x,px(6),slot.right-px(2),r.bottom};
        if(i==selected){
            box(mem,cell,white,12);box(mem,{x,px(26),cell.right,r.bottom},white);
        }else if(PtInRect(&cell,mouse))box(mem,cell,field,12);
        else box(mem,{cell.right-px(1),px(13),cell.right,px(32)},dark?RGB(51,68,92):RGB(185,198,217));
        if(i==dropAt)box(mem,{x,px(9),x+px(3),px(39)},accent);
        if(p.loading)art::icon(mem,Reload,x+px(21),px(24),px(16),accent);
        else if(p.sleeping)label(mem,{x+px(4),cell.top,x+px(37),r.bottom},L"Zz",smallFont,muted);
#ifdef MB_CEF
        else if(p.icon.paint(mem,x+px(13),px(16),px(16),i==selected?white:PtInRect(&cell,mouse)?field:strip)){}
#endif
        else art::icon(mem,Tabs,x+px(21),px(24),px(18),accent);
        if(p.pinned){
            box(mem,{x+px(10),r.bottom-px(3),x+px(32),r.bottom},accent,2);
            continue;
        }
        auto title=p.url.empty()?L"新标签页":wide(p.title.empty()?p.url:p.title);
#ifdef MB_CEF
        if(p.temporary)title=L"[临时] "+title;
        if(p.muted)title=L"[静音] "+title;
#endif
        label(mem,{x+px(37),cell.top,cell.right-px(29),r.bottom},title,smallFont,ink,DT_LEFT);
        label(mem,{cell.right-px(29),cell.top,cell.right-px(3),r.bottom},L"×",font,ink);
    }
    BitBlt(dc,0,0,r.right,r.bottom,mem,0,0,SRCCOPY);
    SelectObject(mem,old);DeleteObject(bitmap);DeleteDC(mem);
}
LRESULT CALLBACK stripProc(HWND h,UINT m,WPARAM w,LPARAM l)try{
    switch(m){
    case TCM_GETITEMCOUNT:return int(pages.size());
    case TCM_GETCURSEL:return selected;
    case WM_ERASEBKGND:return 1;
    case WM_PAINT:{PAINTSTRUCT ps{};paintTabs(h,BeginPaint(h,&ps));EndPaint(h,&ps);return 0;}
    case WM_PRINTCLIENT:paintTabs(h,(HDC)w);return 0;
    case WM_MOUSEWHEEL:{
        if(GET_KEYSTATE_WPARAM(w)&(MK_CONTROL|MK_SHIFT))break;
        static int wheel=0;
        wheel+=GET_WHEEL_DELTA_WPARAM(w);
        while(std::abs(wheel)>=WHEEL_DELTA){
            PostMessageW(win,WM_COMMAND,wheel>0?PrevTab:NextTab,0);
            wheel+=wheel>0?-WHEEL_DELTA:WHEEL_DELTA;
        }
        return 0;}
    case WM_RBUTTONUP:{
        int i=hitTab(h,l);
        if(i>=0){
            POINT point{short(LOWORD(l)),short(HIWORD(l))};ClientToScreen(h,&point);
            tabMenu(pages[i].id,point);
        }
        return 0;}
    case WM_LBUTTONDOWN:{
        int i=hitTab(h,l);
        if(i>=0){draggedId=pages[i].id;dragStart={short(LOWORD(l)),short(HIWORD(l))};SetCapture(h);}
        return 0;}
    case WM_CAPTURECHANGED:
        draggedId=0;dropAt=-1;InvalidateRect(h,nullptr,FALSE);return 0;
    case WM_MOUSEMOVE:{
        int i=hitTab(h,l);
        if(i==hovered&&!draggedId)return 0;
        hovered=i;
        TRACKMOUSEEVENT ev{sizeof(ev),TME_LEAVE,h,0};TrackMouseEvent(&ev);
        if(draggedId&&std::abs(int(short(LOWORD(l))-dragStart.x))>GetSystemMetrics(SM_CXDRAG))
            dropAt=i;
        InvalidateRect(h,nullptr,FALSE);return 0;}
    case WM_MOUSELEAVE:hovered=-1;InvalidateRect(h,nullptr,FALSE);return 0;
    case WM_MBUTTONUP:case WM_LBUTTONUP:{
        auto source=findTab(draggedId);
        bool moving=source&&m==WM_LBUTTONUP&&
            std::abs(int(short(LOWORD(l))-dragStart.x))>GetSystemMetrics(SM_CXDRAG);
        int to=hitTab(h,l);
        if(GetCapture()==h)ReleaseCapture();
        if(moving){
            if(to>=0&&to<int(pages.size())&&source->pinned==pages[to].pinned)moveTab(int(source-pages.data()),to);
            return 0;
        }
        if(to<0||to>=int(pages.size()))return 0;
        for(auto cell:tabCells)if(cell.index==to){
            bool close=m==WM_MBUTTONUP||(!pages[to].pinned&&short(LOWORD(l))>=cell.right-px(31));
            PostMessageW(win,close?WM_APP+10:SelectTabId,pages[to].id,0);
            break;
        }
        return 0;}
    }
    return DefWindowProcW(h,m,w,l);
}catch(const std::exception& e){error(e.what());return 0;}
void paintButton(const DRAWITEMSTRUCT& d){
    int id=d.CtlID;auto dc=d.hDC;RECT r=d.rcItem;
    bool chip=id==StartHome||id==Saved||id==Manage;
    COLORREF bg=chip?art::sky:id==Add||id==TabList?strip:id==Star?field:white;
    POINT mouse{};GetCursorPos(&mouse);ScreenToClient(d.hwndItem,&mouse);
    bool hot=PtInRect(&r,mouse),down=(d.itemState&ODS_SELECTED)!=0;
    bool focus=GetFocus()==d.hwndItem;
    if(id>=BookmarkFirst&&id<=BookmarkFirst+10){
        box(dc,r,white);
        if(hot||focus||down)box(dc,r,field,10);
        r.left+=px(8);r.right-=px(5);
        label(dc,r,value(d.hwndItem),smallFont,focus?accent:ink,DT_LEFT);
        return;
    }
    if(id==Customize){
        box(dc,r,down||focus?accent:hot?field:white);
        label(dc,r,L"自定义此页",smallFont,down||focus?white:accent);
        return;
    }
    if(id>=SiteFirst&&id<SiteFirst+6){
        box(dc,r,art::sky);
        if(hot||down||focus)box(dc,r,field,12);
        int mid=r.right/2;
        auto name=value(d.hwndItem);
        auto color=(id-SiteFirst)%3==0?accent:(id-SiteFirst)%3==1?RGB(14,133,121):RGB(130,91,190);
        RECT circle{mid-px(17),px(4),mid+px(17),px(38)};
        box(dc,circle,color,17);
        auto initial=name.substr(0,!name.empty()&&IS_HIGH_SURROGATE(name[0])?2:1);
        label(dc,circle,initial,font,(dark&&color==accent)?white:RGB(255,255,255));
        label(dc,{px(2),px(39),r.right-px(2),r.bottom},name,smallFont,focus?accent:ink);
        return;
    }
    box(dc,r,bg);
    auto surface=bg;
    if(chip||hot||down||focus||id==SearchSubmit){
        int radius=id==SearchSubmit?20:chip?15:12;
        if(focus||chip){
            box(dc,r,focus?accent:dark?RGB(55,75,108):RGB(213,226,243),radius);
            int edge=px(focus?2:1);InflateRect(&r,-edge,-edge);
        }
        auto fill=id==SearchSubmit?(down?RGB(11,59,165):hot?RGB(16,76,199):accent):
            dark?(down?RGB(64,91,128):hot?RGB(50,69,97):white):down?RGB(197,217,250):hot?RGB(226,237,254):white;
        surface=fill;
        box(dc,r,fill,radius);
    }
    int cy=d.rcItem.bottom/2;
#ifdef MB_CEF
    if(id>=ActionFirst && id<ActionFirst+int(extensionManager.actions.size())){
        const auto& item=extensionManager.actions[id-ActionFirst];
        int size=px(20);
        if(!item.paint(dc,(d.rcItem.right-size)/2,cy-size/2,size,surface)){
            box(dc,{px(6),px(6),px(28),px(28)},accent,7);
            label(dc,d.rcItem,item.title.substr(0,1),smallFont,white);
        }
        return;
    }
#endif
    if(chip){
        auto tint=id==StartHome?accent:id==Saved?(dark?RGB(254,194,94):RGB(166,92,13)):(dark?RGB(95,221,198):RGB(5,126,117));
        art::icon(dc,id,px(24),cy,px(19),tint);
        r.left=px(41);label(dc,r,value(d.hwndItem),smallFont,ink,DT_LEFT);
    }else art::icon(dc,id==Reload&&!pages.empty()&&current().loading?StopPage:id,d.rcItem.right/2,cy,px(id==SearchSubmit?23:19),
                     (d.itemState&ODS_DISABLED)?muted:id==SearchSubmit?white:id==Star&&marked?accent:ink);
    if(id==Downloads&&downloadLevel>=0){
        box(dc,{px(6),cy+px(12),px(30),cy+px(15)},strip);
        box(dc,{px(6),cy+px(12),px(6)+std::max(px(3),MulDiv(px(24),downloadLevel,100)),cy+px(15)},accent);
    }
}
int shortcut(int key,bool ctrl,bool shift,bool alt){
    if((key==VK_F6&&!alt&&!ctrl&&!shift)||(key=='D'&&alt&&!ctrl&&!shift))return FocusAddress;
    if(ctrl&&!alt&&key==VK_PRIOR)return shift?MovePrevious:PrevTab;
    if(ctrl&&!alt&&key==VK_NEXT)return shift?MoveNext:NextTab;
    if(key==VK_ESCAPE&&shift&&!ctrl&&!alt)return ResourceView;
    if(key==VK_F3&&!alt&&!ctrl)return shift?FindPreviousPage:FindNextPage;
    if(ctrl){
        if(key==VK_OEM_COMMA&&!alt&&!shift)return Preferences;
        if(key=='F'&&!shift&&!alt)return FindPage;
        if(key=='A'&&shift&&!alt)return SearchTabs;
        if(key=='B'&&shift&&!alt)return ToggleBookmarks;
        if(key=='G'&&!alt)return shift?FindPreviousPage:FindNextPage;
#ifdef MB_CEF
        if(key==VK_OEM_PLUS||key==VK_ADD)return ZoomIn;
        if(key==VK_OEM_MINUS||key==VK_SUBTRACT)return ZoomOut;
        if(key=='0'||key==VK_NUMPAD0)return ResetZoom;
        if(key=='N'&&shift&&!alt)return PrivateTab;
        if(key=='J'&&!shift&&!alt)return Downloads;
        if(key=='E'&&shift&&!alt)return Extensions;
#endif
        if(key=='L')return FocusAddress;
        if(key=='T')return shift?Reopen:Add;
        if(key=='H'&&!shift&&!alt)return History;
        if(key=='O'&&shift&&!alt)return Saved;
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
    bool input=h==bar||h==search;
    if(h==bar){
        static bool selectOnClick=false;
        if(m==WM_LBUTTONDOWN)selectOnClick=GetFocus()!=bar&&!(w&MK_SHIFT);
        if(m==WM_KILLFOCUS||m==WM_CANCELMODE||m==WM_LBUTTONDBLCLK)selectOnClick=false;
        if(m==WM_LBUTTONUP&&selectOnClick){
            selectOnClick=false;
            auto result=DefSubclassProc(h,m,w,l);
            DWORD a{},b{};SendMessageW(h,EM_GETSEL,(WPARAM)&a,(LPARAM)&b);
            if(a==b&&GetFocus()==bar)SendMessageW(h,EM_SETSEL,0,-1);
            return result;
        }
    }
    if(GetDlgCtrlID(h)==SearchSubmit){
        // Use the actual message coordinates, including on remote desktops.
        // Route submission through the same tab-checked path as Return.
        static int pressedTab=0;
        if((m==WM_LBUTTONDOWN||m==WM_LBUTTONDBLCLK)&&!pages.empty()){
            SetFocus(h);SetCapture(h);pressedTab=current().id;
            SendMessageW(h,BM_SETSTATE,TRUE,0);return 0;
        }
        if(m==WM_CAPTURECHANGED||m==WM_CANCELMODE){
            pressedTab=0;SendMessageW(h,BM_SETSTATE,FALSE,0);
        }
        if(m==WM_LBUTTONUP&&pressedTab){
            int id=pressedTab;pressedTab=0;
            RECT bounds{};GetClientRect(h,&bounds);
            bool inside=PtInRect(&bounds,{short(LOWORD(l)),short(HIWORD(l))});
            if(GetCapture()==h)ReleaseCapture();
            SendMessageW(h,BM_SETSTATE,FALSE,0);
            if(inside)PostMessageW(win,SubmitEdit,id,(LPARAM)search);
            return 0;
        }
        if(m==BM_CLICK){
            if(!pages.empty()&&IsWindowEnabled(h))SendMessageW(win,SubmitEdit,current().id,(LPARAM)search);
            return 0;
        }
    }
    // The portable launcher may not activate ComCtl32 v6 cue banners.
    if(input && (m==WM_PAINT || m==WM_PRINTCLIENT)){
        auto result=DefSubclassProc(h,m,w,l);
        if(composing!=h && GetWindowTextLengthW(h)==0){
            auto dc=w?(HDC)w:GetDC(h);
            RECT r{};GetClientRect(h,&r);r.left+=px(4);
            int state=SaveDC(dc);
            label(dc,r,h==bar?L"搜索或输入网址":L"搜索网页或输入网址",h==bar?font:searchFont,
                  muted,DT_LEFT);
            RestoreDC(dc,state);
            if(!w)ReleaseDC(h,dc);
        }
        return result;
    }
    if(input && m==WM_IME_STARTCOMPOSITION){suggestions::hide();composing=h;InvalidateRect(h,nullptr,TRUE);}
    if((m==WM_IME_ENDCOMPOSITION||m==WM_KILLFOCUS)&&composing==h){composing=nullptr;InvalidateRect(h,nullptr,TRUE);}
    if(m==WM_NCDESTROY)RemoveWindowSubclass(h,controlProc,1);
    if(input && composing==h)return DefSubclassProc(h,m,w,l);
    if(m==WM_KEYDOWN||m==WM_SYSKEYDOWN){
        int id=shortcut(int(w),GetKeyState(VK_CONTROL)<0,GetKeyState(VK_SHIFT)<0,GetKeyState(VK_MENU)<0);
        if(id){PostMessageW(win,WM_COMMAND,id,0);return 0;}
        if(h==bar&&w==VK_RETURN&&GetKeyState(VK_MENU)<0&&GetKeyState(VK_CONTROL)>=0){
            if(!(l&(1L<<30))&&!pages.empty())PostMessageW(win,SubmitNew,current().id,(LPARAM)h);
            return 0;
        }
        if(h==bar&&!(l&(1L<<30)&&w==VK_RETURN)){
            try{if(suggestions::key(int(w)))return 0;}
            catch(const std::exception& e){error(e.what());return 0;}
        }
        if(w==VK_TAB){
            HWND next=GetNextDlgTabItem(win,h,GetKeyState(VK_SHIFT)<0);
            if(next)SetFocus(next);
            return 0;
        }
        if(h==view&&w==VK_ESCAPE){PostMessageW(win,WM_APP+11,0,0);return 0;}
        if(input && w==VK_RETURN){
            if(!(l&(1L<<30))&&!pages.empty())PostMessageW(win,SubmitEdit,current().id,(LPARAM)h);
            return 0;
        }
        if(input && w==VK_ESCAPE&&!pages.empty()){
            SetWindowTextW(h,h==bar?wide(current().url).c_str():L"");if(h==bar)resetAddress();SendMessageW(h,EM_SETSEL,0,-1);return 0;
        }
        if(!input && w==VK_RETURN && h!=view && h!=links){
            SendMessageW(h,BM_CLICK,0,0);return 0;
        }
    }
    if((m==WM_CHAR||m==WM_SYSCHAR)&&input&&(w==VK_RETURN||w==VK_ESCAPE||w==VK_TAB))return 0;
    if(m==WM_MOUSEMOVE&&!input){
        TRACKMOUSEEVENT ev{sizeof(ev),TME_LEAVE,h,0};TrackMouseEvent(&ev);
        if(!GetPropW(h,L"mb.hover")){
            SetPropW(h,L"mb.hover",HANDLE(1));InvalidateRect(h,nullptr,FALSE);
        }
    }
    if(m==WM_MOUSELEAVE||m==WM_NCDESTROY){
        RemovePropW(h,L"mb.hover");
        if(m==WM_MOUSELEAVE)InvalidateRect(h,nullptr,FALSE);
    }
    return DefSubclassProc(h,m,w,l);
}
