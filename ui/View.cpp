#include "Art.h"

namespace gem {
namespace {
struct View : Painter {
    const Session& ui;
    const Art& art;
    Layer layer;
    const Sprites* sprites;
    bool base() const {return layer==Layer::All || layer==Layer::Base;}
    bool hud() const {return layer==Layer::All || layer==Layer::Hud;}
    bool motion() const {return layer==Layer::All || layer==Layer::Motion;}
    void jewel(float cx,float cy,int kind,float k=1) {
        if (kind<1 || kind>5 || k<.035f) return;
        if(sprites && k==1 && sprites->tile[kind]) {
            auto save=g.Save();
            g.ResetTransform();
            int x=int(sprites->left+cx*sprites->zoom-sprites->size*.5f+.5f);
            int y=int(sprites->top+cy*sprites->zoom-sprites->size*.5f+.5f);
            g.SetInterpolationMode(InterpolationModeNearestNeighbor);
            g.DrawImage(sprites->tile[kind],x,y,sprites->size,sprites->size);
            g.Restore(save);
            return;
        }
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
        if(base()) {
        jewel(158,61,Blue,1.04f);
        star(130,38,7,Gold);star(185,70,5,White);
        label(L"宝石消消乐",205,30,330,67,42,0xcc020729,true);
        label(L"宝石消消乐",205,27,330,67,42,White,true);
        }
        if(!hud()) return;
        bool lesson=ui.tutorial() || ui.hot==Lesson;
        box(476,37,131,48,24,lesson?0xf327537a:0xd5122548,0,lesson?Aqua:0x827fbee4);
        label(L"教学演示",482,37,96,48,17,lesson?Aqua:White,true,1);
        line(575,59,580,64,Muted,2);line(580,64,585,59,Muted,2);
        box(866,37,94,48,24,ui.hot==Speed?0xed2d5689:0xd5102041,0,0x897fbee4);
        for(int i=0;i<2;++i) {
            float x=883.f+i*6;
            line(x,55,x+5,61,Aqua,2);line(x+5,61,x,67,Aqua,2);
        }
        label(speedTitle(ui.speed),898,37,52,47,18,White,true,1,L"Segoe UI");
        constexpr Action icons[]={Sound,Help};
        for(Action a:icons) {
            auto b=buttons[a];
            box(float(b.x),float(b.y),48,48,24,ui.hot==a?0xed2d5689:0xc9112244,0,0x897fbee4);
            icon(a,b.x+24.f,b.y+24.f,ui.hot==a?Aqua:White,ui.sound);
        }
    }
    void particles(float cx,float cy,float t) {
        if(t<=0 || t>=1) return;
        for(int i=0;i<6;++i) {
            float a=i*Pi*2/6+.21f,d=(i%2?39:52)*std::sqrt(t);
            star(cx+std::cos(a)*d,cy+std::sin(a)*d+13*t*t,(1-t)*(i%2?5:8),alpha(i%2?White:Gold,1-t*t));
        }
    }
    // 保留原色宝石，用轮廓和中心图形提示能力，缩放、交换与掉落共用同一坐标。
    void crystal(float x,float y,float k,int kind) {
        if(!kind || k<.06f) return;
        auto saved=g.Save();
        g.TranslateTransform(x,y);g.ScaleTransform(k,k);
        DWORD accent=kind==CR_PRISM?0xfff7b9ff:kind==CR_BLAST?0xffffc062:0xff84fcff;
        Pen glow(alpha(accent,.28f),6.f),ring(accent,1.8f);
        g.DrawEllipse(&glow,-36.f,-36.f,72.f,72.f);
        g.DrawEllipse(&ring,-36.f,-36.f,72.f,72.f);
        if(kind==CR_ROW || kind==CR_COL) {
            if(kind==CR_COL) g.RotateTransform(90);
            line(-30,0,30,0,0xde06294a,12);
            line(-30,0,30,0,Aqua,5);
            line(-29,0,29,0,White,2);
            for(float sign=-1;sign<=1;sign+=2) {
                for(float v=-1;v<=1;v+=2) {
                    line(sign*34,0,sign*24,v*9,0xff0b2a51,8);
                    line(sign*34,0,sign*24,v*9,White,4);
                }
            }
            star(0,0,12,White);
        } else if(kind==CR_BLAST) {
            dot(0,0,18,0xff591b34);
            dot(0,0,15,0xffff843d);
            dot(0,0,11,0xffffd94c);
            star(0,0,15,White);
            for(int i=0;i<8;++i) {
                float a=i*Pi/4,cs=std::cos(a),sn=std::sin(a);
                line(21*cs,21*sn,29*cs,29*sn,0xd0532037,7);
                line(21*cs,21*sn,29*cs,29*sn,0xffffed92,3.8f);
            }
        } else {
            static const DWORD spectrum[]={0xffff5869,0xffffac37,0xfff5e344,0xff46f388,0xff33dafa,0xff5483ff,0xffb868ff,0xffff65ce};
            dot(0,0,26,0xff1e143e);
            for(int i=0;i<8;++i) {
                Pen ray(spectrum[i],11.f);
                g.DrawArc(&ray,-18.f,-18.f,36.f,36.f,float(45*i-90),44.f);
            }
            star(0,0,14,White);
        }
        star(24,-26,7,White);star(-26,23,5,Gold);
        g.Restore(saved);
    }
    void flash(const Frame& f,float t) {
        if(!f.triggers || t<=0 || t>.51f) return;
        float u=t/.51f, fade=std::sin(Pi*u);
        for(int r=0;r<N;++r) for(int c=0;c<N;++c) {
            int kind=f.crystalBefore.cell[r][c];
            if(!kind || !f.marked.cell[r][c]) continue;
            float x=X+45.f+c*S,y=Y+45.f+r*S;
            if(kind==CR_ROW || kind==CR_COL) {
                float extent=560*ease(u*1.7f);
                float dx=kind==CR_ROW?extent:0,dy=kind==CR_COL?extent:0;
                line(x-dx,y-dy,x+dx,y+dy,alpha(Aqua,fade*.45f),15);
                line(x-dx,y-dy,x+dx,y+dy,alpha(White,fade),4);
            } else {
                float rad=20+ease(u)*(kind==CR_BLAST?112:168);
                Pen pulse(alpha(kind==CR_BLAST?Gold:0xffedabff,fade),4);
                g.DrawEllipse(&pulse,x-rad,y-rad,rad*2,rad*2);
                if(kind==CR_PRISM && f.triggers<=4) {
                    for(int i=0;i<N;++i) for(int j=0;j<N;++j)
                        if(f.marked.cell[i][j]) line(x,y,X+45.f+j*S,Y+45.f+i*S,alpha(0xffffc0ff,fade*.66f),2);
                }
            }
        }
    }
    void board() {
        if(base()) panel(120,118,580,580);
        bool swap=ui.phase==Exchange || ui.phase==Bounce, review=ui.phase==Review;
        bool resolving=ui.phase==Resolve;
        const Frame* f=(resolving||review)?game_frame(ui.game,ui.round):nullptr;
        float t=review?.17f:float(ui.ms)/RoundMs;
        Move suggest=ui.down.valid()?Move{ui.down,ui.dragTarget(ui.hover)}:ui.hint;
        const Frame* frame=swap && ui.phase==Exchange?game_frame(ui.game,0):f;
        const Grid& ice=frame?(swap || t<.52f?frame->iceBefore:frame->iceAfter):ui.state().ice;
        Pos center=ui.keyboard?ui.cursor:ui.hover;
        const Grid& crystals=swap?ui.originCrystals:f?(t<.52f?f->crystalBefore:f->crystalAfter):ui.state().crystal;
        Grid preview{};
        if(ui.phase==Idle && !ui.aiming && !ui.over() && layer!=Layer::Base && layer!=Layer::Motion) {
            Pos a=ui.down.valid()?ui.down:ui.selected;
            Pos b=ui.down.valid()?ui.dragTarget(ui.hover):center;
            if(gem_adjacent(a,b) && (ui.crystalAt(a) || ui.crystalAt(b)))
                game_preview(ui.game,a,b,&preview);
        }
        const Grid& grid=swap?ui.origin:f?(t<.52f?f->before:f->after):ui.state().board.cells;
        if(!motion() || layer==Layer::All) for (int r=0;r<N;++r) for(int c=0;c<N;++c) {
            Pos p{r,c};float x=float(X+c*S),y=float(Y+r*S);
            bool hilite=suggest.a==p || suggest.b==p || ui.selected==p || ui.down==p;
            bool hot=(ui.keyboard?ui.cursor==p:ui.hover==p) && ui.phase==Idle && !ui.over();
            bool marked=f && f->marked.cell[r][c] && t<.52f;
            bool frozen=ice.cell[r][c]!=0;
            bool aim=preview.cell[r][c] || (ui.aiming && center.valid() && (center.r==r || center.c==c));
            if(layer==Layer::Base) hilite=hot=marked=frozen=aim=false;
            if(!base() && !(hilite || hot || marked || frozen || aim)) continue;
            DWORD stroke=marked?Gold:hilite?Aqua:hot?0xffe6faff:0x486381b6;
            DWORD top=marked?0xff825632:hilite?0xff106471:hot?0xff365481:0xff233e6a;
            DWORD bot=marked?0xff482745:hilite?0xff124660:0xff102044;
            if(frozen) {top=0xff72cdf9;bot=0xff2457ab;stroke=0xffcafaff;}
            if(aim || marked) {top=0xffa46042;bot=0xff5e315f;stroke=Gold;}
            if(marked && f && f->born.cell[r][c]) {top=0xff83468f;bot=0xff463378;stroke=White;}
            if(hilite || hot) stroke=hot?White:Aqua;
            box(x+3,y+4,84,84,16,0x88020721);
            box(x+3,y+3,84,84,16,top,bot,stroke,(hilite||marked||aim||hot)?3.f:frozen?2:1);
            if(frozen) {
                line(x+11,y+30,x+28,y+10,0xa3e6ffff,3);
                line(x+58,y+80,x+77,y+59,0x90bcf8ff,3);
                star(x+70,y+17,9,White);
                star(x+17,y+70,6,White);
            }
        }
        // 把不动的宝石一次画入缓存，每帧只合成正在交换、消失或掉落的部分。
        bool cacheGems=ui.locked() && layer!=Layer::All && layer!=Layer::Base;
        if(!cacheGems && !motion()) return;
        auto clip=g.Save();
        g.SetClip(Rect(X-1,Y-1,N*S+2,N*S+2));
        for (int r=0;r<N;++r) for(int c=0;c<N;++c) {
            Pos p{r,c};
            float cx=X+S*c+45.f,cy=Y+S*r+45.f,k=1;
            bool trading=swap && (ui.moving.a==p || ui.moving.b==p);
            bool moving=trading || (f && (t<.52f?f->marked.cell[r][c]:f->distance.cell[r][c]));
            if(cacheGems && moving!=motion()) continue;
            if (trading) {
                Pos dest=ui.moving.a==p?ui.moving.b:ui.moving.a;
                float u=float(ui.ms)/SwapMs;
                if (u>1) u=2-u;
                u=ease(u);
                cx+=(dest.c-c)*S*u+(dest.r-r)*std::sin(Pi*u)*14;
                cy+=(dest.r-r)*S*u-(dest.c-c)*std::sin(Pi*u)*14;
            } else if (f && t>=.52f) {
                float u=clamp((t-.52f)/.40f);
                cy-=f->distance.cell[r][c]*S*(1-u*u*(2-u));
                if (u>=1 && f->distance.cell[r][c]) cy-=4*std::sin(Pi*(t-.92f)/.08f);
            } else if (f && f->marked.cell[r][c]) {
                k=(1+.12f*std::sin(Pi*clamp(t/.38f)))*(1-ease((t-.32f)/.19f));
            } else if (ui.phase==Idle && (ui.selected==p || ui.down==p)) {k=1.12f;cy-=3;}
            jewel(cx,cy,grid.cell[r][c],k);
            crystal(cx,cy,k,crystals.cell[r][c]);
        }
        if(!motion()) {g.Restore(clip);return;}
        if(resolving) flash(*f,t);
        if (resolving) for (int r=0;r<N;++r) for (int c=0;c<N;++c)
            if (f->marked.cell[r][c]) particles(X+45.f+c*S,Y+45.f+r*S,(t-.35f)/.46f);
        if(resolving && t>.29f && t<.94f) {
            float sx=0,sy=0, u=(t-.29f)/.65f;
            for(int r=0;r<N;++r) for(int c=0;c<N;++c)
                if(f->marked.cell[r][c]) {sx+=X+45.f+c*S;sy+=Y+45.f+r*S;}
            sx/=f->count;sy=sy/f->count-20*ease(u);
            wchar_t points[24];swprintf_s(points,L"+%d",f->points);
            float a=clamp((1-u)*4)*clamp(u*6);
            label(points,sx-75,sy-27,150,60,35,alpha(0xff09102f,a),true,1,L"Segoe UI");
            label(points,sx-75,sy-30,150,60,35,alpha(Gold,a),true,1,L"Segoe UI");
        }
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
        if(base()) panel(728,118,352,580);
        if(!hud()) return;
        tabs();
        stats();
        controls();
    }
    void tabs() {
        box(746,138,315,49,15,0xa305102b);
        for (int i=Classic;i<=Daily;++i) {
            const auto& b=buttons[i];float x=float(b.x),w=float(b.w);
            if (ui.mode==i) box(x,140,w,45,13,0xff3f698a,0xff184868,0xb675eadf);
            else if (ui.hot==i && ui.enabled(Action(i))) box(x,140,w,45,13,0x902c466c);
            label(b.text,x,140,w,45,16,ui.mode==i?Aqua:Muted,true,1);
        }
    }
    void stats() {
        const auto& s=ui.state();
        const bool review=ui.phase==Review;
        int score=s.score,depth=s.lastDepth,progress=s.progress,charge=s.charge;
        if(ui.phase==Resolve || ui.phase==Exchange || review) {
            const Frame* shown=game_frame(ui.game,ui.round);
            bool after=ui.phase==Resolve && ui.ms>=RoundMs*.52f;
            if(shown) {
                score=after?shown->scoreAfter:shown->scoreBefore;
                progress=after?shown->progressAfter:shown->progressBefore;
                charge=after?shown->chargeAfter:shown->chargeBefore;
            }
            depth=ui.phase==Exchange?0:ui.round+1;
        }
        bool travel=ui.mode==Journey, daily=ui.mode==Daily;
        wchar_t text[80];
        label(review?L"本轮开始前":L"当前得分",754,202,148,30,17,Muted,true);
        if(travel) swprintf_s(text,L"0%d  %s",ui.stage+1,stageTitle(ui.stage));
        else if(daily) swprintf_s(text,L"%02d 月 %02d 日",int(ui.day/100%100),int(ui.day%100));
        else if(ui.tutorial()) swprintf_s(text,L"%s",buttons[ui.mode].text);
        else swprintf_s(text,L"经典模式");
        label(text,899,201,155,33,17,Aqua,true,2);
        swprintf_s(text,L"%d",score);
        label(text,749,222,170,68,49,White,true,0,L"Segoe UI");
        float ratio=0;
        if(travel && ui.stage<2) {
            swprintf_s(text,L"%s  %d / %d",ui.stage?L"破冰":L"金星",progress,s.goal);
            ratio=float(progress)/s.goal;
        } else if(daily) {
            swprintf_s(text,L"今日最佳  %d",ui.best[4]);
            ratio=(15-s.left)/15.f;
        } else {
            swprintf_s(text,L"目标  %d",s.goal);ratio=float(score)/s.goal;
        }
        label(text,907,240,147,45,18,Gold,true,2);
        box(755,295,298,12,6,0xff08132d,0,0x6083a0c9);
        float w=clamp(ratio)*296;
        if(w>0) box(756,296,w<10?10:w,10,5,0xff94fff1,0xff18c5ba);
        line(904,332,904,392,0x537694c1,1);
        label(L"剩余步数",749,321,148,35,17,Muted,true,1);
        label(review?L"回放轮次":L"本步连消",911,321,148,35,17,Muted,true,1);
        swprintf_s(text,L"%d",s.left);
        label(text,749,349,148,55,38,s.left<=3?0xffff8ba8:Aqua,true,1,L"Segoe UI");
        if(review) swprintf_s(text,L"%d / %d",depth,s.lastDepth);
        else swprintf_s(text,L"%d",depth);
        label(text,911,349,148,55,38,Gold,true,1,L"Segoe UI");
        if(ui.power()) {
            bool ready=charge>=GEM_CHARGE && ui.enabled(Burst);
            box(753,421,302,48,13,ready?ui.hot==Burst?0xffffe4b1:0xffffce73:0xff122446,
                ready?0xffffa866:0xff11203b,ready?0xffffe5af:0x90709bc1);
            DWORD ink=ready?0xff4f2835:White;
            star(778,445,13,ready?ink:Gold);star(787,437,4,ready?ink:White);
            label(ui.aiming?L"取消瞄准":L"十字星爆",796,421,105,48,17,ink,true);
            if(ready) label(ui.aiming?L"Esc":L"释放  B",923,421,111,48,17,ink,true,2);
            else {
                box(884,442,84,7,3.5f,0xff354361);
                if(charge>0) box(884,442,5.f+79.f*charge/GEM_CHARGE,7,3.5f,Gold);
                swprintf_s(text,L"%d / 15",charge);
                label(text,968,421,74,48,16,Gold,true,2,L"Segoe UI");
            }
        } else {
            box(753,421,302,48,13,0x8c0b1939,0,0x497fbee4);
            star(779,445,12,Gold);star(787,437,4,White);
            if(ui.mode==Lab) label(L"交换水晶即可触发技能",803,421,249,48,17,Gold,true);
            else if(ui.tutorial()) label(ui.mode==Cascade?L"连消两轮  ·  30 + 60 分":L"交叉去重  ·  5 颗 50 分",803,421,249,48,17,Gold,true);
            else {
                label(L"个人最佳",800,421,125,48,17,Muted,true);
                swprintf_s(text,L"%d",ui.best[0]);
                label(text,899,420,135,48,22,Gold,true,2,L"Segoe UI");
            }
        }
    }
    void controls() {
        const bool review=ui.phase==Review, travel=ui.mode==Journey, daily=ui.mode==Daily;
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
        const wchar_t* action=ui.nextStage()?L"进入下关":travel?L"重新挑战":daily?L"重试今日":
                              ui.mode==Classic?L"新开一局":L"重置演示";
        label(action,867,601,120,63,22,0xff0a324b,true,1);
    }
    void status() {
        wchar_t msg[140];
        const wchar_t* str=ui.message;
        DWORD color=White;
        if (ui.phase==Review || ui.phase==Resolve) {
            const Frame& f=*game_frame(ui.game,ui.round);
            int born=0;
            for(int r=0;r<N;++r) for(int c=0;c<N;++c)
                if(f.born.cell[r][c]>born) born=f.born.cell[r][c];
            const wchar_t* fx=f.effects&POWER_ALL?L"双彩虹清屏":f.triggers>1?L"水晶连锁":
                              f.effects&POWER_BURST?L"十字星爆":f.effects&POWER_COLOR?L"同色清除":
                              f.effects&POWER_AREA?L"九宫爆破":f.effects&POWER_LINE?L"整线消除":
                              born==CR_PRISM?L"合成彩虹":born==CR_BLAST?L"合成爆破":born?L"合成直线":L"";
            swprintf_s(msg,L"%s%s  第 %d 轮    %d 颗 × 10 × %d ＝ %d 分%s",
                ui.phase==Review?L"回放  ":L"",fx,ui.round+1,f.count,ui.round+1,f.points,
                ui.phase==Review?L"":L"    空格跳过");
            str=msg;color=Gold;
        } else if(ui.phase==Bounce) color=0xffffacbb;
        else if(ui.phase==Idle && ui.over()) str=L"按 U 撤销一步，按 R 查看回放，或点击右侧按钮继续";
        else if(ui.aiming) {str=L"点选星爆中心，清除整行和整列，消耗 1 步。Esc 取消";color=Gold;}
        else if(ui.hot==Speed) str=L"切换动画速度    F    ·    播放中按空格可直接结算";
        else if(ui.hot==Lesson) str=L"按 C 体验水晶，D 看连消，T 看交叉消除";
        else if(ui.hot==Journey) str=L"星谷闯关    A    ·    收集金星、击碎冰层、挑战高分";
        else if(ui.hot==Daily) str=L"每日竞分    Y    ·    当日相同开局，15 步争取更高分";
        else if(ui.hot==Burst) str=ui.enabled(Burst)?L"按 B 瞄准，选择中心清除整行整列，消耗 1 步":L"每消除一颗宝石蓄能 1 点，集满 15 点可按 B 瞄准";
        else if(ui.focusedCrystal()) {
            const wchar_t* tip[]={L"",L"横向水晶    交换后清除落点所在的整行",L"纵向水晶    交换后清除落点所在的整列",
                L"爆破水晶    交换后清除落点周围的九宫格",L"彩虹水晶    交换清除对方同色，双彩虹互换清全盘"};
            str=tip[ui.focusedCrystal()];color=Gold;
        }
        else if(ui.down.valid()) str=L"沿水平或竖直方向拖动，松开鼠标交换亮框内的宝石";
        else if(ui.hot==Help) str=L"游戏玩法与快捷键    F1";
        else if(ui.hot==Sound) str=ui.sound?L"关闭音效    M":L"开启音效    M";
        else if(ui.phase==Idle && ui.hot==Replay) str=game_frame_count(ui.game)?L"按 R 逐轮查看上一步的匹配与得分":L"完成一次有效交换后，可回放这一步";
        else if(ui.phase==Idle && ui.hot==Undo) str=game_can_undo(ui.game)?L"撤销上一步    U":L"当前还没有可以撤销的操作";
        else if(ui.phase==Idle && ui.hot==Hint) str=L"显示一组可行交换，不消耗步数    H";
        box(296,721,608,49,24,0xe4081533,0,0x9095c8ee);
        star(324,746,7,Aqua);star(876,746,7,Aqua);
        label(str,335,722,530,47,17,color,true,1);
    }
    void medals(float cx,float cy,float size,int count) {
        for(int i=0;i<3;++i) {
            float x=cx+(i-1)*size;
            if(i<count) jewel(x,cy,Yellow,size/83);
            else {
                PointF points[10];
                for(int j=0;j<10;++j) {
                    float a=j*Pi/5-Pi/2,r=(j%2?.195f:.39f)*size;
                    points[j]={x+std::cos(a)*r,cy+std::sin(a)*r};
                }
                SolidBrush brush(0xff0b1c3b);g.FillPolygon(&brush,points,10);
                Pen border(0xff6681aa,1.2f);g.DrawPolygon(&border,points,10);
            }
        }
    }
    void overlay() {
        if(ui.menu!=NoMenu) {
            bool lesson=ui.menu==Lessons;
            SolidBrush shade(0xaf020922);g.FillRectangle(&shade,0,0,W,H);
            panel(299,140,602,512);
            label(lesson?L"教学演示":L"星谷闯关",340,160,392,55,32,White,true);
            label(lesson?L"点击查看示例，切换回来可继续原局":L"三关任选，星级只记录成绩。切换时保留未完成的棋局",342,207,530,28,16,Muted);
            label(L"×",822,163,44,44,34,Muted,false,1);
            const wchar_t* details[]={L"14 步收集 12 颗金星",L"17 步击碎 8 块冰层",L"18 步获得 1,550 分"};
            const wchar_t* lessons[]={L"连续消除",L"交叉去重",L"水晶练习"};
            const wchar_t* notes[]={L"按 D 体验分数翻倍的两轮连消",L"按 T 查看 T 形交点如何计分",L"按 C 直接体验四种特殊水晶"};
            const int kinds[]={Yellow,Blue,Purple,Blue,Purple,Green};
            for(int i=0;i<3;++i) {
                float y=250.f+100*i;
                bool hot=ui.option==i;
                box(337,y,526,86,17,hot?0xff225775:0xff233f65,0,
                    hot?Aqua:0x997cade6,hot?2.f:1.f);
                jewel(383,y+44,kinds[i+3*lesson],.80f);
                wchar_t line1[64];
                if(lesson) swprintf_s(line1,L"%s",lessons[i]);
                else swprintf_s(line1,L"0%d   %s",i+1,stageTitle(i));
                label(line1,433,y+9,250,36,21,White,true);
                if(!lesson) medals(638,y+27,22,ui.stars[i]);
                label(lesson?notes[i]:details[i],433,y+43,310,33,16,Muted);
                const wchar_t* badge=lesson?i==0?L"D":i==1?L"T":L"C":
                    ui.inProgress(i+1)?L"继续":ui.stars[i]?L"重玩":L"开始";
                label(badge,716,y+9,122,ui.best[i+1]&&!lesson?36.f:68.f,18,Aqua,true,2);
                if(ui.best[i+1] && !lesson) {
                    swprintf_s(line1,L"最佳 %d",ui.best[i+1]);
                    label(line1,715,y+44,123,28,15,Gold,true,2);
                }
            }
            const wchar_t* goals[]={L"8 步内通关得二星，5 步内得三星",L"9 步内通关得二星，5 步内得三星",
                                    L"13 步内通关得二星，9 步内得三星"};
            const wchar_t* tips=ui.option>=0?goals[ui.option]:L"四连生成直线水晶，五连生成彩虹水晶";
            label(lesson?L"按数字键选择，Esc 返回棋盘":tips,325,550,550,46,17,Gold,true,1);
            label(L"按 Esc 或点击面板外返回",325,596,550,32,16,Muted,false,1);
        } else if(ui.help) {
            SolidBrush shade(0xb6040b23);g.FillRectangle(&shade,0,0,W,H);
            panel(252,72,696,656);
            label(L"游戏玩法",294,97,440,54,31,White,true);
            label(L"×",859,100,52,52,34,Muted,false,1);
            label(L"相邻交换，横竖三连消除。交换水晶可直接释放技能。",295,154,618,38,20,Gold,true);
            const wchar_t* info[]={L"四连合成直线水晶，交换后清除落点所在的整行或整列。",
                L"2×2 同色方块、L 形或 T 形合成爆破水晶，交换后清除九宫格。",
                L"五连及以上合成彩虹水晶，交换清除对方同色。双彩虹清全盘。",
                L"水晶可连锁触发。闯关和每日模式蓄满 15 点后，按 B 释放星爆。"};
            for(int i=0;i<4;++i) {
                float y=216.f+42*i;
                if(i<3) {jewel(314,y,Blue,.45f);crystal(314,y,.46f,i==0?CR_ROW:i==1?CR_BLAST:CR_PRISM);}
                else star(314,y,13,Gold);
                label(info[i],344,y-19,586,38,16,White);
            }
            line(296,374,902,374,0x707bb7d8);
            const wchar_t* keys[]={L"方向键 / 空格",L"F / 空格",L"H / U / R",L"N / A / Y",L"D / T / C",L"M / F1 / Esc"};
            const wchar_t* actions[]={L"移动光标、选中或交换。回放时用左右键翻轮",L"切换倍速、跳过动画。点击棋盘也能跳过",
                L"提示、撤销、逐轮回放最近一次操作",L"新开经典挑战、选择关卡、进入每日竞分",
                L"连消演示、交叉演示、水晶练习",L"开关音效、查看玩法、取消或退出回放"};
            for(int i=0;i<6;++i) {
                label(keys[i],296,388.f+42*i,156,40,17,Aqua,true);
                label(actions[i],454,388.f+42*i,454,40,17,White);
            }
            label(L"点击任意位置返回",315,657,570,45,18,Muted,true,1);
        } else if (ui.phase==Idle && ui.over()) {
            box(121,119,578,578,27,0xa9040a21);
            int rating=game_rating(ui.game);
            if(rating) {
                panel(188,263,444,256);
                medals(410,304,55,rating);
            } else panel(188,300,444,208);
            bool won=game_status(ui.game)==GEM_WON;
            label(ui.mode==Daily?L"今日挑战完成":rating==3?L"三星通关":won?L"挑战成功":L"步数用尽",192,323,436,65,37,won?Gold:White,true,1);
            wchar_t buf[75];swprintf_s(buf,L"最终得分    %d",ui.state().score);
            label(buf,190,388,440,44,23,Aqua,true,1);
            if(ui.nextStage()) swprintf_s(buf,L"点击右下方按钮，前往「%s」",stageTitle(ui.stage+1));
            else if(ui.mode==Daily) swprintf_s(buf,L"今日最佳  %d   ·   可重试相同开局",ui.best[4]);
            else if(ui.mode==Journey && won) swprintf_s(buf,ui.stars[0] && ui.stars[1] && ui.stars[2]?
                L"星谷三关全部通关，恭喜登顶！":L"已登上极光之巅，按 A 选择其他关卡");
            else if(ui.newBest) swprintf_s(buf,L"刷新个人最佳！可撤销、回放或再来一局");
            else swprintf_s(buf,L"可以撤销、回放，或再来一局");
            label(buf,190,443,440,38,17,Muted,false,1);
        }
    }
};
}
void render(Graphics& g,const Session& ui,const Art& art,Layer layer,const Sprites* sprites) {
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.SetInterpolationMode(InterpolationModeHighQualityBilinear);
    if(art.scene && (layer==Layer::All || layer==Layer::Base)) {
        g.SetInterpolationMode(InterpolationModeBilinear);
        g.DrawImage(art.scene,0,0,W,H);
        g.SetInterpolationMode(InterpolationModeHighQualityBilinear);
    }
    View view{{g},ui,art,layer,sprites};
    if(view.base() || view.hud()) {view.title();view.side();}
    else if(layer==Layer::Stats) view.stats();
    if(layer==Layer::Motion) g.SetInterpolationMode(InterpolationModeBilinear);
    view.board();
    if(view.hud() || layer==Layer::Stats) view.status();
    if(view.motion()) view.overlay();
}
}
