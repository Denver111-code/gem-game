#include "Art.h"
#include <shlwapi.h>
#pragma comment(lib,"shlwapi.lib")
#pragma comment(lib,"gdiplus.lib")

namespace gem {
// 各宝石由外轮廓、腰部三角切面、内台面和两个镜面高光组成。
static void cut(Bitmap& bmp,int kind) {
    Graphics g(&bmp);
    g.Clear(0);g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.TranslateTransform(90.f,90.f);g.ScaleTransform(2.f,2.f);
    Painter p{g};
    constexpr DWORD palette[][6]={
        {},
        {0xffff5681,0xffbe093d,0xff710f40,0xffff4766,0xffff9e9e,0xffffdad8},
        {0xff43ffbc,0xff00b998,0xff00656a,0xff16d79b,0xff9cffd3,0xffdcffdf},
        {0xffffec6c,0xffff9b14,0xffbd490d,0xffffbe16,0xffffef8a,0xfffff7cc},
        {0xffe79aff,0xff8d38ea,0xff4c1a99,0xffb855ff,0xfff0adff,0xffffdeff},
        {0xff77f9ff,0xff1689fa,0xff1632ac,0xff3dbeff,0xff82e9ff,0xffe2ffff}
    };
    const auto& col=palette[kind];
    constexpr int counts[]={0,10,8,10,4,6};
    int n=counts[kind];
    PointF out[10],in[10],bottom[10];
    for(int i=0;i<n;++i) {
        float a=(i+(kind==Red?.5f:0.f))*2*Pi/n;
        float r=kind==Yellow?(i%2?18.5f:34.f):kind==Purple?34.f:30.f;
        float x=r*std::sin(a),y=-r*std::cos(a);
        if (kind==Green) {
            constexpr int xx[]={-17,17,28,28,17,-17,-28,-28},yy[]={-27,-27,-16,16,27,27,16,-16};
            x=float(xx[i]);y=float(yy[i]);
        }
        if (kind==Blue) x*=1.11f;
        if (kind==Purple) x*=.88f;
        out[i]={x,y-1};bottom[i]={x,y+3};
        float k=kind==Yellow?.48f:kind==Purple?.62f:.66f;
        in[i]={x*k,y*k-3};
    }
    for(int j=0;j<5;++j) p.dot(0,1,40.f-j*2,alpha(col[0],.023f));
    SolidBrush side(col[2]);g.FillPolygon(&side,bottom,n);
    SolidBrush under(col[1]);g.FillPolygon(&under,out,n);
    for(int i=0;i<n;++i) {
        int j=(i+1)%n;
        float z=out[i].Y+.45f*out[i].X;
        DWORD a=z<-17?col[5]:z<0?col[4]:z<18?col[3]:col[2];
        DWORD b=i%2?col[1]:col[3];
        if (kind==Yellow && i%2) b=col[4];
        PointF facet[]={out[i],out[j],in[i]};
        PointF edge[]={in[i],in[j],out[j]};
        SolidBrush br1(a),br2(b);
        g.FillPolygon(&br1,facet,3);g.FillPolygon(&br2,edge,3);
        p.line(out[i].X,out[i].Y,in[i].X,in[i].Y,0x86ffffff,.72f);
    }
    LinearGradientBrush table(PointF(-4,-22),PointF(6,21),Color(col[0]),Color(col[1]));
    g.FillPolygon(&table,in,n);
    Pen pl(0x9bffffff,1.f),rim(col[4],1.1f);
    g.DrawPolygon(&pl,in,n);g.DrawPolygon(&rim,out,n);
    GraphicsPath mask;mask.AddPolygon(in,n);
    g.SetClip(&mask);
    SolidBrush streak(0x44ffffff);
    PointF light[]={{-30,-30},{22,-30},{-23,7}};
    g.FillPolygon(&streak,light,3);g.ResetClip();
    if (kind==Yellow) p.star(-5,-9,3.8f,White);
    else {p.star(-10,-14,4.7f,White);p.dot(-5,-17,1.3f,0xdfffffff);}
}
Art::Art() {
    auto load=[](int id, IStream*& dataStream) -> Bitmap* {
        HRSRC res=FindResource(nullptr,MAKEINTRESOURCE(id),RT_RCDATA);
        if(!res) return nullptr;
        auto data=static_cast<const BYTE*>(LockResource(LoadResource(nullptr,res)));
        dataStream=SHCreateMemStream(data,SizeofResource(nullptr,res));
        return dataStream?Bitmap::FromStream(dataStream):nullptr;
    };
    scene=load(102,stream);
    evening=load(101,nightStream);
    for(int i=1;i<=5;++i) {
        jewels[i]=new Bitmap(180,180,PixelFormat32bppPARGB);
        cut(*jewels[i],i);
    }
}
Art::~Art() {
    for(auto* j:jewels) delete j;
    delete scene;delete evening;
    if(nightStream) nightStream->Release();
    if(stream) stream->Release();
}

void Painter::icon(Action a,float x,float y,DWORD c,bool on) {
    auto save=g.Save();g.TranslateTransform(x,y);
    Pen pen(c,2.3f);pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
    pen.SetLineJoin(LineJoinRound);
    auto l=[&](float u,float v,float s,float t){line(u,v,s,t,c,2.3f);};
    switch (a) {
    case Hint:
        g.DrawArc(&pen,-9,-13,18,18,135,270);
        l(-6,3,-4,6);l(6,3,4,6);l(-4,9,4,9);l(-2,12,2,12);
        star(0,-4,4.5f,c);l(-15,-5,-13,-5);l(13,-5,15,-5);break;
    case Undo:
        g.DrawBezier(&pen,-12,-6,16,-9,17,12,-2,10);
        l(-12,-6,-6,-12);l(-12,-6,-6,0);break;
    case Replay: {
        g.DrawArc(&pen,-11,-11,22,22,-134,306);
        l(-8,-8,-8,-14);l(-8,-8,-2,-8);
        PointF tri[]={{-3,-5},{5,0},{-3,5}};SolidBrush b(c);g.FillPolygon(&b,tri,3);break;}
    case Reset:
        g.DrawArc(&pen,-11,-11,22,22,12,137);g.DrawArc(&pen,-11,-11,22,22,192,137);
        l(-10,6,-10,0);l(-10,6,-4,6);l(10,-6,10,0);l(10,-6,4,-6);break;
    case Sound: {
        PointF speaker[]={{-11,-4},{-6,-4},{0,-10},{0,10},{-6,4},{-11,4}};
        g.DrawPolygon(&pen,speaker,6);
        if(on) {g.DrawArc(&pen,-3,-6,10,12,-55,110);g.DrawArc(&pen,-8,-10,20,20,-48,96);}
        else {l(5,-4,12,4);l(5,4,12,-4);}break;}
    case Help:
        g.DrawEllipse(&pen,-12,-12,24,24);
        g.DrawBezier(&pen,-4,-4,-4,-11,9,-7,2,-1);l(2,-1,0,1);dot(0,6,1.45f,c);break;
    default: break;
    }
    g.Restore(save);
}
}
