// Win32 GDI. Only the painted region is supersampled, never the whole desktop.
namespace art {
struct PointF { float x,y; };
class Canvas {
    HDC dest;
    int x,y,w,h,state;
    HBITMAP bitmap;
    HGDIOBJ old;
public:
    HDC dc;
    int width,height;
    float sx,sy;
    bool flip=false;
    Canvas(HDC target,int left,int top,int cx,int cy,int scale,float unitsX,float unitsY)
        :dest(target),x(left),y(top),w(cx),h(cy),width(cx*scale),height(cy*scale){
        sx=width/unitsX;sy=height/unitsY;
        dc=CreateCompatibleDC(dest);
        bitmap=CreateCompatibleBitmap(dest,width,height);
        old=SelectObject(dc,bitmap);
        state=SaveDC(dest);
        StretchBlt(dc,0,0,width,height,dest,x,y,w,h,SRCCOPY);
        SelectObject(dc,GetStockObject(DC_BRUSH));
        SelectObject(dc,GetStockObject(NULL_PEN));
    }
    Canvas(const Canvas&)=delete;
    ~Canvas(){
        SetStretchBltMode(dest,HALFTONE);
        SetBrushOrgEx(dest,0,0,nullptr);
        StretchBlt(dest,x,y,w,h,dc,0,0,width,height,SRCCOPY);
        RestoreDC(dest,state);
        SelectObject(dc,old);DeleteObject(bitmap);DeleteDC(dc);
    }
    int X(float v)const{return int(std::round((flip?1200-v:v)*sx));}
    int Y(float v)const{return int(std::round(v*sy));}
    void path(const PointF* points,size_t count,bool closed=true){
        std::vector<POINT> pts;
        pts.reserve(count);
        for(size_t n=0;n<count;++n)pts.push_back({X(points[n].x),Y(points[n].y)});
        if(closed)Polygon(dc,pts.data(),int(count));
        else Polyline(dc,pts.data(),int(count));
    }
};
void pill(HDC dc,RECT r,int radius,COLORREF fill){
    int w=r.right-r.left,h=r.bottom-r.top;
    if(w<=0||h<=0)return;
    int d=std::min({px(2*radius),w,h});
    Canvas g(dc,r.left,r.top,w,h,2,float(w),float(h));
    SetDCBrushColor(g.dc,fill);
    RoundRect(g.dc,0,0,g.width+1,g.height+1,d*2,d*2);
}
void shape(Canvas& g,COLORREF color,std::initializer_list<PointF> points){
    SetDCBrushColor(g.dc,color);g.path(points.begin(),points.size());
}
void icon(HDC dc,int id,int x,int y,int size,COLORREF color){
    Canvas g(dc,x-size/2,y-size/2,size,size,4,24,24);
    HPEN pen=CreatePen(PS_SOLID,std::max(1,g.X(1.8f)),color);
    auto old=SelectObject(g.dc,id==Tabs?GetStockObject(NULL_PEN):(HGDIOBJ)pen);
    if(id!=Tabs&&id!=Menu&&!(id==Star&&marked))SelectObject(g.dc,GetStockObject(NULL_BRUSH));
    SetDCBrushColor(g.dc,color);
    auto line=[&](std::initializer_list<PointF> points){g.path(points.begin(),points.size(),false);};
    switch(id){
    case Tabs:
        shape(g,RGB(27,91,216),{{1,10},{23,2},{15,23},{10,15}});
        shape(g,RGB(61,161,250),{{1,10},{23,2},{10,15}});
        shape(g,RGB(12,55,154),{{10,15},{23,2},{8,20}});
        break;
    case IDC_PREF_TRANSFER:
        line({{3,7},{20,7},{15,2}});line({{21,17},{4,17},{9,22}});break;
    case IDC_PREF_LOOK:
        RoundRect(g.dc,g.X(2),g.Y(4),g.X(22),g.Y(18),g.X(4),g.Y(4));
        line({{12,18},{12,21}});line({{8,21},{16,21}});break;
    case IDC_PREF_PERF:
        Arc(g.dc,g.X(2),g.Y(3),g.X(22),g.Y(23),g.X(21),g.Y(18),g.X(3),g.Y(18));
        line({{12,15},{17,9}});line({{5,18},{19,18}});break;
    case IDC_PREF_PRIVACY:
        line({{12,2},{21,6},{20,14},{17,19},{12,22},{7,19},{4,14},{3,6},{12,2}});
        line({{8,12},{11,15},{16,9}});break;
    case IDC_PREF_TOOLS:
        line({{3,7},{7,7}});line({{13,7},{21,7}});line({{3,17},{12,17}});line({{18,17},{21,17}});
        Ellipse(g.dc,g.X(7),g.Y(4),g.X(13),g.Y(10));
        Ellipse(g.dc,g.X(12),g.Y(14),g.X(18),g.Y(20));break;
    case SearchBox:Ellipse(g.dc,g.X(3),g.Y(3),g.X(17),g.Y(17));line({{15,15},{21,21}});break;
    case Back:line({{20,12},{4,12},{11,5}});line({{4,12},{11,19}});break;
    case Next:case SearchSubmit:line({{4,12},{20,12},{13,5}});line({{20,12},{13,19}});break;
    case StopPage:line({{5,5},{19,19}});line({{5,19},{19,5}});break;
    case Reload:Arc(g.dc,g.X(4),g.Y(4),g.X(20),g.Y(20),g.X(19),g.Y(8),g.X(20),g.Y(12));line({{19,3},{19,8},{14,8}});break;
    case StartHome:case Home:
        line({{2,11},{12,3},{22,11}});line({{5,9},{5,20},{10,20},{10,14},{14,14},{14,20},{19,20},{19,9}});
        break;
    case Saved:line({{5,21},{5,4},{19,4},{19,21},{12,16},{5,21}});break;
    case Downloads:line({{12,2},{12,15},{6,9}});line({{12,15},{18,9}});line({{3,16},{3,21},{21,21},{21,16}});break;
    case Extensions:case Manage:
        line({{4,4},{9,4},{9,3},{10,1.5f},{12,1},{14,1.5f},{15,3},{15,4},{20,4},{20,9},
              {21,9},{22.5f,10},{23,12},{22.5f,14},{21,15},{20,15},{20,20},{14,20},
              {14,18},{13,16.5f},{11,16},{9,16.5f},{8,18},{8,20},{4,20},{4,14},
              {6,14},{7.5f,13},{8,11},{7.5f,9},{6,8},{4,8},{4,4}});
        break;
    case Star:{
        PointF pts[]={{12,2},{15,9},{22,9.5f},{16.5f,14.5f},{18,21.5f},{12,18},{6,21.5f},
                      {7.5f,14.5f},{2,9.5f},{9,9}};
        g.path(pts,10);break;}
    case Add:line({{4,12},{20,12}});line({{12,4},{12,20}});break;
    case IDC_FIND_PREV:line({{5,15},{12,8},{19,15}});break;
    case TabList:line({{5,9},{12,16},{19,9}});break;
    case Menu:
        SelectObject(g.dc,GetStockObject(NULL_PEN));
        for(int n:{5,12,19})Ellipse(g.dc,g.X(10),g.Y(n-2),g.X(14),g.Y(n+2));
        break;
    }
    SelectObject(g.dc,old);DeleteObject(pen);
}
COLORREF sky=RGB(241,247,255);
int centerY(int h){return std::max(px(desktop.bookmarkBar?221:194),(h+px(35))/2);}
RECT searchRect(int w,int h){
    int half=std::min(px(305),w/2-px(32)),y=centerY(h);
    return {w/2-half,y,w/2+half,y+px(64)};
}
void landscape(HDC dc,int width,int height){
    // Keep a clear horizon beneath the shortcut row on short windows.
    int top=std::max(centerY(height)+px(136),height*65/100);
    if(top>=height)return;
    Canvas g(dc,0,top,width,height-top,width>2000?1:2,1200,250);
    if(dark){
        SetDCBrushColor(g.dc,RGB(143,172,212));
        for(int i=0;i<35;++i){
            int x=g.X((i*317+93)%1200),y=g.Y((i*i*19+11)%77);
            Ellipse(g.dc,x-1,y-1,x+2,y+2);
        }
    }
    SetDCBrushColor(g.dc,dark?RGB(231,236,255):RGB(255,211,150));
    int radius=std::min(g.X(46),g.Y(47)),cx=g.X(905),cy=g.Y(81);
    Ellipse(g.dc,cx-radius,cy-radius,cx+radius,cy+radius);
    shape(g,dark?RGB(42,59,88):RGB(216,231,248),{{0,40},{82,67},{157,50},{260,102},{377,78},{448,107},{590,67},
        {728,110},{782,87},{861,109},{980,69},{1050,90},{1200,36},{1200,250},{0,250}});
    shape(g,dark?RGB(51,75,110):RGB(193,217,243),{{0,25},{47,38},{135,88},{237,68},{384,124},{486,107},{672,151},
        {830,105},{957,127},{1042,85},{1132,103},{1200,69},{1200,250},{0,250}});
    shape(g,dark?RGB(59,91,132):RGB(156,195,232),{{0,56},{62,93},{131,86},{188,121},{311,134},{436,162},{611,186},
        {807,139},{941,146},{1079,107},{1131,112},{1200,76},{1200,250},{0,250}});
    shape(g,dark?RGB(33,61,98):RGB(183,218,248),{{0,166},{1200,166},{1200,250},{0,250}});
    SetDCBrushColor(g.dc,dark?RGB(77,111,152):RGB(231,245,255));
    for(int i=0;i<16;++i){
        int x=410+(i*191)%430,y=171+i*5;
        Rectangle(g.dc,g.X(x),g.Y(y),g.X(x+16+(i*17)%79),g.Y(y+2)+1);
    }
    auto shore=[&](COLORREF color,int baseY,int depth,int reach,int seed){
        SetDCBrushColor(g.dc,color);
        std::vector<PointF> edge;
        auto coast=[&](int x){
            float t=float(x)/reach;
            return baseY+t*depth+float(6*sin(t*9)+3*sin(t*19));
        };
        for(int x=0;x<=reach;x+=3)edge.emplace_back(float(x),coast(x));
        edge.emplace_back(float(reach),255.f);edge.emplace_back(0.f,255.f);
        g.path(edge.data(),edge.size());
        for(int x=0;x<reach;x+=4+(x*seed)%9){
            float t=float(x)/reach,p=float(x),y=coast(x)+5;
            float h=(14+((x*x+seed*x+seed)%49))*(1-t);
            shape(g,color,{{p,y-h},{p-h*.14f,y-h*.53f},{p-h*.07f,y-h*.57f},
                           {p-h*.21f,y-h*.22f},{p-h*.1f,y-h*.29f},{p-h*.27f,y+2},
                           {p+h*.27f,y+2},{p+h*.1f,y-h*.29f},{p+h*.21f,y-h*.22f},
                           {p+h*.07f,y-h*.57f},{p+h*.14f,y-h*.53f}});
        }
    };
    shore(dark?RGB(32,54,82):RGB(106,163,209),119,153,485,17);
    shore(dark?RGB(17,38,60):RGB(55,117,171),161,112,307,31);
    g.flip=true;
    shore(dark?RGB(36,57,85):RGB(107,169,210),117,138,378,29);
    shore(dark?RGB(16,35,56):RGB(47,108,160),153,115,278,11);
}
}
