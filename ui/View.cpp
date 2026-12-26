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
        float r=S*.5f*k;
        g.DrawImage(art.jewels[kind],RectF(cx-r,cy-r,2*r,2*r));
    }
    void panel(float x,float y,float w,float h) {
        box(x-4,y+7,w+8,h+2,31,0x61030823);
        box(x,y,w,h,28,0xfc305ba4,0xfd1c316b,0xf1d9faff,2.3f);
        box(x+5,y+5,w-10,h-10,24,0x08081639,0,0x2caaceff);
        line(x+33,y+1,x+w-33,y+1,0x71ccf8ff,1);
    }
    void backButton() {
        bool hot=ui.hot==Home;
        box(120,37,122,48,24,hot?0xff397cdc:0xe523539e,0,0xcdffffff,1.5f);
        DWORD c=hot?Aqua:White;
        line(148,61,166,61,c,2.6f);
        line(148,61,155,54,c,2.6f);line(148,61,155,68,c,2.6f);
        label(L"首页",170,37,61,47,18,c,true,1);
    }
    // 只在背景缓存失效时生成文字、卡面弧线和光束。
    void logo() {
        bool levels=ui.levels();
        const wchar_t* name=levels?L"星谷闯关":L"宝石消消乐";
        FontFamily ff(L"Microsoft YaHei UI");
        StringFormat fmt;
        fmt.SetAlignment(StringAlignmentCenter);fmt.SetLineAlignment(StringAlignmentCenter);
        GraphicsPath letters;
        letters.AddString(name,-1,&ff,FontStyleBold,78.f,RectF(200,54,800,117),&fmt);
        if(letters.GetPointCount()) {
            auto outline=[&](DWORD c,float w) {
                Pen p(c,w);p.SetLineJoin(LineJoinRound);g.DrawPath(&p,&letters);
            };
            auto saved=g.Save();g.TranslateTransform(0.f,7.f);
            outline(0x52314cae,18);outline(0xff2456ab,12);
            SolidBrush shade(0xff155baf);g.FillPath(&shade,&letters);
            g.Restore(saved);
            outline(0xffe7ffff,14);outline(0xff1650aa,10);
            LinearGradientBrush fill(PointF(0,68),PointF(0,158),Color(0xffffffff),Color(0xffffc033));
            Color colors[]={Color(0xffffffff),Color(0xffffffda),Color(0xffffde67),Color(0xffffb734)};
            float stops[]={0,.42f,.57f,1};fill.SetInterpolationColors(colors,stops,4);
            g.FillPath(&fill,&letters);
        } else label(name,200,54,800,117,78,White,true,1);
        float half=levels?149.f:97.f;
        box(600-half,173,2*half,40,20,0xd02363b7,0xab265baa,0x98dbffff);
        for(int i=-1;i<=1;i+=2) {
            line(600+(half+10)*i,193,600+(half+72)*i,193,0xdddeffff,1.6f);
            star(600+(half+78)*i,193,6,White);
        }
        label(levels?L"挑战成功，解锁下一关":L"选择游戏模式",270,172,660,41,18,White,true,1);
    }
    float turn() const {return ui.effects?ui.cycle*2*Pi:0;}
    void glint(float x,float y,float size,float wave,DWORD color=0xffffffff) {
        float power=.5f+.5f*std::sin(wave);
        float r=size*(.24f+.76f*power);
        if(r<1.5f) return;
        dot(x,y,r*.78f,alpha(color,power*.2f));
        star(x,y,r,alpha(color,.32f+.68f*power));
        dot(x,y,1.35f,White);
    }
    // 风层画在标题和棋盘后面。所有位移都是六秒的整周期，跨帧只改变坐标。
    void cloud(float cx,float y,float size,float opacity) {
        auto save=g.Save();g.TranslateTransform(cx,y);g.ScaleTransform(size,size);
        GraphicsPath edge;
        edge.AddBezier(-166,3,-128,0,-120,-24,-83,-14);
        edge.AddBezier(-83,-14,-60,-34,-40,-28,-30,-26);
        edge.AddBezier(-30,-26,2,-71,54,-59,75,-21);
        edge.AddBezier(75,-21,118,-34,118,-4,180,0);
        LinearGradientBrush b(PointF(0,-58),PointF(0,11),Color(alpha(0xfffff8e7,opacity)),Color(0x02fffaff));
        g.FillPath(&b,&edge);
        Pen edgeLight(alpha(White,opacity*.53f),1.45f);
        g.DrawPath(&edgeLight,&edge);
        g.Restore(save);
    }
    void butterfly(float x,float y,float k,float a,float heading,DWORD color) {
        auto save=g.Save();g.TranslateTransform(x,y);g.RotateTransform(heading);
        float flap=.20f+.8f*std::abs(std::sin(a));
        g.ScaleTransform(k,k);
        for(int s=-1;s<=1;s+=2) {
            auto side=g.Save();g.ScaleTransform(s*flap,1.f);
            GraphicsPath wing;
            wing.AddBezier(0,1,4,-9,24,-20,23,-9);
            wing.AddBezier(23,-9,22,-4,19,0,12,2);
            wing.AddBezier(12,2,24,13,6,21,0,1);
            LinearGradientBrush paint(PointF(2,3),PointF(21,-8),Color(color),Color(0xfffffbe5));
            Pen rim(0xe3ffffff,1.2f);g.FillPath(&paint,&wing);g.DrawPath(&rim,&wing);
            dot(16,-6,2.4f,White);dot(10,7,1.6f,White);
            g.Restore(side);
        }
        line(0,-4,0,6,0xff6c3775,2);dot(0,-4,1.6f,Gold);g.Restore(save);
    }
    void weather() {
        auto save=g.Save();g.SetClip(Rect(0,0,W,H));
        const float p=turn();
        bool board=ui.playing() && !ui.celebrating();
        // 沿两道起伏的曲线叠加半透明光帘，底部明亮、顶部逐层淡出。
        if(ui.night) for(int j=0;j<2;++j) {
            PointF edge[69],strip[138];
            DWORD color=j?0xff997bff:0xff45fddb;
            for(int i=0;i<69;++i) {
                float x=i*20.f-60,offset=.007f*x+p*(j?-1:1)+j*2.8f;
                float y=100+40*j+38*std::sin(offset)+15*std::cos(offset*2.f+.004f*x-p);
                edge[i]={x,y};
            }
            for(int k=0;k<9;++k) {
                float h=7.f+1.65f*k*k;
                for(int i=0;i<69;++i) {
                    float x=edge[i].X,y=edge[i].Y;
                    float len=h*(.82f+.18f*std::sin(.025f*x+p*2));
                    strip[i]={x,y+k*.4f};
                    strip[137-i]={x-.31f*len,y-len};
                }
                SolidBrush band(alpha(color,(j?.074f:.107f)*(1-.1f*k)));
                g.FillPolygon(&band,strip,138);
            }
            for(int i=1;i<68;++i) {
                float x=edge[i].X,y=edge[i].Y;
                float h=19+49*std::abs(std::sin(i*.11f+p));
                line(x,y,x-h*.28f,y-h,alpha(color,.053f+.047f*std::sin(i*3.f+2*p)),4);
            }
        }
        if(!ui.night) {
            // 两层云团前后错开，云底淡出。循环时新一簇从屏幕之外接入。
            for(int row=0;row<2;++row) for(int i=-1;i<=5;++i) {
                float x=(i+ui.cycle)*(row?445:335)-160;
                if(x < -225 || x > 1425) continue;
                float h=28*std::sin(.009f*x+p+row);
                cloud(x,84.f+row*110+h,(row?1.13f:.72f)+h*.006f,row?.57f:.36f);
            }
            for(int i=0;i<4;++i) {
                float x=240+215*i+98*std::sin(p+i*.32f);
                PointF ray[]={{x,-1},{x+34,-1},{x-110,360},{x-254,360}};
                LinearGradientBrush beam(PointF(0,-2),PointF(0,361),Color(0x2cfffbd6),Color(0x00ffe37a));
                g.FillPolygon(&beam,ray,4);
            }
            // 远处掠过的飞鸟，左右翼沿同一条背线拍动。
            for(int i=0;i<5;++i) {
                float x=1550*ui.cycle-85-39*i,y=135+31*std::sin(p+.65f*i)+12*(i%2);
                float span=10.f-i*.71f,wing=span*(.22f+.48f*std::sin(9*p+1.6f*i));
                Pen bird(0xd5ffffff,2.2f);
                for(int s=-1;s<=1;s+=2)
                    g.DrawBezier(&bird,x,y,x+span*.15f*s,y-4,x+span*.51f*s,y-wing-2,x+span*s,y-wing);
            }
        }
        for(int side=-1;side<=1;side+=2) {
            for(int i=0;i<(board?10:19);++i) {
                float t=std::fmod(ui.cycle+(i*13%23)/23.f+side*.16f+1,1.f);
                float y=795-685*t;
                float x=600+side*(544.f-((i*53)%97)+46*std::sin(i*1.36f+p*2));
                float a=std::sin(Pi*t);
                DWORD col=i%2?0xffffe477:0xff93ffff;
                dot(x,y,(9+i%7)*a,alpha(col,a*.26f));
                dot(x,y,(3+i%4)*a,alpha(White,a*.83f));
                if(!(i%3)) glint(x,y,14*a,p*3+i);
            }
            if(!ui.night) {
                float t=p+side*1.3f;
                float bx=600+side*(535+34*std::sin(t*2)+12*std::cos(t*5));
                float by=400+181*std::cos(t)+41*std::sin(3*t);
                butterfly(bx,by,1.17f,p*11+side,-side*24+23*std::cos(2*t),side<0?0xffe748a9:0xff7a42ff);
            }
        }
        if(!board && !ui.celebrating()) {
            // 飘过下方花丛的光点。画在按钮后面，保持文字轮廓清晰。
            for(int i=0;i<16;++i) {
                float t=std::fmod(ui.cycle+i*.119f,1.f);
                float bx=120+960*t,by=763+22*std::sin(t*18+i)-66*std::sin(t*Pi);
                glint(bx,by,(9+i%4*3)*std::sin(t*Pi),3*p+i,0xfffffde1);
            }
        }
        if(ui.celebrating()) festival();
        g.Restore(save);
    }
    void sky() {
        float p=turn();
        for(int i=0;i<31;++i) {
            float x=76.f+(i*163)%1056,y=27.f+(i*137)%195;
            if((x>330 && x<870) || (y<100 && (x>820 || x<275))) continue;
            glint(x,y,4.f+(i%4)*1.9f,3*p+i*1.8f);
        }
        for(int side=-1;side<=1;side+=2) {
            float x=600+((ui.levels()?198.f:241.f)+9*std::cos(p*2))*side,y=110+std::sin(p*2+side)*15;
            auto save=g.Save();
            g.TranslateTransform(x,y);g.RotateTransform(side*13+18*std::sin(p*2));
            jewel(0,0,side<0?Blue:Yellow,.83f);
            g.Restore(save);
            glint(x+side*35,y-22,14,p*3+side);
            glint(x+side*32,y+25,7,p*3-side,Gold);
            // 花瓣成簇飘落，离开循环边界时淡出。
            for(int i=0;i<10;++i) {
                float u=std::fmod(ui.effects?ui.cycle+i*.137f+side*.029f+1.f:1.0f+i*.137f,1.f);
                float a=std::sin(u*Pi);
                float cx=600+side*(501.f+(i*37)%85+19*std::sin(p*2+i));
                float cy=120+u*665;
                if(i%3) {
                    auto before=g.Save();g.TranslateTransform(cx,cy);
                    g.RotateTransform(360*u+i*27.f);
                    SolidBrush petal(alpha(i%2?0xffffb2d7:0xfffffff0,a*.94f));
                    float w=7.f+(i%4)*1.8f;
                    g.FillEllipse(&petal,-w,-4.f,w*2,8.f);
                    g.Restore(before);
                } else glint(cx,cy,10*a,3*p+i);
            }
        }
        // 两条错开的流星轨迹避开标题和控件。
        if(ui.effects) for(int i=0;i<2;++i) {
            float u=std::fmod(ui.cycle*2+i*.48f,1.f)*2.4f;
            if(u>=1) continue;
            float x=(i?1110.f:381.f)-220*u,y=96+108*u;
            float f=std::sin(u*Pi);
            for(int j=0;j<9;++j)
                line(x+j*7,y-j*3.45f,x+(j+1)*7,y-(j+1)*3.45f,alpha(0xffffffff,f*(9-j)/10),2.7f-.21f*j);
            dot(x,y,12*f,alpha(0xffffc65e,f*.55f));
            star(x,y,16*f,White);
        }
    }
    void emblem(float cx,float cy,int design,DWORD tint) {
        float p=turn(),u=p*2+design*1.67f;
        auto state=g.Save();
        g.TranslateTransform(cx,cy);
        Pen orbit(0x91ffffff,1.4f),ring(0x65ffffff,1.4f);
        g.DrawEllipse(&ring,-61.f,-61.f,122.f,122.f);
        for(int i=0;i<3;++i) {
            float a=(i*2*Pi/3)+p+design;
            g.DrawArc(&orbit,-67.f,-67.f,134.f,134.f,a*180/Pi,70);
            dot(67*std::cos(a),67*std::sin(a),3,White);
        }
        float offset=ui.effects?15*std::sin(u):0;
        g.TranslateTransform(0,offset);
        if(design==0 || design==3 || design==5) {
            float spread=54+10*std::cos(u);
            jewel(-spread,12-offset*1.6f,design==0?Green:design==3?Yellow:Blue,.94f);
            jewel(spread,12-offset*1.6f,design==0?Red:design==3?Yellow:Green,.94f);
            g.RotateTransform(13.f*std::sin(u));
            jewel(0,-7,design==0?Blue:design==3?Yellow:Purple,1.53f);
        } else if(design==1) {
            for(int i=0;i<2;++i) {
                auto save=g.Save();g.RotateTransform((i?24.f:-24.f)+9.f*std::sin(p));
                g.DrawEllipse(&orbit,-82.f,-19.f,164.f,38.f);
                float a=u+i*Pi;
                star(std::cos(a)*82,std::sin(a)*19,9,White);
                g.Restore(save);
            }
            g.RotateTransform(19.f*std::sin(p*2));
            jewel(0,-1,Yellow,1.54f);
        } else if(design==2) {
            dot(0,2,47,0xff6342b1);
            dot(0,-2,44,0xfff8eaff);
            Pen frame(0xffffffff,3.f);g.DrawEllipse(&frame,-45.f,-47.f,90.f,90.f);
            for(int h=0;h<12;++h) {
                float t=h*Pi/6;
                line(std::cos(t)*35,std::sin(t)*35-2,std::cos(t)*39,std::sin(t)*39-2,0xff724ab6,h%3?1.9f:3.4f);
            }
            line(0,-2,-16,-14,0xff5336aa,5);
            line(0,-2,28*std::sin(2*p),-2-28*std::cos(2*p),0xffa139c9,4);
            dot(0,-2,5,0xffff992b);
            jewel(37,25-offset*.55f,Purple,.99f);
        } else {
            auto save=g.Save();
            g.RotateTransform(ui.effects?60.f*ui.cycle:0.f);
            for(int i=0;i<6;++i) {
                g.RotateTransform(60.f);
                line(0,0,0,-65,White,4);
                line(-10,-57,0,-47,White,3);line(10,-57,0,-47,White,3);
            }
            g.Restore(save);
            jewel(0,0,Blue,1.25f);
        }
        glint(-16,-34,14,p*3+design);
        glint(62,-35,10,p*2);glint(-73,18,8,p*2+1.7f,tint);
        g.Restore(state);
    }
    void cardArt(int i) {
        const Button& card=portals[i];
        float cx=card.x+150.f,y=float(card.y);
        bool active=ui.hot==i || (ui.keyboard && ui.focusCard==i);
        if(ui.levels() && !ui.open(i)) return;
        auto save=g.Save();
        g.SetInterpolationMode(InterpolationModeBilinear);
        emblem(cx,y+82-(active?3.f:0),ui.levels()?i+3:i,0xfffff1af);
        if(ui.effects) {
            for(int j=0;j<6;++j) {
                float t=std::fmod(ui.cycle*2+j*.173f+i*.31f,1.f);
                float x=cx+(j%2?-1:1)*(85.f+j*6+7*std::sin(t*2*Pi));
                glint(x,y+144-t*124,(5+j%3*3)*std::sin(t*Pi),turn()*3+j);
            }
            float v=std::fmod(ui.cycle*2+.85f-i*.21f,1.f)*2.8f;
            if(v<1) {
                float by=y+298-(active?3.f:0.f);
                float x=cx-109+218*v;
                SolidBrush shine(alpha(White,.44f*std::sin(v*Pi)));
                PointF reflection[]={{x+3,by+4},{x+22,by+4},{x-2,by+46},{x-21,by+46}};
                g.FillPolygon(&shine,reflection,4);
                glint(x,by+4,9,Pi*v);
            }
        }
        g.Restore(save);
    }
    void boardLight() {
        if(!ui.ambient()) return;
        auto save=g.Save();g.SetClip(Rect(X,Y,N*S,N*S));
        float p=turn();
        for(int r=0;r<N;++r) for(int c=0;c<N;++c) {
            int id=r*N+c;
            float x=X+S/2.f+c*S,y=Y+S/2.f+r*S;
            bool power=ui.state().crystal.cell[r][c]!=0;
            float u=std::fmod(ui.cycle*2+((id*23)%37)/37.f,1.f);
            if(u<.14f || power) {
                float a=power?(.55f+.45f*std::cos(p*3+id)):std::sin(u/.14f*Pi);
                glint(x-S*.13f,y-S*.19f,11*a,p*3+id,White);
            }
            if(power) {
                float phase=p*2+id;
                star(x+S*.40f*std::cos(phase),y+S*.40f*std::sin(phase),6,White);
            }
            Pos at{r,c};
            if(ui.selected==at || ui.hint.a==at || ui.hint.b==at) {
                float a=.5f+.5f*std::sin(p*3);
                box(x-S*.44f,y-S*.44f,S*.88f,S*.88f,14,0x00ffffff,0,alpha(White,.27f+.63f*a),2.4f);
                glint(x+S*.34f,y-S*.34f,6+5*a,p*3);
            }
        }
        g.Restore(save);
    }

    void padlock(float x,float y,float size,bool opened) {
        auto state=g.Save();g.TranslateTransform(x,y);g.ScaleTransform(size,size);
        Pen shackle(0xff294c88,9.f),gloss(0xffd9f7ff,5.f);
        Pen* layers[]={&shackle,&gloss};
        for(Pen* pen:layers) {
            float dx=opened?32.f:0.f;
            g.DrawArc(pen,dx-16,-30.f,32.f,32.f,180.f,180.f);
            g.DrawLine(pen,dx-16,-14.f,dx-16,0.f);
            g.DrawLine(pen,dx+16,-14.f,dx+16,opened?-10.f:0.f);
        }
        box(-27,-6,54,41,10,0xff254781);
        box(-27,-9,54,41,10,0xffffee87,0xffffa213,White,2);
        dot(0,6,6,0xff764025);line(0,7,0,18,0xff764025,6);
        g.Restore(state);
    }
    void portal(int i) {
        bool levels=ui.levels();
        bool active=ui.hot==i || (ui.keyboard && ui.focusCard==i);
        const Button& rect=portals[i];
        float x=float(rect.x),y=float(rect.y),w=float(rect.w),h=float(rect.h),cx=x+w/2;
        int palette=levels && i<2?1-i:i;
        const DWORD high[]={0xff28cdea,0xffffbb36,0xffb98bff};
        const DWORD low[]={0xff036ee1,0xffed5722,0xff8348de};
        const DWORD top[]={0xff3ccaee,0xffffb850,0xffad89fb};
        const DWORD mist[]={0xffcdfaff,0xffffefc3,0xfff6dfff};
        const DWORD ink[]={0xff0b538d,0xff963a1d,0xff582c99};
        const DWORD paper[]={0xffe6f9ff,0xfffff5e0,0xfff9edff};
        DWORD tint=ink[palette];
        if(base()) {
            box(x-2,y+10,w+4,h,30,0x55203178);
            box(x,y+4,w,h,28,low[palette]);
            box(x,y,w,h,28,0xffffffff,paper[palette],White,3.5f);
            // 上半部的光束截在圆弧内，静态渐变和文字每个尺寸只绘制一次。
            auto save=g.Save();
            GraphicsPath window;
            window.AddArc(x+3,y+3,52.f,52.f,180.f,90.f);
            window.AddArc(x+w-55,y+3,52.f,52.f,270.f,90.f);
            window.AddLine(x+w-3,y+29,x+w-3,y+126);
            window.AddBezier(x+w-3,y+126,x+w*.75f,y+169,x+w*.25f,y+169,x+3,y+126);
            window.CloseFigure();
            g.SetClip(&window);
            LinearGradientBrush surface(PointF(x,y),PointF(x,y+165),Color(top[palette]),Color(mist[palette]));
            g.FillRectangle(&surface,x,y,w,166.f);
            SolidBrush rays(0x26ffffff);
            for(int k=0;k<22;++k) {
                float a=k*2*Pi/22.f;
                PointF pts[]={{cx,y+84},{cx+202*std::cos(a),y+84+202*std::sin(a)},
                    {cx+202*std::cos(a+.113f),y+84+202*std::sin(a+.113f)}};
                g.FillPolygon(&rays,pts,3);
            }
            g.Restore(save);
            Pen border(White,2);g.DrawPath(&border,&window);
            wchar_t key[8];swprintf_s(key,L"%d",i+1);
            box(x+17,y+17,32,32,16,0xecffffff,0,0xb9ffffff);
            label(key,x+17,y+16,32,32,17,tint,true,1,L"Segoe UI");
            label(levels?stageTitle(i):rect.text,x,y+158,w,49,30,tint,true,1);
            const wchar_t* intro[]={L"20 步内获得 1,000 分",L"收集金星、破冰、冲分",L"每天一副新棋盘，限 15 步"};
            const wchar_t* goal[]={L"10 步内收集 22 颗金星",L"11 步内击碎 14 块冰层",L"14 步内获得 2,600 分"};
            label(levels?goal[i]:intro[i],x+5,y+209,w-10,36,18,0xff304874,false,1);
        }
        if(!hud()) return;
        if(levels && !ui.open(i)) {
            box(x+2,y+2,w-4,h-4,26,0x55afbdd7,0x22c8d1e5,active?White:0x66768aa7,2);
            dot(cx,y+82,58,0x33ffffff);
            dot(cx,y+82,50,0x66073883);
            padlock(cx,y+79,1.06f,false);
            wchar_t lockText[48];swprintf_s(lockText,L"先通过「%s」",stageTitle(i-1));
            label(lockText,x,y+248,w,38,18,0xff354f78,true,1);
            box(x+27,y+303,w-54,51,20,0xff51678a);
            box(x+27,y+298,w-54,51,20,0xff829abc,0xff536d9a,White,1.6f);
            label(L"尚未解锁",x,y+298,w,50,20,White,true,1);
            return;
        }
        if(active) {
            box(x-3,y-3,w+6,h+6,31,0x07ffffff,0,White,5);
            star(x+w-30,y+32,12,White);star(x+w-45,y+23,6,White);
        }
        wchar_t detail[96]{};
        int slot=levels?i+1:i==0?0:4;
        bool resume=(levels || i!=1) && ui.inProgress(slot);
        if(resume) {
            const State& game=*game_state(ui.slots[slot]);
            swprintf_s(detail,L"已得 %d 分   ·   剩余 %d 步",game.score,game.left);
        } else if(levels && active) {
            const int two[]={8,9,13},three[]={5,5,9};
            swprintf_s(detail,L"二星 ≤ %d 步    三星 ≤ %d 步",two[i],three[i]);
        } else if(levels) {
            if(ui.best[slot]) {
                medals(cx-62,y+267,27,ui.stars[i]);
                swprintf_s(detail,L"最佳 %d 分",ui.best[slot]);
                label(detail,cx-15,y+249,142,36,16,tint,true,1);
                detail[0]=0;
            } else medals(cx,y+267,31,ui.stars[i]);
        } else if(i==1) {
            int wins=ui.completed();
            swprintf_s(detail,L"已通关   %d / 3",wins);
        } else {
            swprintf_s(detail,i==0?L"个人最佳   %d 分":L"今日最佳   %d 分",ui.best[slot]);
        }
        if(detail[0]) label(detail,x+3,y+248,w-6,38,17,tint,true,1);
        float by=y+298-(active?3.f:0.f);
        box(x+27,by+5,w-54,51,20,tint);
        box(x+27,by,w-54,51,20,high[palette],low[palette],White,1.6f);
        box(x+37,by+3,w-74,16,8,active?0x51ffffff:0x2effffff);
        const wchar_t* caption=resume?L"继续游戏":levels?(ui.stars[i]?L"再次挑战":L"进入关卡"):
            i==1?L"选择关卡":i==2?L"开始挑战":L"开始游戏";
        label(caption,x+27,by+2,w-66,50,21,tint,true,1);
        label(caption,x+27,by,w-66,50,21,White,true,1);
        line(cx+56,by+20,cx+62,by+26,White,2.4f);
        line(cx+56,by+32,cx+62,by+26,White,2.4f);
    }
    void portalPage() {
        if(base()) logo();
        if(motion()) {
            sky();
            for(int i=0;i<3;++i) cardArt(i);
        }
        if(hud()) {
            if(ui.levels()) backButton();
            else {
                box(120,37,142,48,24,ui.hot==Theme?0xff337ddb:0xe21959ab,0,0xd0ffffff,1.6f);
                if(ui.night) {
                    dot(147,61,8,Gold);
                    for(int j=0;j<8;++j) {
                        float t=j*Pi/4;
                        line(147+std::cos(t)*11,61+std::sin(t)*11,147+std::cos(t)*13,61+std::sin(t)*13,Gold,2);
                    }
                } else {
                    dot(147,61,11,0xfffcf3b0);dot(152,57,10,ui.hot==Theme?0xff337ddb:0xff1d61b6);
                    star(157,55,5,White);
                }
                label(ui.night?L"切换晨光":L"切换星夜",164,37,91,48,17,White,true,1);
            }
            speedAndSound(false);
        }
        if(base() || hud()) for(int i=0;i<3;++i) portal(i);
        if(!hud()) return;
        for(int i=0;i<3;++i) {
            const auto& b=footer[i];
            float x=float(b.x),y=float(b.y);
            bool hot=ui.hot==footerActions[i];
            DWORD ink=hot?Aqua:White;
            box(x,y,192,56,27,hot?0xff287ed3:0xf22965bd,0xf322418f,hot?Aqua:0xe5ffffff,1.7f);
            float tx=x+37,ty=y+28;
            if(i==0) {
                PointF tri[]={{tx-6,ty-10},{tx+10,ty},{tx-6,ty+10}};
                SolidBrush pen(Aqua);g.FillPolygon(&pen,tri,3);
            } else if(i==1) icon(Help,tx,ty,Aqua);
            else star(tx,ty,13,Gold);
            label(b.text,x+52,y,116,55,19,ink,true,1);
        }
    }

    void title() {
        if(!hud()) return;
        backButton();
        const wchar_t* name=buttons[ui.mode].text;
        label(name,264,33,206,61,35,0xd1061035,true);
        label(name,264,30,206,61,35,White,true);
        bool lesson=ui.tutorial() || ui.hot==Lesson;
        box(476,37,131,48,24,lesson?0xff257ad3:0xe523539e,0,0xcdffffff,1.5f);
        label(L"教学演示",482,37,96,48,17,lesson?Aqua:White,true,1);
        line(575,59,580,64,Muted,2);line(580,64,585,59,Muted,2);
        speedAndSound(true);
    }
    void speedAndSound(bool play) {
        const float x0=float(play?buttons[Sparkles].x:effectsControl.x);
        box(x0,37,109,48,24,ui.hot==Sparkles?0xff397cdc:0xe523539e,0,0xcdffffff,1.5f);
        label(L"动效",x0+8,37,46,47,17,White,true,1);
        box(x0+58,50,39,22,11,ui.effects?0xff28d7b3:0xff7c95bc);
        dot(x0+(ui.effects?86:69),61,8,White);
        box(866,37,94,48,24,ui.hot==Speed?0xff397cdc:0xe523539e,0,0xcdffffff,1.5f);
        for(int i=0;i<2;++i) {
            float x=883.f+i*6;
            line(x,55,x+5,61,Aqua,2);line(x+5,61,x,67,Aqua,2);
        }
        label(speedTitle(ui.speed),898,37,52,47,18,White,true,1,L"Segoe UI");
        constexpr Action icons[]={Sound,Help};
        for(Action a:icons) {
            if(!play && a==Help) continue;
            auto b=buttons[a];
            box(float(b.x),float(b.y),48,48,24,ui.hot==a?0xff397cdc:0xe523539e,0,0xcdffffff,1.5f);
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
            float x=X+S/2.f+c*S,y=Y+S/2.f+r*S;
            if(kind==CR_ROW || kind==CR_COL) {
                float extent=N*S*ease(u*1.7f);
                float dx=kind==CR_ROW?extent:0,dy=kind==CR_COL?extent:0;
                line(x-dx,y-dy,x+dx,y+dy,alpha(Aqua,fade*.45f),15);
                line(x-dx,y-dy,x+dx,y+dy,alpha(White,fade),4);
            } else {
                float rad=20+ease(u)*(kind==CR_BLAST?N*S*.21f:N*S*.31f);
                Pen pulse(alpha(kind==CR_BLAST?Gold:0xffedabff,fade),4);
                g.DrawEllipse(&pulse,x-rad,y-rad,rad*2,rad*2);
                if(kind==CR_PRISM && f.triggers<=4) {
                    for(int i=0;i<N;++i) for(int j=0;j<N;++j)
                        if(f.marked.cell[i][j]) line(x,y,X+S/2.f+j*S,Y+S/2.f+i*S,alpha(0xffffc0ff,fade*.66f),2);
                }
            }
        }
    }
    void board() {
        if(base()) {
            box(118,124,584,584,32,0x70133283);
            box(120,118,580,580,30,0xffadf5ff,0xff7093fa,0xffffffff,3);
            box(129,127,562,562,23,0xff286ab9,0xff293a88,0xffdcf6ff,2);
        }
        bool swap=ui.phase==Exchange || ui.phase==Bounce, review=ui.phase==Review;
        bool resolving=ui.phase==Resolve;
        const Frame* f=(resolving||review)?game_frame(ui.game,ui.round):nullptr;
        float t=review?.17f:float(ui.ms)/RoundMs;
        Move suggest=ui.down.valid()?Move{ui.down,ui.dragTarget(ui.hover)}:ui.hint;
        const Frame* frame=swap && ui.phase==Exchange?game_frame(ui.game,0):f;
        const Grid& ice=frame?(swap || t<.52f?frame->iceBefore:frame->iceAfter):ui.state().ice;
        Pos center=ui.keyboard?ui.cursor:ui.hover;
        const Grid& crystals=swap?ui.originCrystals:f?(t<.52f?f->crystalBefore:f->crystalAfter):ui.state().crystal;
        Grid preview{}, burstPreview{};
        if(ui.phase==Idle && !ui.over() && layer!=Layer::Base && layer!=Layer::Motion) {
            if(!ui.aiming) {
                Pos a=ui.down.valid()?ui.down:ui.selected;
                Pos b=ui.down.valid()?ui.dragTarget(ui.hover):center;
                if(gem_adjacent(a,b) && (ui.crystalAt(a) || ui.crystalAt(b)))
                    game_preview(ui.game,a,b,&preview);
            } else if(center.valid()) {
                game_burst_preview(ui.game,center,&burstPreview);
            }
        }
        const Grid& grid=swap?ui.origin:f?(t<.52f?f->before:f->after):ui.state().board.cells;
        if(!motion() || layer==Layer::All) for (int r=0;r<N;++r) for(int c=0;c<N;++c) {
            Pos p{r,c};float x=float(X+c*S),y=float(Y+r*S);
            bool hilite=suggest.a==p || suggest.b==p || ui.selected==p || ui.down==p;
            bool hot=(ui.keyboard?ui.cursor==p:ui.hover==p) && ui.phase==Idle && !ui.over();
            bool marked=f && f->marked.cell[r][c] && t<.52f;
            bool frozen=ice.cell[r][c]!=0;
            bool aim=preview.cell[r][c] || burstPreview.cell[r][c];
            if(layer==Layer::Base) hilite=hot=marked=frozen=aim=false;
            if(!base() && !(hilite || hot || marked || frozen || aim)) continue;
            DWORD stroke=marked?Gold:hilite?Aqua:hot?0xffe6faff:0x99a3deff;
            DWORD top=marked?0xff825632:hilite?0xff00bcb5:hot?0xff6fcce9:0xff5295db;
            DWORD bot=marked?0xff482745:hilite?0xff0d7f96:0xff2d519f;
            if(frozen) {top=0xffddffff;bot=0xff48d5ff;stroke=White;}
            if(aim || marked) {top=0xffffa244;bot=0xffb64e49;stroke=Gold;}
            if(marked && f && f->born.cell[r][c]) {top=0xffcf5dc4;bot=0xff6830a1;stroke=White;}
            if(hilite || hot) stroke=hot?White:Aqua;
            box(x+3,y+4,S-6,S-6,16,0x75334882);
            box(x+3,y+3,S-6,S-6,16,top,bot,stroke,(hilite||marked||aim||hot)?3.f:frozen?2:1);
            line(x+S*.21f,y+5,x+S*.79f,y+5,0x45ffffff,1.5f);
            if(frozen) {
                line(x+S*.12f,y+S*.33f,x+S*.31f,y+S*.11f,0xa3e6ffff,3);
                line(x+S*.64f,y+S*.89f,x+S*.86f,y+S*.66f,0x90bcf8ff,3);
                star(x+S*.78f,y+S*.19f,9,White);
                star(x+S*.19f,y+S*.78f,6,White);
            }
        }
        // 把不动的宝石一次画入缓存，每帧只合成正在交换、消失或掉落的部分。
        bool cacheGems=ui.locked() && layer!=Layer::All && layer!=Layer::Base;
        if(!cacheGems && !motion()) return;
        auto clip=g.Save();
        g.SetClip(Rect(X-1,Y-1,N*S+2,N*S+2));
        for (int r=0;r<N;++r) for(int c=0;c<N;++c) {
            Pos p{r,c};
            float cx=X+S*c+S/2.f,cy=Y+S*r+S/2.f,k=1;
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
            if (f->marked.cell[r][c]) particles(X+S/2.f+c*S,Y+S/2.f+r*S,(t-.35f)/.46f);
        if(resolving && t>.29f && t<.94f) {
            float sx=0,sy=0, u=(t-.29f)/.65f;
            for(int r=0;r<N;++r) for(int c=0;c<N;++c)
                if(f->marked.cell[r][c]) {sx+=X+S/2.f+c*S;sy+=Y+S/2.f+r*S;}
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
            g.TranslateTransform(X+(a.c+b.c+1)*S/2.f,Y+(a.r+b.r+1)*S/2.f);
            if(a.c==b.c) g.RotateTransform(90);
            dot(0,0,15,0xff091939);dot(0,0,13,Aqua);
            line(-7,0,7,0,0xff112645,2.3f);
            for(int z=-1;z<=1;z+=2) {line(8.f*z,0,4.f*z,4,0xff112645,2.3f);line(8.f*z,0,4.f*z,-4,0xff112645,2.3f);}
            g.Restore(saved);
        }
    }
    void side() {
        if(base()) {
            box(727,125,354,581,30,0x8034519c);
            box(728,118,352,580,29,0xffffffff,0xf3dceeff,White,3);
            box(735,125,338,566,23,0x05ffffff,0,0x88abd1f5);
        }
        if(!hud()) return;
        stats();
        controls();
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
        int gain=s.lastGain;
        if(review) gain=game_frame(ui.game,ui.round)->points;
        else if(ui.phase==Resolve || ui.phase==Exchange)
            gain=score-game_frame(ui.game,0)->scoreBefore;
        box(747,139,173,46,14,0xffe0efff);
        label(review?L"本轮得分":L"本步得分",757,139,82,46,16,0xff3f5c88,true);
        swprintf_s(text,L"+%d",gain);
        label(text,835,138,75,46,19,0xff1554b4,true,2,L"Segoe UI");
        bool rule=ui.hot==Score;
        box(929,139,129,46,14,rule?0xff1765cd:0xff3586ed,0xff285bc2,0xff639deb);
        label(L"积分规则",936,139,98,46,17,White,true,1);
        line(1035,157,1040,162,White,2);line(1035,167,1040,162,White,2);
        label(review?L"本轮开始前":L"当前得分",754,202,148,30,17,0xff3f5c88,true);
        if(travel) swprintf_s(text,L"0%d  %s",ui.stage+1,stageTitle(ui.stage));
        else if(daily) swprintf_s(text,L"%02d 月 %02d 日",int(ui.day/100%100),int(ui.day%100));
        else if(ui.tutorial()) swprintf_s(text,L"教学演示");
        else swprintf_s(text,L"20 步挑战");
        label(text,899,201,155,33,17,0xff026b9f,true,2);
        swprintf_s(text,L"%d",score);
        label(text,749,222,170,68,49,0xff153f97,true,0,L"Segoe UI");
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
        label(text,907,240,147,45,18,0xffb8460a,true,2);
        box(755,295,298,12,6,0xffccdef4,0,0x6091acda);
        float w=clamp(ratio)*296;
        if(w>0) box(756,296,w<10?10:w,10,5,0xff24dfd0,0xff0183c4);
        line(904,332,904,392,0x537694c1,1);
        label(L"剩余步数",749,321,148,35,17,0xff3f5c88,true,1);
        label(review?L"回放轮次":L"本步连消",911,321,148,35,17,0xff3f5c88,true,1);
        swprintf_s(text,L"%d",s.left);
        label(text,749,349,148,55,38,s.left<=3?0xffce234b:0xff006f8b,true,1,L"Segoe UI");
        if(review) swprintf_s(text,L"%d / %d",depth,s.lastDepth);
        else swprintf_s(text,L"%d",depth);
        label(text,911,349,148,55,38,0xffb94a05,true,1,L"Segoe UI");
        if(ui.power()) {
            bool ready=charge>=GEM_CHARGE && ui.enabled(Burst);
            box(753,421,302,48,13,ready?ui.hot==Burst?0xffffe4b1:0xffffce73:0xff2858a9,
                ready?0xffffa866:0xff303e87,ready?0xffffe5af:0x90709bc1);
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
            box(753,421,302,48,13,0xffe6f2ff,0,0xffb6cef1);
            star(779,445,12,0xffff9b17);star(787,437,4,White);
            if(ui.mode==Lab) label(L"交换水晶即可触发技能",803,421,249,48,17,0xff9e510c,true);
            else if(ui.tutorial()) label(ui.mode==Cascade?L"连消两轮  ·  30 + 60 分":L"交叉去重  ·  5 颗 50 分",803,421,249,48,17,0xff9e510c,true);
            else {
                label(L"个人最佳",800,421,125,48,17,0xff3f5c88,true);
                swprintf_s(text,L"%d",ui.best[0]);
                label(text,899,420,135,48,22,0xffa94400,true,2,L"Segoe UI");
            }
        }
    }
    void controls() {
        const bool review=ui.phase==Review, travel=ui.mode==Journey, daily=ui.mode==Daily;
        constexpr const wchar_t* labels[]={L"上一轮",L"下一轮",L"退出"};
        for (int i=Hint;i<=Replay;++i) {
            auto a=Action(i);float x=float(buttons[i].x);
            bool ok=ui.enabled(a),h=ui.hot==i && ok;
            DWORD c=ok?(h?White:0xff1852a4):0xff627b9c;
            box(x,492,94,85,16,ok?0xff89b4e8:0xffb1c8e5);
            box(x,489,94,85,16,h?0xff448cf2:ok?White:0xffdce8f8,h?0xff1265cf:ok?0xffdeeeff:0xffdce8f8,ok?0xff88b8f0:0xffc1d6ed);
            if(review && i!=Replay) {
                float dx=i==Hint?-7.f:7.f;
                line(x+47+dx,516,x+47-dx,506,c,2.5f);line(x+47+dx,516,x+47-dx,526,c,2.5f);
            } else icon(a,x+47,516,ok && i==Hint?(h?Gold:0xffc06402):c);
            label(review?labels[i-Hint]:buttons[i].text,x,535,94,32,16,c,true,1);
        }
        bool enabled=ui.enabled(Reset);
        box(753,605,302,65,19,0xff1751b4);
        box(753,600,302,66,19,enabled?(ui.hot==Reset?0xff58eaf4:0xff2fbefd):0xff7995a9,
            enabled?0xff2267df:0xff678ba0,enabled?0xffbdfff7:0xff88a5ba,1.5f);
        icon(Reset,847,633,White);
        const wchar_t* action=ui.nextStage()?L"进入下关":travel?L"重新挑战":daily?L"重试今日":
                              ui.mode==Classic?L"新开一局":L"重置演示";
        label(action,867,601,120,63,22,White,true,1);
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
        else if(ui.aiming) {str=L"点选星爆中心，清除整行整列 15 格，消耗 1 步。Esc 取消";color=Gold;}
        else if(ui.hot==Sparkles) str=ui.effects?L"关闭装饰动效  V    ·    消除动画保持不变":L"开启动效  V    ·    宝石闪光与首页动画";
        else if(ui.hot==Speed) str=L"切换动画速度    F    ·    播放中按空格可直接结算";
        else if(ui.hot==Lesson) str=L"按 C 体验水晶，D 看连消，T 看交叉消除";
        else if(ui.hot==Home) str=L"返回首页，未完成的棋局会保留    Home";
        else if(ui.hot==Score) str=L"查看计分公式、连消示例和重复格子的计分方式    F2";
        else if(ui.hot==Burst) str=ui.enabled(Burst)?L"按 B 瞄准，选择中心清除整行整列 15 格，消耗 1 步":L"每消除一颗宝石蓄能 1 点，集满 15 点可按 B 瞄准";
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
        box(296,721,608,49,24,0xf32755a3,0xf5223573,0xecdeffff,1.6f);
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
                SolidBrush brush(ui.playing()?0xff203968:0x4191a7c5);g.FillPolygon(&brush,points,10);
                Pen border(ui.playing()?0xff99b4dd:0xff91a9c7,1.2f);g.DrawPolygon(&border,points,10);
            }
        }
    }
    void guidePanel() {
        SolidBrush shade(0xb9040b23);g.FillRectangle(&shade,0,0,W,H);
        panel(240,48,720,692);
        label(L"游戏玩法",278,65,440,50,30,White,true);
        label(L"×",878,64,56,56,34,ui.guideHover==3?White:Muted,false,1);
        for(int i=0;i<3;++i) {
            const Button& b=guides[i];
            bool on=ui.guide==i;
            box(float(b.x),130,204,48,14,on?0xff235d79:ui.guideHover==i?0xff274469:0xff0b1a39,
                0,on?Aqua:0x7086afdf,1.5f);
            label(b.text,float(b.x),130,204,48,19,on?Aqua:Muted,true,1);
        }
        if(ui.guide==ScoreGuide) {
            label(L"本轮得分 ＝ 消除格数 × 10 × 连消轮次",266,195,668,53,25,Gold,true,1);
            label(L"一次操作从第 1 轮开始，宝石下落后再次消除就进入下一轮。",265,246,670,38,17,White,false,1);
            box(275,298,650,184,19,0xb7081634,0,0x678ebbf1);
            for(int i=0;i<2;++i) {
                float y=310.f+55*i;
                label(i?L"第 2 轮":L"第 1 轮",301,y,104,47,18,Muted,true);
                for(int j=0;j<3;++j) jewel(435.f+j*36,y+23,i?Red:Blue,.48f);
                label(i?L"3 × 10 × 2":L"3 × 10 × 1",548,y,187,47,21,White,true,1,L"Segoe UI");
                label(i?L"+60 分":L"+30 分",756,y,135,47,23,Aqua,true,2);
            }
            line(303,423,895,423,0x5d88bce9,1.3f);
            label(L"本步合计",301,427,156,50,19,White,true);
            label(L"30 + 60 ＝ 90 分",501,427,390,50,23,Gold,true,2);
            const wchar_t* rules[]={
                L"每步的得分是各轮之和。下一步重新从第 1 轮计算。",
                L"交叉点和技能重叠的格子每轮只算一次，合成水晶的格子也计分。",
                L"有效交换或释放星爆消耗 1 步。无效交换不计分，也不扣步数。"
            };
            for(int i=0;i<3;++i) {
                float y=494.f+35*i;
                star(292,y+18,6,Aqua);label(rules[i],311,y,605,36,17,White);
            }
            const Frame* first=ui.playing()?game_frame(ui.game,0):nullptr;
            wchar_t note[100];
            if(ui.locked()) swprintf_s(note,L"动画已暂停，关闭面板后继续。");
            else if(ui.phase==Review) swprintf_s(note,L"正在回放第 %d 轮，本轮得 %d 分。",ui.round+1,game_frame(ui.game,ui.round)->points);
            else if(first) {
                swprintf_s(note,L"你的上一步连消 %d 轮，共得 %d 分。按 R 可逐轮回放。",ui.state().lastDepth,ui.state().lastGain);
            } else swprintf_s(note,L"进入连消演示，交换箭头两侧的宝石，就能试出这 90 分。");
            label(note,262,604,676,40,17,Gold,true,1);
        } else if(ui.guide==PlayGuide) {
            label(L"拖动或点选两颗相邻的宝石，横竖同色三连即可消除。",270,202,660,47,21,Gold,true,1);
            const wchar_t* names[]={L"直线水晶",L"爆破水晶",L"彩虹水晶",L"十字星爆"};
            const wchar_t* info[]={L"横向或纵向四连合成。与相邻宝石交换，清除一整行或一整列。",
                L"同色 2×2 方块、L 形或 T 形合成。交换后清除落点周围九宫格。",
                L"五连及以上合成。交换可清除对方同色，双彩虹互换清除全盘。",
                L"闯关和每日模式中，蓄满 15 点后按 B，选定中心清除整行整列 15 格。"};
            for(int i=0;i<4;++i) {
                float y=260.f+83*i;
                if(i<3) {jewel(316,y+33,Blue,.68f);crystal(316,y+33,.68f,i==0?CR_ROW:i==1?CR_BLAST:CR_PRISM);}
                else star(316,y+33,21,Gold);
                label(names[i],365,y,542,32,19,Aqua,true);
                label(info[i],365,y+33,571,33,16,White);
            }
            label(ui.phase==Idle?L"水晶可以连锁触发。按 C 进入练习，按 F2 查看积分规则。":L"水晶可以连锁触发。按 F2 查看积分规则。",262,604,676,40,17,Gold,true,1);
        } else {
            const wchar_t* keys[]={L"1 / 2 / 3",L"方向键 / 空格",L"F / 空格",L"H / U / R",L"N / A / Y",L"D / T / C",
                                  L"B / M / V / L",L"F1 / F2",L"Home / Esc"};
            const wchar_t* actions[]={L"在首页选择模式，或在星谷中选择关卡",L"移动光标、选择宝石。回放时用左右键翻轮",
                L"切换倍速、跳过动画。点击棋盘也能跳过",L"提示、撤销、回放最近一次操作",
                L"新开经典挑战、选择关卡、进入每日竞分",L"连消演示、交叉演示、水晶练习",L"释放星爆、音效、装饰动效、晨光与星夜",
                L"查看游戏玩法、查看积分规则",L"直接回首页、退出当前面板或取消选择"};
            for(int i=0;i<9;++i) {
                float y=204.f+48*i;
                label(keys[i],300,y,165,44,18,Aqua,true);
                label(actions[i],472,y,458,44,17,White);
            }
        }
        Action link=ui.guideLink();
        if(link!=None) {
            const wchar_t* caption=link==Replay?L"回放上一步  R":link==Lab?L"水晶练习  C":L"连消演示  D";
            box(358,660,228,52,17,ui.guideHover==4?0xff28577a:0xff152e51,0,0xd785e6f3);
            label(caption,358,660,228,52,19,Aqua,true,1);
        }
        const float x=link!=None?614.f:486.f;
        box(x,660,228,52,17,ui.guideHover==3?White:0xffa2fcef,0xff53dace,0xffbbfff8);
        label(L"我知道了",x,660,228,52,20,0xff0b374a,true,1);
    }
    void lessonPanel() {
        SolidBrush shade(0xaf020922);g.FillRectangle(&shade,0,0,W,H);
        panel(299,140,602,512);
        label(L"教学演示",340,160,392,55,32,White,true);
        label(L"选择一个示例进行练习，原来的棋局会保留。",342,207,530,28,16,Muted);
        label(L"×",822,163,44,44,34,Muted,false,1);
        const wchar_t* lessons[]={L"连续消除",L"交叉去重",L"水晶练习"};
        const wchar_t* notes[]={L"三颗蓝宝石加三颗红宝石，共 90 分",L"T 形交点只算一次，五颗共 50 分",L"合成彩虹水晶，练习四种技能"};
        const wchar_t* key[]={L"D",L"T",L"C"};
        const int kinds[]={Blue,Purple,Green};
        for(int i=0;i<3;++i) {
            float y=250.f+100*i;
            bool hot=ui.option==i;
            box(337,y,526,86,17,hot?0xff225775:0xff233f65,0,hot?Aqua:0x997cade6,hot?2.f:1.f);
            jewel(383,y+44,kinds[i],.80f);
            label(lessons[i],433,y+9,250,36,21,White,true);
            label(notes[i],433,y+43,348,33,16,Muted);
            label(key[i],763,y+9,72,68,18,Aqua,true,2);
        }
        label(L"每轮得分 ＝ 消除格数 × 10 × 连消轮次",325,550,550,46,19,Gold,true,1);
        label(L"按数字键选择，Esc 返回",325,596,550,32,16,Muted,false,1);
    }

    // 挑战成功后使用独立的结算场景。一次性的入场计时与循环的烟花分开。
    void festival() {
        float p=turn();
        SolidBrush skyTint(ui.night?0x2a141756:0x501345ac);
        g.FillRectangle(&skyTint,0,0,W,H);
        auto rays=g.Save();g.TranslateTransform(600,232);
        for(int i=0;i<22;++i) {
            float a=p+i*Pi/11;
            PointF tri[]={{0.f,0.f},{560*std::cos(a),560*std::sin(a)},
                         {560*std::cos(a+.13f),560*std::sin(a+.13f)}};
            SolidBrush shimmer(i%2?0x1cfaf6a4:0x1affffff);g.FillPolygon(&shimmer,tri,3);
        }
        g.Restore(rays);
        const DWORD shades[]={0xffffcf35,0xff62fbed,0xffff6991,0xfffafbff,0xffbf8aff};
        for(int k=0;k<4;++k) {
            float t=std::fmod(ui.cycle*2+k*.25f,1.f);
            float cx=k%2?1000.f-28*k:174.f+42*k,cy=k<2?195.f:440.f;
            float d=14+132*(1-(1-t)*(1-t)),fall=74*t*t;
            for(int n=0;n<16;++n) {
                float a=n*Pi/8+k*.33f,dx=std::cos(a),dy=std::sin(a);
                float x=cx+d*dx,y=cy+d*dy+fall;
                float f=clamp(7*t)*clamp(1.5f-1.65f*t);
                line(x-29*dx*f,y-29*dy*f,x,y,alpha(shades[(n+k)%5],f),3.8f*(1-t)+.4f);
                if(n%2==0) star(x,y,6*f,alpha(White,f));
            }
        }
        for(int i=0;i<92;++i) {
            float t=std::fmod(ui.cycle*2+i*.618034f,1.f);
            float x=25.f+(i*53)%1150+47*std::sin(i+6.28f*t)+31*std::sin(i+t*3.14f);
            float y=-30+873*t*(.7f+.3f*t);
            if(x>307 && x<893 && y>270 && y<646) continue;
            float a=p*4+i*37.f,dx=std::cos(a)*7,dy=std::sin(a)*8;
            float h=1.f+4*std::abs(std::cos(a*1.5f));
            line(x-dx,y-dy,x+dx,y+dy,shades[i%5],h);
            if(i%7==0) glint(x,y,11,a);
        }
    }
    void ribbon() {
        // 两端折回的绸带和金边
        for(int s=-1;s<=1;s+=2) {
            auto t=g.Save();g.TranslateTransform(600,265);g.ScaleTransform(float(s),1.f);
            PointF tail[]={{204.f,-28.f},{350.f,-17.f},{314.f,22.f},{342.f,70.f},{192.f,52.f}};
            LinearGradientBrush cloth(PointF(0,-29),PointF(0,72),Color(0xff465cdd),Color(0xff2d2b9c));
            Pen edge(0xffffcf49,4);edge.SetLineJoin(LineJoinRound);
            g.FillPolygon(&cloth,tail,5);g.DrawPolygon(&edge,tail,5);
            PointF fold[]={{210.f,1.f},{264.f,33.f},{201.f,51.f}};
            SolidBrush dark(0xff151976);g.FillPolygon(&dark,fold,3);
            g.Restore(t);
        }
        box(334,219,532,91,26,0xffab5415);
        box(334,213,532,92,26,0xfffff8b9,0xffffaf21,0xfffff9d9,2);
        box(340,219,520,80,20,0xff328dff,0xff2c36c1,0xff373093,2);
        box(345,222,510,33,16,0x3cffffff,0x02ffffff);
        star(401,260,14,0xffffe373);star(799,260,14,0xffffe373);
        star(425,250,5,White);star(775,250,5,White);
        const wchar_t* banner=ui.mode==Daily?L"今日挑战完成":
                  ui.mode==Journey && ui.stage==2?L"星谷全通关":L"挑战成功";
        label(banner,365,215,470,91,49,0xff153487,true,1);
        label(banner,365,211,470,91,49,0xfffffbde,true,1);
    }
    void prizePanel() {
        backButton();speedAndSound(false);
        bool journey=ui.mode==Journey,daily=ui.mode==Daily;
        box(287,277,626,389,40,0x73252573);
        box(291,267,618,390,39,0xffffefaa,0xffffa027,White,3);
        box(298,273,604,377,32,0xffffffff,0xffe0f3ff,0xfffefbdf,2);
        ribbon();
        wchar_t text[96]{};
        if(journey) swprintf_s(text,L"第 %d 关    %s",ui.stage+1,stageTitle(ui.stage));
        else if(daily) swprintf_s(text,L"%02d 月 %02d 日    每日竞分",int(ui.day/100%100),int(ui.day%100));
        else swprintf_s(text,L"%s",buttons[ui.mode].text);
        label(text,315,315,570,45,25,0xff1c4da1,true,1);
        for(int s=-1;s<=1;s+=2) {
            line(600.f+s*137,339,600.f+s*205,339,0xff97c9f5,2);
            star(600.f+s*127,339,6,0xff67a8e4);
        }
        const State& result=ui.state();
        bool collect=journey && ui.stage<2;
        const wchar_t* metrics[]={collect?(ui.stage?L"击碎冰层":L"收集金星"):daily?L"今日最佳":L"目标分数",
                                   L"本局得分",daily?L"使用步数":L"剩余步数"};
        for(int i=0;i<3;++i) {
            float x=600+(i-1)*180.f;
            label(metrics[i],x-80,368,160,34,18,0xff4872a0,true,1);
            if(i==1) continue;
            if(i==2) swprintf_s(text,L"%d",daily?15:result.left);
            else if(collect) swprintf_s(text,L"%d / %d",result.progress,result.goal);
            else swprintf_s(text,L"%d",daily?ui.best[4]:result.goal);
            label(text,x-84,402,168,60,34,0xff0b548d,true,1,L"Segoe UI");
            line((x+600)/2,378,(x+600)/2,452,0xffbfdcf4,1.6f);
        }
        box(343,480,514,55,22,0xffd5efff,0xfff2faff,0xffb7dcff);
        if(ui.nextStage()) {
            padlock(ui.justOpened?457.f:478.f,506,.43f,true);
            swprintf_s(text,ui.justOpened?L"新关卡已解锁   ·   %s":L"下一关   ·   %s",stageTitle(ui.stage+1));
        } else if(journey) {
            swprintf_s(text,L"三关全部完成    ·    最佳星级合计  %d / 9",ui.stars[0]+ui.stars[1]+ui.stars[2]);
        } else if(ui.tutorial()) swprintf_s(text,L"练习完成，去试试星谷闯关吧！");
        else if(ui.newBest) swprintf_s(text,daily?L"刷新今日最佳！":L"刷新个人最佳！");
        else swprintf_s(text,daily?L"再次挑战会使用同一副棋盘":L"个人最佳    %d 分",ui.best[ui.recordIndex()]);
        label(text,ui.nextStage()?385.f:344.f,480,ui.nextStage()?471.f:512.f,54,20,0xff1264a2,true,1);
        const wchar_t* captions[]={journey?L"选择关卡":L"返回首页",ui.nextStage()?L"进入下一关":daily?L"重试今日":L"再来一局",
                                  prizeButtons[2].text,prizeButtons[3].text};
        for(int i=0;i<4;++i) {
            const auto& b=prizeButtons[i];
            float x=float(b.x),w=float(b.w),h=float(b.h);
            bool hot=ui.hot==ui.prizeHit(b.x+2,b.y+2);
            float y=b.y-(hot?3.f:0.f);
            if(i<2) {
                box(x,y+5,w,h,23,i?0xffbc4e10:0xff114da5);
                box(x,y,w,h,23,i?(hot?0xffffde55:0xffffbf31):hot?0xff4ddaf9:0xff37bafa,i?0xffff7614:0xff2365dc,White,2);
                box(x+9,y+4,w-18,19,9,0x50ffffff,0x06ffffff);
                label(captions[i],x,y+2,w,h,24,i?0xffb65008:0xff1653a8,true,1);
                label(captions[i],x,y-1,w,h,24,White,true,1);
            } else {
                box(x,y,w,h,25,hot?0xff3589de:0xf22154a6,0xf220337f,White,1.6f);
                icon(i==2?Undo:Replay,x+35,y+25,Aqua);
                label(captions[i],x+54,y,105,h,19,White,true,1);
            }
        }
    }
    void prizeMotion() {
        const float t=ui.effects?ui.prizeMs*.001f:3.f,p=turn();
        const int rating=game_rating(ui.game);
        const int count=rating?3:1;
        for(int i=0;i<count;++i) {
            bool center=count==1 || i==1,lit=count==1 || i<rating;
            float x=600+(count==1?0:i-1)*142.f,y=center?130.f:156.f;
            float k=center?2.18f:1.62f;
            float delay=i*.22f,u=clamp((t-delay)/.42f);
            float pop=ease(u)+.31f*std::sin(Pi*u);
            auto save=g.Save();g.TranslateTransform(x,y);g.RotateTransform((x-600.f)*.092f);
            PointF socket[10];
            for(int n=0;n<10;++n) {
                float a=n*Pi/5-Pi*.5f,r=(n%2?18.5f:34)*k;
                socket[n]={std::cos(a)*r,std::sin(a)*r};
            }
            Pen edge(0xffffefab,7.f);edge.SetLineJoin(LineJoinRound);
            Pen depth(0xff21488c,12.f);depth.SetLineJoin(LineJoinRound);
            SolidBrush dark(0xff4873bc);
            g.DrawPolygon(&depth,socket,10);g.DrawPolygon(&edge,socket,10);g.FillPolygon(&dark,socket,10);
            if(lit && u>0) {
                float glow=std::sin(u*Pi);
                if(glow>.01f) {
                    Pen shine(alpha(0xfffff6a5,glow),4.f);
                    float radius=k*(22+26*u);
                    g.DrawEllipse(&shine,-radius,-radius,2*radius,2*radius);
                }
                jewel(0,1,Yellow,k*pop);
                glint(-11*k,-13*k,13*k*pop,p*3+i);
                glint(23*k,-10*k,7*k*pop,p*3+i+2);
            }
            g.Restore(save);
        }
        wchar_t score[30];
        float progress=ease(t/.82f);
        swprintf_s(score,L"%d",int(ui.state().score*progress+.5f));
        label(score,510,391,180,81,ui.state().score>99999?34.f:47.f,0xffdf6511,true,1,L"Segoe UI");
        if(ui.effects) {
            glint(366,224,18,3*p);glint(839,295,17,3*p+Pi);
            glint(568+260*(.5f+.5f*std::sin(2*p)),ui.hot==Reset?562.f:565.f,13,p*4);
        }
    }
    void overlay() {
        if(ui.menu==Lessons) lessonPanel();
        else if(ui.help) guidePanel();
        else if (ui.playing() && ui.phase==Idle && ui.over() && !ui.celebrating()) {
            box(121,119,578,578,27,0xa9040a21);
            panel(188,300,444,208);
            label(L"步数用尽",192,323,436,65,37,White,true,1);
            wchar_t buf[75];swprintf_s(buf,L"最终得分    %d",ui.state().score);
            label(buf,190,388,440,44,23,Aqua,true,1);
            if(ui.mode==Journey && ui.stage<2) swprintf_s(buf,ui.stage?
                    L"还差 %d 块冰层，按 U 撤销或重新挑战":L"还差 %d 颗金星，按 U 撤销或重新挑战",ui.state().goal-ui.state().progress);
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
    Bitmap* scene=ui.night && art.evening?art.evening:art.scene;
    if(scene && (layer==Layer::All || layer==Layer::Landscape)) {
        g.SetInterpolationMode(InterpolationModeBilinear);
        g.DrawImage(scene,0,0,W,H);
        g.SetInterpolationMode(InterpolationModeHighQualityBilinear);
    }
    View view{{g},ui,art,layer,sprites};
    if(layer==Layer::Landscape) return;
    if(layer==Layer::All || layer==Layer::Weather) {
        if(ui.effects) view.weather();
        if(layer==Layer::Weather) return;
    }
    if(layer==Layer::Ambient) {view.boardLight();return;}
    if(ui.celebrating()) {
        if(view.hud()) view.prizePanel();
        if(view.motion()) {view.prizeMotion();view.overlay();}
        return;
    }
    if(!ui.playing()) {
        view.portalPage();
        if(view.motion()) view.overlay();
        return;
    }
    if(view.base() || view.hud()) {view.title();view.side();}
    else if(layer==Layer::Stats) view.stats();
    if(layer==Layer::Motion) g.SetInterpolationMode(InterpolationModeBilinear);
    view.board();
    if(layer==Layer::All) view.boardLight();
    if(view.hud() || layer==Layer::Stats) view.status();
    if(view.motion()) view.overlay();
}
}
