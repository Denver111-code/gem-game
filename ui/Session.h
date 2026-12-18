#pragma once
#include "../core/Game.h"
#include <cwchar>


namespace gem {
constexpr int N=GEM_N;
// 界面坐标允许“尚未选择”的无效值。合法性和相邻性由 C 核心判断。
struct Pos {
    int r=-1,c=-1;
    operator GemPos() const { return {r,c}; }
    bool valid() const { return gem_valid(*this)!=0; }
    bool operator==(Pos other) const { return r==other.r && c==other.c; }
};
struct Move {
    Pos a,b;
    explicit operator bool() const { return a.valid() && b.valid(); }
};

// UI 坐标采用 1200×800 逻辑画布，鼠标命中和绘制共用同一套尺寸。
constexpr int W=1200, H=800, X=140, Y=138, S=90;
enum Action { Classic, Journey, Daily, Hint, Undo, Replay, Reset, Sound, Help,
              Lesson, Speed, Burst, Cascade, Cross, Lab, None };
struct Button {
    int x,y,w,h;
    const wchar_t* text;
    bool contains(int px,int py) const { return px>=x && px<x+w && py>=y && py<y+h; }
};
inline constexpr Button buttons[None]={
    {748,140,100,45,L"经典挑战"},{851,140,103,45,L"星谷闯关"},{957,140,102,45,L"每日竞分"},
    {753,489,94,85,L"提示"},{857,489,94,85,L"撤销"},{961,489,94,85,L"回放"},
    {753,600,302,67,L"新开一局"},{972,37,48,48,L"声音"},{1031,37,48,48,L"玩法"},
    {476,37,131,48,L"教学演示"},{866,37,94,48,L"倍速"},
    {753,421,302,48,L"十字星爆"},{0,0,0,0,L"连消演示"},{0,0,0,0,L"交叉演示"},
    {0,0,0,0,L"水晶练习"}
};
inline Pos hitCell(int x,int y) {
    if (x<X || y<Y || x>=X+S*N || y>=Y+S*N) return {};
    return {(y-Y)/S,(x-X)/S};
}
inline Action hitButton(int x,int y) {
    for(int i=0;i<None;++i) if(buttons[i].contains(x,y)) return Action(i);
    return None;
}

enum Phase { Idle, Exchange, Bounce, Resolve, Review };
constexpr int SwapMs=150, RoundMs=510;
enum Menu { NoMenu, Stages, Lessons };
inline int menuRow(int x,int y) {
    if(x<337 || x>863 || y<250 || y>=550 || (y-250)%100>=86) return -1;
    return (y-250)/100;
}
inline const wchar_t* stageTitle(int i) {
    static const wchar_t* names[]={L"星砂溪谷",L"寒晶湖畔",L"极光之巅"};
    return names[i];
}
inline const wchar_t* speedTitle(int i) {
    static const wchar_t* names[]={L"1.0×",L"1.5×",L"2.0×"};
    return names[i];
}
struct Session {
    // 只持有不透明的 C 句柄。棋局及动态数组由 C 模块管理。
    // 每个模式有独立的局面，切换时可保留本次运行中的进度。
    Game* slots[8]{};
    Game* game=nullptr;
    int stage=0, best[5]{}, stars[3]{}, speed=0;
    uint32_t day=0;
    bool aiming=false,newBest=false,recordDirty=false;
    Menu menu=NoMenu;
    int option=-1;
    int recordIndex() const {return mode==Journey?stage+1:mode==Daily?4:0;}
    bool power() const {return game_power_mode(game)!=0;}
    bool tutorial() const {return mode==Cascade || mode==Cross || mode==Lab;}
    bool victory() const {return game_status(game)==GEM_WON;}
    bool inProgress(int index) const {
        return slots[index] && game_status(slots[index])==GEM_RUNNING && game_can_undo(slots[index]);
    }
    bool nextStage() const {return mode==Journey && victory() && stage<2;}
    int slotIndex(Action a) const {
        return a==Classic?0:a==Journey?1+stage:a==Daily?4:a==Cascade?5:a==Cross?6:7;
    }
    Session() {game=slots[0]=game_create();}
    Session(const Session&)=delete;
    Session& operator=(const Session&)=delete;
    ~Session() { for(Game* slot:slots) game_destroy(slot); }
    const State& state() const { return *game_state(game); }
    bool over() const { return game_status(game)!=GEM_RUNNING; }
    Move suggested() const {
        GemMove move{};
        if(!game_hint(game,&move)) return {};
        return {{move.a.r,move.a.c},{move.b.r,move.b.c}};
    }

    Action mode=Classic, hot=None;
    Phase phase=Idle;
    bool sound=false, help=false, keyboard=false;
    Pos selected, hover, cursor{2,2}, down;
    Move hint, moving;
    Grid origin{},originCrystals{};
    int crystalAt(Pos p) const {return p.valid()?state().crystal.cell[p.r][p.c]:CR_NONE;}
    Pos focus() const {return keyboard?cursor:hover;}
    int focusedCrystal() const {
        if(phase!=Idle || over() || aiming) return CR_NONE;
        return crystalAt(down.valid()?down:selected.valid()?selected:focus());
    }
    static const wchar_t* crystalName(int kind) {
        const wchar_t* titles[]={L"",L"横向水晶",L"纵向水晶",L"爆破水晶",L"彩虹水晶"};
        return titles[kind];
    }
    int round=0, ms=0, announced=-1;
    wchar_t message[128]{};

    template<typename... Args>
    void tell(const wchar_t* fmt,Args... args) {
        swprintf_s(message,128,fmt,args...);
    }
    bool locked() const { return phase!=Idle && phase!=Review; }
    bool enabled(Action a) const {
        if (a==Sound || a==Help) return true;
        if (locked()) return false;
        if (phase==Review) return a==Replay || (a==Hint && round>0) ||
                                   (a==Undo && round+1<game_frame_count(game));
        if (a==Burst) return game_can_burst(game)!=0;
        if (a==Undo) return game_can_undo(game);
        if (a==Replay) return game_frame_count(game)>0;
        if (a==Hint) return !over();
        return a!=None;
    }
    void clearInput() {
        selected=down=hover={}; cursor={2,2}; hint={};keyboard=false;
        phase=Idle;round=ms=0;aiming=newBest=false;menu=NoMenu;option=-1;
    }
    void reset(Action m,uint32_t seed,bool resume=false) {
        int index=slotIndex(m);
        Game*& slot=slots[index];
        bool exists=slot!=nullptr && (m!=Daily || day==seed);
        if(!slot) slot=game_create();
        if(!slot) {tell(L"内存不足，无法打开新局");return;}
        game=slot;mode=m;clearInput();
        if(m==Daily && day!=seed) {day=seed;best[4]=0;recordDirty=true;}
        if(resume && exists && !tutorial() && !(m==Journey && over())) {
            tell(L"已返回上次的棋盘，步数和分数已保留");
            return;
        }
        const GameMode modes[]={GEM_CRYSTAL,GEM_STARS,GEM_FROST,GEM_SUMMIT,GEM_DAILY,GEM_CASCADE,GEM_CROSS,GEM_LAB};
        game_start(game,modes[index],seed);
        if(m==Lab) {
            hint=suggested();
            tell(L"交换箭头两侧的宝石合成彩虹水晶，或拖动带光环的水晶");
        } else if(m==Cascade || m==Cross) {
            hint=suggested();
            tell(m==Cascade?L"交换亮框内的两颗宝石，观察连续两轮消除":L"将紫宝石向下移动一格，看看交点会计几次分");
        } else if(m==Journey) {
            if(stage==0) tell(L"消除 12 颗金星，四连可合成直线水晶");
            if(stage==1) tell(L"消除冰格上的宝石，击碎全部 8 块冰层");
            if(stage==2) tell(L"在 18 步内拿到 1,550 分，多用水晶连锁");
        } else if(m==Daily) tell(L"每天同一副棋盘，15 步挑战最高分，重试布局不变");
        else tell(L"按 H 查看合成机会，四连、五连或 2×2 方块可合成水晶");
    }
    void chooseMenu(int row,uint32_t seed) {
        Menu old=menu;
        menu=NoMenu;option=-1;hot=None;
        if(row<0 || row>=3) return;
        if(old==Lessons) {
            reset(row==0?Cascade:row==1?Cross:Lab,seed);
        } else if(old==Stages) {
            stage=row;reset(Journey,seed,true);
        }
    }
    void finishMove() {
        phase=Idle;newBest=false;
        if(!tutorial() && state().score>best[recordIndex()]) {
            best[recordIndex()]=state().score;newBest=true;recordDirty=true;
        }
        if(mode==Journey && victory()) {
            int rating=game_rating(game);
            if(stars[stage]<rating) {stars[stage]=rating;recordDirty=true;}
        }
        const State& s=state();
        int created=0,activated=0;
        for(int i=0;i<game_frame_count(game);++i) {
            const Frame* f=game_frame(game,i);
            activated+=f->triggers;
            for(int r=0;r<N;++r) for(int c=0;c<N;++c)
                if(f->born.cell[r][c]>created) created=f->born.cell[r][c];
        }
        if(created) {
            bool kept=false;
            for(int r=0;r<N;++r) for(int c=0;c<N;++c) if(s.crystal.cell[r][c]==created) kept=true;
            tell(kept?L"合成%s！与相邻宝石交换即可释放    +%d 分":L"合成的%s已参与连锁    +%d 分",
                 crystalName(created),s.lastGain);
            return;
        }
        if(activated) {
            tell(L"触发 %d 颗水晶，连消 %d 轮    +%d 分    按 R 回放",activated,s.lastDepth,s.lastGain);
            return;
        }
        tell(L"本步消除 %d 轮，共获得 %d 分%s",s.lastDepth,s.lastGain,
             game_rebuilt(game)?L"    已重排":game_can_burst(game)?L"    星爆就绪，按 B 瞄准":L"    按 R 回放");
    }
    void skip() {
        if(phase==Bounce) tick(2*SwapMs);
        else if(locked()) finishMove();
    }
    void action(Action a,uint32_t seed) {
        if(a==Help) { help=!help; down={}; return; }
        if(a==Sound) {sound=!sound;recordDirty=true;return;}
        if(help || !enabled(a)) return;
        if(a==Speed) {
            speed=(speed+1)%3;recordDirty=true;
            tell(L"动画速度已调整为 %s，动画中按空格可直接结算",speedTitle(speed));
            return;
        }
        if(a==Lesson || a==Journey) {
            menu=a==Lesson?Lessons:Stages;option=-1;down={};return;
        }
        down=selected={};hint={};
        if(a==Burst) {
            aiming=!aiming;
            tell(aiming?L"选择十字中心，清空所在行和列，消耗 1 步。Esc 取消":L"已取消星爆瞄准");
            return;
        }
        aiming=false;
        if (phase==Review) {
            if (a==Hint) --round;
            if (a==Undo) ++round;
            if (a==Replay) {phase=Idle; tell(L"已返回当前棋盘，回放不消耗步数");}
        } else if(a==Replay) {
            phase=Review;round=0;
        } else if (a==Hint) {
            hint=suggested();
            if (!hint) {tell(L"当前棋局没有可用提示");return;}
            tell(L"交换第 %d 行第 %d 列和第 %d 行第 %d 列的宝石",hint.a.r+1,hint.a.c+1,hint.b.r+1,hint.b.c+1);
        } else if(a==Undo) {
            game_undo(game);newBest=false;
            tell(L"已撤销一步，分数、步数和随机序列都已恢复");
        } else if(a==Reset) {
            if(nextStage()) {++stage;reset(Journey,seed,true);}
            else reset(mode,seed);
        } else reset(a,seed,a==Daily);

    }
    void play(Pos a,Pos b) {
        if (phase!=Idle || help || over() || !a.valid() || !b.valid()) return;
        if (!gem_adjacent(a,b)) return;
        origin=state().board.cells;originCrystals=state().crystal;
        moving={a,b};selected={};hint={};down={};
        ms=round=0;announced=-1;
        PlayResult result=game_play(game,a,b);
        if(result==GEM_NO_MEMORY) { tell(L"内存不足，本次操作未改变棋局"); return; }
        if(result==GEM_INVALID) return;
        phase=result==GEM_PLAYED?Exchange:Bounce;
        if (phase==Bounce) tell(L"没有连成三颗，宝石将回到原位，不扣步数");
        else tell(L"交换成功");
    }
    void burst(Pos p) {
        if(!aiming || !game_can_burst(game) || !p.valid()) return;
        PlayResult result=game_burst(game,p);
        if(result!=GEM_PLAYED) {tell(L"未能释放星爆，棋盘未变");return;}
        moving={p,p};selected={};down={};hint={};aiming=false;
        phase=Resolve;ms=round=0;announced=-1;
    }
    void select(Pos p) {
        if (phase!=Idle || help || over() || !p.valid()) return;
        hint={};
        if(aiming) {burst(p);return;}
        if (selected==p) {selected={};tell(L"已取消选择");}
        else if(gem_adjacent(selected,p))
            play(selected,p);
        else { selected=p;tell(L"已选第 %d 行第 %d 列，请选相邻宝石",p.r+1,p.c+1); }
    }
    Pos dragTarget(Pos p) const {
        if (!p.valid() || !down.valid() || down==p || (down.r!=p.r && down.c!=p.c)) return {};
        return {down.r+(p.r>down.r)-(p.r<down.r),down.c+(p.c>down.c)-(p.c<down.c)};
    }
    void pointerUp(Pos p) {
        Pos a=down,dest=dragTarget(p);down={};
        if (!a.valid() || !p.valid()) return;
        if(aiming) burst(p);
        else if (a==p) select(a);
        else if(dest.valid()) play(a,dest);
        else tell(L"只能沿水平或竖直方向交换");
    }
    // 只改变显示阶段。过渡期间不再执行交换或重复计分。
    void tick(int elapsed) {
        if (!locked() || help) return;
        ms=elapsed;
        if (phase==Bounce) {
            if (ms>=2*SwapMs) {phase=Idle;tell(L"未形成三连，已还原棋盘，步数不变");}
            return;
        }
        int swap=(moving.a==moving.b)?0:SwapMs;
        if (ms<swap) return;
        ms-=swap;round=ms/RoundMs;ms%=RoundMs;
        if (round<game_frame_count(game)) {phase=Resolve;return;}
        finishMove();
    }
};
}
