#pragma once
#include "Art.h"
#include <cstring>
#include <cstdio>

namespace gem {
// 一张顶端在前的 32 位 DIB。GDI+ 直接写入像素，呈现时无需再缩放整屏。
struct Surface {
    HDC dc=nullptr;
    HBITMAP handle=nullptr;
    HGDIOBJ previous=nullptr;
    BYTE* pixels=nullptr;
    Bitmap* image=nullptr;
    int w=0,h=0;
    Surface()=default;
    Surface(const Surface&)=delete;
    Surface& operator=(const Surface&)=delete;
    ~Surface(){release();}
    void release() {
        delete image;image=nullptr;
        if(dc && previous) SelectObject(dc,previous);
        if(handle) DeleteObject(handle);
        if(dc) DeleteDC(dc);
        handle=nullptr;dc=nullptr;previous=nullptr;pixels=nullptr;
    }
    bool init(int x,int y) {
        release();
        BITMAPINFO info{};
        w=x;h=y;
        auto& header=info.bmiHeader;
        header.biSize=sizeof header; header.biWidth=w; header.biHeight=-h;
        header.biPlanes=1; header.biBitCount=32; header.biCompression=BI_RGB;
        dc=CreateCompatibleDC(nullptr);
        void* addr=nullptr;
        handle=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&addr,nullptr,0);
        if(!handle || !dc) return false;
        pixels=static_cast<BYTE*>(addr);
        previous=SelectObject(dc,handle);
        image=new Bitmap(w,h,4*w,PixelFormat32bppPARGB,pixels);
        return image && image->GetLastStatus()==Ok;
    }
    void copyFrom(const Surface& from) {
        std::memcpy(pixels,from.pixels,size_t(w)*h*4);
    }
    void copyFrom(const Surface& from,const RECT& r) {
        for(int y=r.top;y<r.bottom;++y) {
            size_t offset=(y*w+r.left)*4;
            std::memcpy(pixels+offset,from.pixels+offset,(r.right-r.left)*4);
        }
    }
};

class Renderer {
    Surface landscape,base,hud,back;
    Sprites sprites{};
    int width=0,height=0,prevKey=-1;
    Page cachedPage=Page::Play;
    bool lastNight=false,wasPrize=false;
    float lastCycle=-1;
    bool dirty=true,markers=false,wasLocked=false;
    RECT area{},stats{},status{};
    RECT bounds(int x,int y,int w,int h) const {
        return {LONG(left+x*zoom),LONG(top+y*zoom),
                LONG(left+(x+w)*zoom+1),LONG(top+(y+h)*zoom+1)};
    }
    float zoom=1,left=0,top=0;
    void draw(Surface& target,const Session& ui,const Art& art,Layer layer) {
        Graphics g(target.image);
        if(layer==Layer::Landscape) g.Clear(0xff070e23);
        if(layer==Layer::Base) g.Clear(0);
        g.TranslateTransform(left,top);g.ScaleTransform(zoom,zoom);
        render(g,ui,art,layer,&sprites);
    }
    bool prepare(int w,int h,const Session& ui,const Art& art) {
        if(w==width && h==height) {
            if(lastNight!=ui.night) draw(landscape,ui,art,Layer::Landscape);
            if(cachedPage!=ui.page || lastNight!=ui.night || wasPrize!=ui.celebrating()) {
                cachedPage=ui.page;lastNight=ui.night;dirty=true;markers=false;
                wasPrize=ui.celebrating();
                draw(base,ui,art,Layer::Base);
            }
            return true;
        }
        width=height=0;
        if(!landscape.init(w,h) || !base.init(w,h) || !hud.init(w,h) || !back.init(w,h)) return false;
        zoom=float(w)/W;
        if(zoom*H>h) zoom=float(h)/H;
        left=(w-W*zoom)/2;top=(h-H*zoom)/2;
        area=bounds(X-4,Y-4,N*S+8,N*S+8);
        stats=bounds(741,132,324,347);
        status=bounds(290,715,620,61);
        sprites.prepare(art,zoom,left,top);
        draw(landscape,ui,art,Layer::Landscape);
        draw(base,ui,art,Layer::Base);
        wasPrize=ui.celebrating();
        width=w;height=h;dirty=true;cachedPage=ui.page;lastNight=ui.night;
        return true;
    }
public:
    static int frameKey(const Session& ui) {
        return int(ui.phase)*1000+ui.round*2+(ui.phase==Resolve && ui.ms>=RoundMs*.52f);
    }
    bool motionOnly(const Session& ui,RECT& dirtyArea) const {
        dirtyArea=area;
        return !dirty && !ui.help && frameKey(ui)==prevKey && ui.locked();
    }
    bool sameImage(const Renderer& other) const {
        if(width==0 || width!=other.width || height!=other.height) return false;
        return std::memcmp(back.pixels,other.back.pixels,size_t(width)*height*4)==0;
    }
    bool writeFrame(FILE* file) const {
        return back.pixels && std::fwrite(back.pixels,4,size_t(width)*height,file)==size_t(width)*height;
    }
    bool save(const wchar_t* path,const CLSID& png) const {
        return back.image && back.image->Save(path,&png,nullptr)==Ok;
    }
    void invalidate() { dirty=true; }
    bool hover(RECT& rect) {
        rect=area;
        if(dirty || wasLocked) return false;
        markers=true;
        return true;
    }
    void paint(HDC dc,int w,int h,const Session& ui,const Art& art,bool expose) {
        if(w<32 || h<32) return;
        if(!prepare(w,h,ui,art)) {
            if(!dc) return;
            Graphics g(dc);g.TranslateTransform(left,top);g.ScaleTransform(zoom,zoom);
            render(g,ui,art);
            return;
        }
        // 动画期间仅在进入下一轮或计分变化时更新面板和标记。
        int key=frameKey(ui);
        bool changed=key!=prevKey;
        bool updateStats=!dirty && wasLocked && ui.locked() && changed && !ui.help;
        bool full=dirty || (changed && !updateStats);
        // 景物、天气、静态前景、动态装饰各自独立。交换时固定天气，只恢复不透明棋盘区。
        bool idle=ui.ambient() && ui.playing() && !ui.over();
        bool pulse=ui.ambient() && lastCycle!=ui.cycle;
        lastCycle=ui.cycle;
        if(full) {
            hud.copyFrom(base);
            draw(hud,ui,art,Layer::Hud);
            if(idle) draw(hud,ui,art,Layer::Motion);
        } else if(updateStats || markers) {
            hud.copyFrom(base,area);
            if(updateStats) {
                hud.copyFrom(base,stats);
                hud.copyFrom(base,status);
                draw(hud,ui,art,Layer::Stats);
            } else {
                draw(hud,ui,art,Layer::Marks);
                if(idle) draw(hud,ui,art,Layer::Motion);
            }
        }
        if(full || updateStats || pulse) {
            back.copyFrom(landscape);
            if(ui.effects) draw(back,ui,art,Layer::Weather);
            Graphics blend(back.image);
            blend.SetInterpolationMode(InterpolationModeNearestNeighbor);
            blend.DrawImage(hud.image,0,0,w,h);
        } else if(markers || (ui.locked() && !ui.help)) back.copyFrom(hud,area);
        if(full || updateStats || markers || pulse || (ui.locked() && !ui.help))
            draw(back,ui,art,idle?Layer::Ambient:Layer::Motion);
        prevKey=key;wasLocked=ui.locked();dirty=markers=false;
        if(!dc) return;
        RECT box=full || expose || updateStats || !ui.locked() ? RECT{0,0,w,h} : area;
        BitBlt(dc,box.left,box.top,box.right-box.left,box.bottom-box.top,
               back.dc,box.left,box.top,SRCCOPY);
        GdiFlush();
    }
};
}
