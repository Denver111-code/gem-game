#include "Internal.h"
#include <string.h>

/* 课堂上的两种固定例题和原始三消接口仍使用基础规则。 */
int has_crystals(GameMode mode) {
    return mode==GEM_CRYSTAL || mode==GEM_LAB || mode==GEM_DAILY ||
           mode==GEM_STARS || mode==GEM_FROST || mode==GEM_SUMMIT;
}

static int equal(GemPos a,GemPos b) {return a.r==b.r && a.c==b.c;}
static int contains(const Grid* g,GemPos p) {
    return gem_valid(p) && g->cell[p.r][p.c]!=0;
}
static void mark(RoundPlan* plan,int r,int c) {
    if(r<0 || c<0 || r>=GEM_N || c>=GEM_N || plan->marked.cell[r][c]) return;
    plan->marked.cell[r][c]=1;
    ++plan->count;
}

/* 对已有的横竖连线补充 2×2 方块。每个同色连通块最多留下一个水晶。 */
static void groups(const State* s,GemPos a,GemPos b,RoundPlan* plan) {
    const Grid* cells=&s->board.cells;
    for(int r=0;r<GEM_N-1;++r) for(int c=0;c<GEM_N-1;++c) {
        int k=cells->cell[r][c];
        if(k && k==cells->cell[r+1][c] && k==cells->cell[r][c+1] && k==cells->cell[r+1][c+1]) {
            mark(plan,r,c);mark(plan,r+1,c);mark(plan,r,c+1);mark(plan,r+1,c+1);
        }
    }
    if(plan->count<4) return;
    static const int dr[4]={1,-1,0,0}, dc[4]={0,0,1,-1};
    Grid seen={0};
    for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c) {
        if(!plan->marked.cell[r][c] || seen.cell[r][c]) continue;
        RingQueue q;
        GemPos p={r,c}, anchor={-1,-1};
        int color=cells->cell[r][c],size=0,best=-1,longest=0;
        int r0=r,r1=r,c0=c,c1=c;
        queue_init(&q,GEM_CELLS);
        enqueue(&q,p);
        seen.cell[r][c]=1;
        while(dequeue(&q,&p)) {
            ++size;
            if(p.r<r0) r0=p.r;
            if(p.r>r1) r1=p.r;
            if(p.c<c0) c0=p.c;
            if(p.c>c1) c1=p.c;
            int neighbors=0;
            for(int d=0;d<4;++d) {
                GemPos n={p.r+dr[d],p.c+dc[d]};
                if(!contains(&plan->marked,n) || cells->cell[n.r][n.c]!=color) continue;
                ++neighbors;
                if(seen.cell[n.r][n.c]) continue;
                seen.cell[n.r][n.c]=1;
                enqueue(&q,n);
            }
            for(int axis=0;axis<2;++axis) {
                int len=1;
                for(;;) {
                    GemPos n={p.r+len*axis,p.c+len*(1-axis)};
                    if(!contains(&plan->marked,n) || cells->cell[n.r][n.c]!=color) break;
                    ++len;
                }
                if(len>longest) longest=len;
            }
            /* 交换落点优先，自动连消优先靠近交点。 */
            int rank=(equal(p,b)?20:equal(p,a)?10:0)+neighbors;
            if(!contains(&s->crystal,p) && rank>best) {anchor=p;best=rank;}
        }
        if(size<4 || best<0) continue;
        int kind=longest>=5?CR_PRISM:r0==r1?CR_ROW:c0==c1?CR_COL:CR_BLAST;
        plan->born.cell[anchor.r][anchor.c]=kind;
        ++plan->created;
    }
}

/* 扩展只读取本轮开始时的水晶。标记命中与触发分开去重，
   两颗互相波及的水晶也只各触发一次。 */
static void trigger(const State* s,GemPos p,GemPos a,GemPos b,RoundPlan* plan) {
    int kind=s->crystal.cell[p.r][p.c];
    ++plan->triggers;
    if(kind==CR_ROW || kind==CR_COL) {
        plan->effects|=POWER_LINE;
        for(int i=0;i<GEM_N;++i) mark(plan,kind==CR_ROW?p.r:i,kind==CR_COL?p.c:i);
    } else if(kind==CR_BLAST) {
        plan->effects|=POWER_AREA;
        for(int r=p.r-1;r<=p.r+1;++r) for(int c=p.c-1;c<=p.c+1;++c) mark(plan,r,c);
    } else if(kind==CR_PRISM) {
        GemPos target=equal(p,a)?b:equal(p,b)?a:p;
        int color=s->board.cells.cell[target.r][target.c];
        int all=!equal(target,p) && s->crystal.cell[target.r][target.c]==CR_PRISM;
        plan->effects|=all?POWER_ALL:POWER_COLOR;
        for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c)
            if(all || s->board.cells.cell[r][c]==color) mark(plan,r,c);
    }
}

void plan_round(const State* s,GameMode mode,GemPos a,GemPos b,int burst,RoundPlan* plan) {
    memset(plan,0,sizeof *plan);
    GemPos p;
    RingQueue queue;
    int enhanced=has_crystals(mode);
    if(burst) {
        plan->effects=POWER_BURST;
        /* 十字星爆清除目标所在整行和整列，8×8 下直接命中 15 格。 */
        for(int i=0;i<GEM_N;++i) { mark(plan,a.r,i); mark(plan,i,a.c); }
    } else {
        scan(&s->board.cells,&queue);
        while(dequeue(&queue,&p)) mark(plan,p.r,p.c);
        if(!enhanced) return;
        groups(s,a,b,plan);
        if(contains(&s->crystal,a)) mark(plan,a.r,a.c);
        if(contains(&s->crystal,b)) mark(plan,b.r,b.c);
    }
    if(!plan->count) return;
    Grid queued={0};
    queue_init(&queue,GEM_CELLS);
    for(;;) {
        for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c) {
            if(!s->crystal.cell[r][c] || !plan->marked.cell[r][c] || queued.cell[r][c]) continue;
            GemPos hit={r,c};
            queued.cell[r][c]=1;
            enqueue(&queue,hit);
        }
        if(!dequeue(&queue,&p)) break;
        trigger(s,p,a,b,plan);
    }
}

static void trial(const State* s,GameMode mode,GemPos a,GemPos b,RoundPlan* plan,State* next) {
    *next=*s;
    grid_exchange(&next->board.cells,a,b);
    grid_exchange(&next->crystal,a,b);
    plan_round(next,mode,a,b,0,plan);
}

int game_preview(const Game* game,GemPos a,GemPos b,Grid* marked) {
    if(!marked) return 0;
    memset(marked,0,sizeof *marked);
    if(!gem_adjacent(a,b) || game_status(game)!=GEM_RUNNING) return 0;
    RoundPlan plan;
    State next;
    trial(&game->state,game->mode,a,b,&plan,&next);
    *marked=plan.marked;
    return plan.count;
}

int game_burst_preview(const Game* game,GemPos target,Grid* marked) {
    if(!marked) return 0;
    memset(marked,0,sizeof *marked);
    if(!game_can_burst(game) || !gem_valid(target)) return 0;
    RoundPlan plan;
    plan_round(&game->state,game->mode,target,target,1,&plan);
    *marked=plan.marked;
    return plan.count;
}

/* 使用与真实操作相同的第一轮，不预测随机补落。 */
int crystal_hint(const State* s,GameMode mode,GemMove* out,int wantBirth) {
    int best=0;
    for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c) {
        GemPos a={r,c}, pair[2]={{r+1,c},{r,c+1}};
        for(int i=0;i<2;++i) {
            GemPos b=pair[i];
            if(!gem_valid(b)) continue;
            State next;
            RoundPlan plan;
            trial(s,mode,a,b,&plan,&next);
            if(!plan.count || (wantBirth && !plan.created)) continue;
            if(!out) return 1;
            int value=plan.count+plan.created*4;
            for(int y=0;y<GEM_N;++y) for(int x=0;x<GEM_N;++x) {
                if(!plan.marked.cell[y][x]) continue;
                if(mode==GEM_STARS && next.board.cells.cell[y][x]==Yellow) value+=64;
                if(s->ice.cell[y][x]) value+=64;
            }
            if(value>best) {best=value;out->a=a;out->b=b;}
        }
    }
    return best>0;
}
