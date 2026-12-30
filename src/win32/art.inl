// System GDI+ only. The same coordinates drive hit testing and painting.
namespace art {
using namespace Gdiplus;
Color rgb(COLORREF c){return Color(GetRValue(c),GetGValue(c),GetBValue(c));}
struct Session {
    ULONG_PTR token{};
    Session(){
        GdiplusStartupInput init;
        if(GdiplusStartup(&token,&init,nullptr)!=Ok)throw Error("Cannot initialize GDI+");
    }
    ~Session(){GdiplusShutdown(token);}
};
void pill(HDC dc,RECT r,int radius,COLORREF fill){
    Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
    GraphicsPath path;
    int d=std::min<int>(px(2*radius),std::min(r.right-r.left,r.bottom-r.top)-1);
    if(d<1)return;
    path.AddArc(int(r.left),int(r.top),d,d,180,90);
    path.AddArc(int(r.right)-d-1,int(r.top),d,d,270,90);
    path.AddArc(int(r.right)-d-1,int(r.bottom)-d-1,d,d,0,90);
    path.AddArc(int(r.left),int(r.bottom)-d-1,d,d,90,90);
    path.CloseFigure();
    SolidBrush b(rgb(fill));g.FillPath(&b,&path);
}
void shape(Graphics& g,Color color,std::initializer_list<PointF> points){
    SolidBrush b(color);g.FillPolygon(&b,points.begin(),int(points.size()));
}
void icon(HDC dc,int id,int x,int y,int size,COLORREF color){
    Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.TranslateTransform(float(x)-size*.5f,float(y)-size*.5f);
    g.ScaleTransform(size/24.f,size/24.f);
    Pen pen(rgb(color),1.85f);
    pen.SetLineJoin(LineJoinRound);pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
    SolidBrush fill(rgb(color));
    auto line=[&](std::initializer_list<PointF> points){g.DrawLines(&pen,points.begin(),int(points.size()));};
    switch(id){
    case Tabs:
        shape(g,Color(27,91,216),{{1,10},{23,2},{15,23},{10,15}});
        shape(g,Color(61,161,250),{{1,10},{23,2},{10,15}});
        shape(g,Color(12,55,154),{{10,15},{23,2},{8,20}});
        break;
    case SearchBox:g.DrawEllipse(&pen,3,3,14,14);line({{15,15},{21,21}});break;
    case Back:line({{20,12},{4,12},{11,5}});line({{4,12},{11,19}});break;
    case Next:case SearchSubmit:line({{4,12},{20,12},{13,5}});line({{20,12},{13,19}});break;
    case Reload:g.DrawArc(&pen,4,4,16,16,0,320);line({{19,3},{19,8},{14,8}});break;
    case StartHome:case Home:
        line({{2,11},{12,3},{22,11}});line({{5,9},{5,20},{10,20},{10,14},{14,14},{14,20},{19,20},{19,9}});
        break;
    case Saved:line({{5,21},{5,4},{19,4},{19,21},{12,16},{5,21}});break;
    case Extensions:case Manage:
        line({{4,4},{9,4},{9,3},{10,1.5f},{12,1},{14,1.5f},{15,3},{15,4},{20,4},{20,9},
              {21,9},{22.5f,10},{23,12},{22.5f,14},{21,15},{20,15},{20,20},{14,20},
              {14,18},{13,16.5f},{11,16},{9,16.5f},{8,18},{8,20},{4,20},{4,14},
              {6,14},{7.5f,13},{8,11},{7.5f,9},{6,8},{4,8},{4,4}});
        break;
    case Star:{
        PointF pts[]={{12,2},{15,9},{22,9.5f},{16.5f,14.5f},{18,21.5f},{12,18},{6,21.5f},
                      {7.5f,14.5f},{2,9.5f},{9,9}};
        if(marked)g.FillPolygon(&fill,pts,10);
        g.DrawPolygon(&pen,pts,10);break;}
    case Add:line({{4,12},{20,12}});line({{12,4},{12,20}});break;
    case TabList:line({{5,9},{12,16},{19,9}});break;
    case Menu:for(int n:{5,12,19})g.FillEllipse(&fill,10,n-2,4,4);break;
    }
}
constexpr COLORREF sky=RGB(241,247,255);
int centerY(int h){return std::max(px(194),(h+px(35))/2);}
RECT searchRect(int w,int h){
    int half=std::min(px(305),w/2-px(32)),y=centerY(h);
    return {w/2-half,y,w/2+half,y+px(64)};
}
void landscape(HDC dc,int width,int height){
    // Keep a clear horizon beneath the shortcut row on short windows.
    int top=std::max(centerY(height)+px(136),height*65/100);
    if(top>=height)return;
    Graphics g(dc);g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.TranslateTransform(0.f,float(top));
    float sx=width/1200.f,sy=(height-top)/250.f;
    g.ScaleTransform(sx,sy);
    SolidBrush sun(Color(255,211,150));
    float ry=std::min(47.f,46.f*sx/sy);
    g.FillEllipse(&sun,905.f-ry*sy/sx,81.f-ry,2.f*ry*sy/sx,2.f*ry);
    shape(g,Color(216,231,248),{{0,40},{82,67},{157,50},{260,102},{377,78},{448,107},{590,67},
        {728,110},{782,87},{861,109},{980,69},{1050,90},{1200,36},{1200,250},{0,250}});
    shape(g,Color(193,217,243),{{0,25},{47,38},{135,88},{237,68},{384,124},{486,107},{672,151},
        {830,105},{957,127},{1042,85},{1132,103},{1200,69},{1200,250},{0,250}});
    shape(g,Color(156,195,232),{{0,56},{62,93},{131,86},{188,121},{311,134},{436,162},{611,186},
        {807,139},{941,146},{1079,107},{1131,112},{1200,76},{1200,250},{0,250}});
    shape(g,Color(183,218,248),{{0,166},{1200,166},{1200,250},{0,250}});
    Pen shimmer(Color(231,245,255),2.f);
    for(int i=0;i<16;++i){
        int x=410+(i*191)%430,y=171+i*5;
        g.DrawLine(&shimmer,x,y,x+16+(i*17)%79,y);
    }
    auto shore=[&](Color color,int baseY,int depth,int reach,int seed){
        SolidBrush b(color);
        std::vector<PointF> edge;
        auto coast=[&](int x){
            float t=float(x)/reach;
            return baseY+t*depth+float(6*sin(t*9)+3*sin(t*19));
        };
        for(int x=0;x<=reach;x+=3)edge.emplace_back(float(x),coast(x));
        edge.emplace_back(float(reach),255.f);edge.emplace_back(0.f,255.f);
        g.FillPolygon(&b,edge.data(),int(edge.size()));
        for(int x=0;x<reach;x+=4+(x*seed)%9){
            float t=float(x)/reach,p=float(x),y=coast(x)+5;
            float h=(14+((x*x+seed*x+seed)%49))*(1-t);
            shape(g,color,{{p,y-h},{p-h*.14f,y-h*.53f},{p-h*.07f,y-h*.57f},
                           {p-h*.21f,y-h*.22f},{p-h*.1f,y-h*.29f},{p-h*.27f,y+2},
                           {p+h*.27f,y+2},{p+h*.1f,y-h*.29f},{p+h*.21f,y-h*.22f},
                           {p+h*.07f,y-h*.57f},{p+h*.14f,y-h*.53f}});
        }
    };
    shore(Color(106,163,209),119,153,485,17);
    shore(Color(55,117,171),161,112,307,31);
    g.TranslateTransform(1200.f,0.f);g.ScaleTransform(-1.f,1.f);
    shore(Color(107,169,210),117,138,378,29);
    shore(Color(47,108,160),153,115,278,11);
}
}
