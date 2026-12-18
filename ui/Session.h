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
// 第二版新增 Arcade（扩展模式）与 UndoAll（撤销全部），追加在末尾以免打乱旧编号。
enum Action { Classic, Cascade, Cross, Hint, Undo, Replay, Reset, Sound, Help, Arcade, UndoAll, None };
struct Button {
    int x,y,w,h;
    const wchar_t* text;
    bool contains(int px,int py) const { return px>=x && px<x+w && py>=y && py<y+h; }
};
inline constexpr Button buttons[None]={
    {748,140,100,45,L"经典挑战"},{851,140,103,45,L"连消演示"},{957,140,102,45,L"交叉演示"},
    {753,489,94,85,L"提示"},{857,489,94,85,L"撤销"},{961,489,94,85,L"回放"},
    {753,600,302,67,L"新开一局"},{972,37,48,48,L"声音"},{1031,37,48,48,L"玩法"},
    {-300,-300,1,1,L""},{-300,-300,1,1,L""}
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
constexpr int SwapMs=185, RoundMs=840;
struct Session {
    // 只持有不透明的 C 句柄。棋局及动态数组由 C 模块管理。
    Game* const game=game_create();
    Session()=default;
    Session(const Session&)=delete;
    Session& operator=(const Session&)=delete;
    ~Session() { game_destroy(game); }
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
    Grid origin{};
    unsigned char originPower[N][N]{};   // 交换动画画的是 origin，圆环也要用同一时刻的快照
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
                                   (a==Undo && round+1<game_frame_count(game)) ||
                                   (a==UndoAll && game_undo_count(game)>0);
        if (a==UndoAll) return game_undo_count(game)>0;
        if (a==Arcade) return true;
        if (a==Undo) return game_can_undo(game);
        if (a==Replay) return game_frame_count(game)>0;
        if (a==Hint) return !over();
        return a!=None;
    }
    void reset(Action m,uint32_t seed) {
        mode=m;
        game_start(game, m==Cross?GEM_CROSS:m==Cascade?GEM_CASCADE:m==Arcade?GEM_ARCADE:GEM_CLASSIC, seed);
        selected=down=hover={}; cursor={2,2}; hint={};keyboard=false;
        phase=Idle;round=ms=0;
        if (m==Cascade) {
            hint=suggested();
            tell(L"交换亮框内的两颗宝石，观察连续两轮消除");
        } else if (m==Cross) {
            hint=suggested();
            tell(L"将紫宝石向下移动一格，看看交点会计几次分");
        } else if (m==Arcade) {
            hint=suggested();
            tell(L"扩展模式：四连或 L/T 形出炸弹，五连出彩虹；Shift+U 撤销全部");
        } else tell(L"拖动宝石或点选相邻两格，让三颗以上同色宝石连成一线");
    }
    void action(Action a,uint32_t seed) {
        if(a==Help) { help=!help; down={}; return; }
        if(a==Sound) { sound=!sound; return; }
        if(help || !enabled(a)) return;
        down=selected={};hint={};
        if (phase==Review) {
            if (a==Hint) --round;
            if (a==Undo) ++round;
            if (a==UndoAll) {
                phase=Idle; round=ms=0;
                int n=game_undo_many(game,game_undo_count(game));
                tell(L"已退出回放并撤销 %d 步，分数、步数和随机序列一并恢复",n);
            }
            if (a==Replay) {phase=Idle; tell(L"已返回当前棋盘，回放不消耗步数");}
        } else if(a==Replay) {
            phase=Review;round=0;
        } else if(a==Hint) {
            hint=suggested();
            if (!hint) {tell(L"当前棋局没有可用提示");return;}
            tell(L"交换第 %d 行第 %d 列和第 %d 行第 %d 列的宝石",hint.a.r+1,hint.a.c+1,hint.b.r+1,hint.b.c+1);
        } else if(a==Undo) {
            game_undo(game);
            tell(L"已撤销一步，分数、步数和随机序列都已恢复");
        } else if(a==UndoAll) {
            int n=game_undo_many(game,game_undo_count(game));
            tell(L"已撤销 %d 步，分数、步数和随机序列一并恢复",n);
        } else if(a==Arcade) {
            reset(Arcade,seed);
        } else reset(a==Reset?mode:a,seed);
    }
    void play(Pos a,Pos b) {
        if (phase!=Idle || help || over() || !a.valid() || !b.valid()) return;
        if (!gem_adjacent(a,b)) return;
        origin=state().board.cells;
        for(int r=0;r<N;++r) for(int c=0;c<N;++c)
            originPower[r][c]=(unsigned char)game_power(game,{r,c});
        moving={a,b};selected={};hint={};down={};
        ms=round=0;announced=-1;
        PlayResult result=game_play(game,a,b);
        if(result==GEM_NO_MEMORY) { tell(L"内存不足，本次操作未改变棋局"); return; }
        if(result==GEM_INVALID) return;
        phase=result==GEM_PLAYED?Exchange:Bounce;
        if (phase==Bounce) tell(L"没有连成三颗，宝石将回到原位，不扣步数");
        else tell(L"交换成功");
    }
    void select(Pos p) {
        if (phase!=Idle || help || over() || !p.valid()) return;
        hint={};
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
        if (a==p) select(a);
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
        if (ms<SwapMs) return;
        ms-=SwapMs;round=ms/RoundMs;ms%=RoundMs;
        if (round<game_frame_count(game)) {phase=Resolve;return;}
        phase=Idle;
        const State& s=state();
        tell(L"本步消除 %d 轮，共获得 %d 分%s",s.lastDepth,s.lastGain,
             game_rebuilt(game)?L"    棋盘已重新生成":L"    按 R 逐轮回放");
    }
};
}
