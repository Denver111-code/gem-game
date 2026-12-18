#include "Art.h"

namespace gem {
namespace {
struct View : Painter {
    const Session& ui;
    const Art& art;
    void jewel(float cx,float cy,int kind,float k=1) {
        if (kind<1 || kind>5 || k<.035f) return;
        float r=45*k;
        g.DrawImage(art.jewels[kind],RectF(cx-r,cy-r,2*r,2*r));
    }
    void panel(float x,float y,float w,float h) {
        box(x-4,y+7,w+8,h+2,31,0x61030823);
        box(x,y,w,h,28,0xf0182e55,0xf40a1534,0xaf93cdfd,1.6f);
        box(x+5,y+5,w-10,h-10,24,0x08081639,0,0x2caaceff);
        line(x+33,y+1,x+w-33,y+1,0x71ccf8ff,1);
    }
    void title() {
        jewel(158,61,Blue,1.04f);
        star(130,38,7,Gold);star(185,70,5,White);
        label(L"宝石消消乐",205,30,330,67,42,0xcc020729,true);
        label(L"宝石消消乐",205,27,330,67,42,White,true);
        constexpr Action icons[]={Sound,Help};
        for(Action a:icons) {
            auto b=buttons[a];
            box(float(b.x),float(b.y),48,48,24,ui.hot==a?0xed2d5689:0xc9112244,0,0x897fbee4);
            icon(a,b.x+24.f,b.y+24.f,ui.hot==a?Aqua:White,ui.sound);
        }
    }
    void particles(float cx,float cy,float t) {
        if(t<=0 || t>=1) return;
        for(int i=0;i<9;++i) {
            float a=i*Pi*2/9+.21f,d=(i%2?39:52)*std::sqrt(t);
            star(cx+std::cos(a)*d,cy+std::sin(a)*d+13*t*t,(1-t)*(i%2?5:8),alpha(i%2?White:Gold,1-t*t));
        }
    }
    void board() {
        panel(120,118,580,580);
        bool swap=ui.phase==Exchange || ui.phase==Bounce, review=ui.phase==Review;
        bool resolving=ui.phase==Resolve;
        const Frame* f=(resolving||review)?game_frame(ui.game,ui.round):nullptr;
        float t=review?.17f:float(ui.ms)/RoundMs;
        Move suggest=ui.down.valid()?Move{ui.down,ui.dragTarget(ui.hover)}:ui.hint;
        const Grid& grid=swap?ui.origin:f?(t<.52f?f->before:f->after):ui.state().board.cells;
        for (int r=0;r<N;++r) for(int c=0;c<N;++c) {
            Pos p{r,c};float x=float(X+c*S),y=float(Y+r*S);
            bool hilite=suggest.a==p || suggest.b==p || ui.selected==p || ui.down==p;
            bool hot=(ui.keyboard?ui.cursor==p:ui.hover==p) && ui.phase==Idle && !ui.over();
            bool marked=f && f->marked.cell[r][c] && t<.52f;
            DWORD stroke=marked?Gold:hilite?Aqua:hot?0xffe6faff:0x486381b6;
            DWORD top=marked?0xff825632:hilite?0xff106471:hot?0xff365481:0xff233e6a;
            DWORD bot=marked?0xff482745:hilite?0xff124660:0xff102044;
            box(x+3,y+4,84,84,16,0x88020721);
            box(x+3,y+3,84,84,16,top,bot,stroke,(hilite||marked)?2.8f:hot?2:1);
        }
        auto clip=g.Save();
        g.SetClip(Rect(X-1,Y-1,N*S+2,N*S+2));
        for (int r=0;r<N;++r) for(int c=0;c<N;++c) {
            Pos p{r,c};
            float cx=X+S*c+45.f,cy=Y+S*r+45.f,k=1;
            if (swap && (ui.moving.a==p || ui.moving.b==p)) {
                Pos dest=ui.moving.a==p?ui.moving.b:ui.moving.a;
                float u=float(ui.ms)/SwapMs;
                if (u>1) u=2-u;
                u=ease(u);
                cx+=(dest.c-c)*S*u+(dest.r-r)*std::sin(Pi*u)*14;
                cy+=(dest.r-r)*S*u-(dest.c-c)*std::sin(Pi*u)*14;
            } else if (f && t>=.52f) {
                float u=clamp((t-.52f)/.43f);
                cy-=f->distance.cell[r][c]*S*(1-u*u);
                if (u>=1 && f->distance.cell[r][c]) cy+=3*std::sin(Pi*(t-.95f)/.05f);
            } else if (f && f->marked.cell[r][c]) {
                k=(1+.12f*std::sin(Pi*clamp(t/.38f)))*(1-ease((t-.32f)/.19f));
            } else if (ui.phase==Idle && (ui.selected==p || ui.down==p)) {k=1.12f;cy-=3;}
            jewel(cx,cy,grid.cell[r][c],k);
            // 圆环必须跟随当前绘制的那份棋盘：交换动画用 origin 快照，
            // 消除/回放用帧内快照，静止时才读结算后的棋局，避免提前出现或中途消失。
            int pw=0;
            if (swap) pw=ui.originPower[r][c];
            else if (f) pw=(t<.52f?f->powerBefore[r][c]:f->powerAfter[r][c]);
            else pw=game_power(ui.game,p);
            if(pw==GEM_BOMB) {
                Pen ring(0xffffd166,3.2f);g.DrawEllipse(&ring,cx-31.f,cy-31.f,62.f,62.f);
                star(cx,cy,9,0xffff9b3d);
            } else if(pw==GEM_RAINBOW) {
                Pen ring(0xff9df7ff,3.2f);g.DrawEllipse(&ring,cx-32.f,cy-32.f,64.f,64.f);
                for(int z=0;z<5;++z) star(cx-18+z*9,cy-15,6,Gold);
            }
        }
        if (resolving) for (int r=0;r<N;++r) for (int c=0;c<N;++c)
            if (f->marked.cell[r][c]) particles(X+45.f+c*S,Y+45.f+r*S,(t-.35f)/.46f);
        g.Restore(clip);
        // 用双向箭头说明推荐交换的方向。
        if(suggest && !ui.over()) {
            Pos a=suggest.a,b=suggest.b;
            auto saved=g.Save();
            g.TranslateTransform(X+(a.c+b.c+1)*45.f,Y+(a.r+b.r+1)*45.f);
            if(a.c==b.c) g.RotateTransform(90);
            dot(0,0,15,0xff091939);dot(0,0,13,Aqua);
            line(-7,0,7,0,0xff112645,2.3f);
            for(int z=-1;z<=1;z+=2) {line(8.f*z,0,4.f*z,4,0xff112645,2.3f);line(8.f*z,0,4.f*z,-4,0xff112645,2.3f);}
            g.Restore(saved);
        }
    }
    void side() {
        panel(728,118,352,580);
        box(746,138,315,49,15,0xa305102b);
        for (int i=Classic;i<=Cross;++i) {
            const auto& b=buttons[i];float x=float(b.x),w=float(b.w);
            if (ui.mode==i) box(x,140,w,45,13,0xff3f698a,0xff184868,0xb675eadf);
            else if (ui.hot==i && ui.enabled(Action(i))) box(x,140,w,45,13,0x902c466c);
            label(b.text,x,140,w,45,16,ui.mode==i?Aqua:Muted,true,1);
        }
        const auto& s=ui.state();
        const bool review=ui.phase==Review;
        int score=s.score,depth=s.lastDepth;
        bool playing=ui.phase==Resolve || ui.phase==Exchange || review;
        if(playing) {
            const Frame* shown=game_frame(ui.game,ui.round);
            if(shown) score=(ui.phase==Resolve && ui.ms>=RoundMs*.52f)
                           ?shown->scoreAfter:shown->scoreBefore;
            depth=ui.phase==Exchange?0:ui.round+1;
        }
        label(review?L"本轮开始前":L"当前得分",754,211,148,32,18,Muted,true);
        wchar_t text[80];swprintf_s(text,L"%d",score);
        label(text,749,236,306,82,61,White,true,0,L"Segoe UI");
        star(1031,240,16,Gold);star(1011,254,7,Gold);star(1042,265,5,White);
        label(L"目标  1,000",900,278,154,36,18,Gold,true,2);
        box(755,330,298,13,6.5f,0xff08132d,0,0x6083a0c9);
        float w=clamp(float(score)/GEM_TARGET)*296;
        if(w>0) box(756,331,w<11?11:w,11,5.5f,0xff94fff1,0xff18c5ba);
        line(904,380,904,449,0x537694c1,1);
        label(L"剩余步数",749,368,148,35,17,Muted,true,1);
        label(review?L"回放轮次":L"本步连消",911,368,148,35,17,Muted,true,1);
        swprintf_s(text,L"%d",s.left);
        label(text,749,399,148,55,38,s.left<=3?0xffff8ba8:Aqua,true,1,L"Segoe UI");
        if(review) swprintf_s(text,L"%d / %d",depth,s.lastDepth);
        else swprintf_s(text,L"%d",depth);
        label(text,911,399,148,55,38,Gold,true,1,L"Segoe UI");
        line(755,467,1053,467,0x507694c1,1);
        constexpr const wchar_t* labels[]={L"上一轮",L"下一轮",L"退出"};
        for (int i=Hint;i<=Replay;++i) {
            auto a=Action(i);float x=float(buttons[i].x);
            bool ok=ui.enabled(a),h=ui.hot==i && ok;
            DWORD c=ok?(h?Aqua:White):0xff889bbd;
            box(x,489,94,85,16,h?0xff345e7f:ok?0xff28416a:0xff172846,0,ok?0x8584abd2:0x4458789d);
            if(review && i!=Replay) {
                float dx=i==Hint?-7.f:7.f;
                line(x+47+dx,516,x+47-dx,506,c,2.5f);line(x+47+dx,516,x+47-dx,526,c,2.5f);
            } else icon(a,x+47,516,ok && i==Hint?Gold:c);
            label(review?labels[i-Hint]:buttons[i].text,x,535,94,32,16,c,true,1);
        }
        bool enabled=ui.enabled(Reset);
        box(753,605,302,65,19,0xff10636d);
        box(753,600,302,66,19,enabled?(ui.hot==Reset?0xffd2fffa:0xff98f8ea):0xff7995a9,
            enabled?0xff40d9cf:0xff678ba0,enabled?0xffbdfff7:0xff88a5ba,1.5f);
        icon(Reset,847,633,0xff09374c);
        label(ui.mode==Classic?L"新开一局":ui.mode==Arcade?L"重置扩展":L"重置演示",867,601,120,63,22,0xff0a324b,true,1);
    }
    void status() {
        wchar_t msg[140];
        const wchar_t* str=ui.message;
        DWORD color=White;
        if (ui.phase==Review || ui.phase==Resolve) {
            const Frame& f=*game_frame(ui.game,ui.round);
            swprintf_s(msg,L"%s第 %d 轮     %d 颗 × 10 × %d ＝ %d 分",ui.phase==Review?L"回放    ":L"",ui.round+1,f.count,ui.round+1,f.points);
            str=msg;color=Gold;
        } else if(ui.phase==Bounce) color=0xffffacbb;
        else if(ui.phase==Idle && ui.over()) str=L"按 U 撤销上一步，按 R 回看消除过程，按 N 开始新挑战";
        else if(ui.down.valid()) str=L"沿水平或竖直方向拖动，松开鼠标交换亮框内的宝石";
        else if(ui.hot==Help) str=L"游戏玩法与快捷键    F1";
        else if(ui.hot==Sound) str=ui.sound?L"关闭音效    M":L"开启音效    M";
        else if(ui.phase==Idle && ui.hot==Replay) str=game_frame_count(ui.game)?L"按 R 逐轮查看上一步的匹配与得分":L"完成一次有效交换后，可回放这一步";
        else if(ui.phase==Idle && ui.hot==Undo) str=game_can_undo(ui.game)?L"撤销上一步    U":L"当前还没有可以撤销的操作";
        else if(ui.phase==Idle && ui.hot==Hint) str=L"显示一组可行交换，不消耗步数    H";
        else if(ui.phase==Idle && ui.mode==Arcade) str=L"扩展模式：四连或 L/T 出炸弹，五连出彩虹；Shift+U 撤销全部";
        box(296,721,608,49,24,0xe4081533,0,0x9095c8ee);
        star(324,746,7,Aqua);star(876,746,7,Aqua);
        label(str,335,722,530,47,17,color,true,1);
    }
    void overlay() {
        if(ui.help) {
            SolidBrush shade(0xb6040b23);g.FillRectangle(&shade,0,0,W,H);
            panel(279,114,642,572);
            label(L"游戏玩法",318,143,480,55,31,White,true);
            label(L"×",842,140,52,52,34,Muted,false,1);
            label(L"20 步内拿到 1,000 分即可通关。",319,208,565,38,21,Gold,true);
            label(L"拖动或依次点击相邻宝石，横竖连成三颗或更多即可消除。",319,258,580,36,18,White);
            label(L"交叉处只算一次。每轮得分为消除颗数 × 10 × 轮次。",319,296,580,36,18,White);
            label(L"无效交换自动还原。切换模式或重开会清空本局。",319,334,580,36,18,White);
            label(L"扩展模式：四连或 L/T 形生成炸弹，五连生成彩虹。",319,362,580,30,17,Aqua);
            line(319,393,876,393,0x707bb7d8);
            const wchar_t* keys[]={L"方向键 / 空格",L"H / U / R",L"N / D / T / P",L"M / F1 / Esc"};
            const wchar_t* actions[]={L"移动光标、选中或交换。回放时用左右键翻轮。",L"提示、撤销（Shift+U 撤销全部）、回放",L"新挑战、连消演示、交叉演示；P 扩展模式",L"开关音效、查看玩法、取消或退出回放"};
            for(int i=0;i<4;++i) {
                label(keys[i],320,407.f+45*i,145,40,17,Aqua,true);
                label(actions[i],466,407.f+45*i,432,40,17,White);
            }
            label(L"点击任意位置返回",315,604,570,45,18,Muted,true,1);
        } else if (ui.phase==Idle && ui.over()) {
            box(121,119,578,578,27,0xa9040a21);
            panel(188,300,444,208);
            bool won=game_status(ui.game)==GEM_WON;
            label(won?L"挑战成功":L"步数用尽",192,323,436,65,37,won?Gold:White,true,1);
            wchar_t buf[75];swprintf_s(buf,L"最终得分    %d",ui.state().score);
            label(buf,190,388,440,44,23,Aqua,true,1);
            label(L"可以撤销、回放，或再来一局",190,443,440,38,17,Muted,false,1);
        }
    }
};
}
void render(Graphics& g,const Session& ui,const Art& art) {
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.SetInterpolationMode(InterpolationModeHighQualityBilinear);
    if(art.scene) {
        g.SetInterpolationMode(InterpolationModeBilinear);
        g.DrawImage(art.scene,0,0,W,H);
        g.SetInterpolationMode(InterpolationModeHighQualityBilinear);
    }
    View view{{g},ui,art};
    view.title();view.board();view.side();view.status();view.overlay();
}
}
