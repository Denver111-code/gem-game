#include "Internal.h"
#include <stdlib.h>
#include <string.h>

/* 任务书第 5 页的棋盘和可复现的 T 形样例，扩展为 8×8 后前 6×6 保持不变。 */
static const Grid sample = {{
    {Red,Green,Yellow,Purple,Red,Green,Purple,Red},
    {Green,Yellow,Purple,Red,Green,Yellow,Yellow,Green},
    {Yellow,Blue,Red,Blue,Green,Purple,Yellow,Green},
    {Purple,Red,Blue,Green,Yellow,Red,Red,Yellow},
    {Red,Green,Yellow,Purple,Red,Green,Blue,Yellow},
    {Green,Yellow,Purple,Red,Green,Yellow,Red,Purple},
    {Blue,Green,Blue,Green,Yellow,Purple,Yellow,Purple},
    {Green,Purple,Red,Blue,Green,Purple,Green,Blue}
}};
static const Grid cross = {{
    {2,4,1,3,4,1,4,1},
    {4,2,4,4,2,5,3,2},
    {1,4,3,4,1,1,3,2},
    {2,5,4,5,3,5,1,3},
    {2,2,4,4,1,2,5,3},
    {5,1,2,1,4,2,1,4},
    {5,2,5,2,3,4,3,4},
    {2,4,1,5,2,4,2,5}
}};
/* 练习局的提示步固定为 (3,0)-(3,1)，棋盘也固定，避免建盘规则变化影响教学。
   同时作为随机建盘 64 次失败后的保底盘：无初始匹配，且存在一步合成水晶。 */
const Grid lab = {{
    {1,2,3,1,5,2,3,3},
    {4,5,5,4,5,3,3,1},
    {4,3,4,1,1,2,1,5},
    {2,4,2,5,5,4,5,3},
    {4,1,3,4,4,5,2,1},
    {4,3,3,2,4,3,3,5},
    {1,2,1,4,3,5,5,3},
    {5,3,5,2,4,2,3,1}
}};

int gem_valid(GemPos p) {
    return p.r >= 0 && p.r < GEM_N && p.c >= 0 && p.c < GEM_N;
}

int gem_adjacent(GemPos a, GemPos b) {
    return gem_valid(a) && gem_valid(b) && abs(a.r-b.r) + abs(a.c-b.c) == 1;
}

void grid_exchange(Grid* g, GemPos a, GemPos b) {
    int tmp = g->cell[a.r][a.c];
    g->cell[a.r][a.c] = g->cell[b.r][b.c];
    g->cell[b.r][b.c] = tmp;
}

/* 随机状态跟着棋盘入栈，撤销后再走同一步能生成相同的宝石。 */
static int draw(Board* b) {
    b->seed ^= b->seed << 13;
    b->seed ^= b->seed >> 17;
    b->seed ^= b->seed << 5;
    return 1 + (int)(b->seed % 5);
}

static void reset_board(Board* b) {
    int (*cells)[GEM_N] = b->cells.cell;
    for (int trial = 0; trial < 32; ++trial) {
        for (int r = 0; r < GEM_N; ++r) {
            for (int c = 0; c < GEM_N; ++c) {
                int x = draw(b);
                /* 撞色时重抽，避免顺延让某些颜色出现概率偏高。 */
                while ((r >= 2 && cells[r-1][c] == x && cells[r-2][c] == x) ||
                       (c >= 2 && cells[r][c-1] == x && cells[r][c-2] == x))
                    x = draw(b);
                cells[r][c] = x;
            }
        }
        if (find_hint(&b->cells, NULL)) return;
    }
    b->cells = sample;
}

/* 从下向上稳定压缩每一列，空位从下到上补入新宝石。 */
void board_drop(Board* b, Grid* distance) {
    for (int c = 0; c < GEM_N; ++c) {
        int write = GEM_N - 1;
        for (int r = GEM_N - 1; r >= 0; --r) {
            int stone = b->cells.cell[r][c];
            if (stone == Empty) continue;
            b->cells.cell[write][c] = stone;
            distance->cell[write][c] = write - r;
            --write;
        }
        for (int r = write; r >= 0; --r) {
            b->cells.cell[r][c] = draw(b);
            distance->cell[r][c] = write + 1;
        }
    }
}

static GemPos locate(int vertical, int line, int offset) {
    GemPos p = {vertical ? offset : line, vertical ? line : offset};
    return p;
}

/* 横向和纵向各扫描一次最大同色段。共享 seen，交点最多入队一次。 */
void scan(const Grid* g, RingQueue* q) {
    int seen[GEM_N][GEM_N] = {0};
    queue_init(q, GEM_CELLS);
    for (int vertical = 0; vertical < 2; ++vertical) {
        for (int line = 0; line < GEM_N; ++line) {
            int start = 0;
            while (start < GEM_N) {
                GemPos first = locate(vertical, line, start);
                int color = g->cell[first.r][first.c];
                int end = start + 1;
                while (end < GEM_N) {
                    GemPos p = locate(vertical, line, end);
                    if (g->cell[p.r][p.c] != color) break;
                    ++end;
                }
                if (color != Empty && end - start >= 3) {
                    for (int k = start; k < end; ++k) {
                        GemPos p = locate(vertical, line, k);
                        if (seen[p.r][p.c]) continue;
                        seen[p.r][p.c] = 1;
                        enqueue(q, p);
                    }
                }
                start = end;
            }
        }
    }
}

/* 输入是已经稳定且填满的棋盘，交换后的新连线必经过一个交换端点。 */
static int match_at(const Grid* g, GemPos p) {
    for (int axis = 0; axis < 2; ++axis) {
        int len = 1;
        for (int sign = -1; sign <= 1; sign += 2) {
            for (int k = 1; k <= 2; ++k) {
                GemPos t = {p.r + sign*k*(1-axis), p.c + sign*k*axis};
                if (!gem_valid(t) || g->cell[t.r][t.c] != g->cell[p.r][p.c]) break;
                ++len;
            }
        }
        if (len >= 3) return 1;
    }
    return 0;
}

int find_hint(const Grid* board, GemMove* out) {
    Grid trial = *board;
    for (int r = 0; r < GEM_N; ++r) {
        for (int c = 0; c < GEM_N; ++c) {
            GemPos a = {r,c};
            GemPos choices[2] = {{r+1,c},{r,c+1}};
            for (int i = 0; i < 2; ++i) {
                GemPos b = choices[i];
                if (!gem_valid(b)) continue;
                grid_exchange(&trial, a, b);
                if (match_at(&trial, a) || match_at(&trial, b)) {
                    if (out) { out->a = a; out->b = b; }
                    return 1;
                }
                grid_exchange(&trial, a, b);
            }
        }
    }
    return 0;
}

void clear_round(Board* b, RingQueue* q, int depth, int score, Frame* f) {
    GemPos p;
    memset(f, 0, sizeof *f);
    f->before = b->cells;
    while (dequeue(q, &p)) {
        f->marked.cell[p.r][p.c] = 1;
        b->cells.cell[p.r][p.c] = Empty;
        ++f->count;
    }
    f->points = 10 * depth * f->count;
    f->scoreBefore = score;
    f->scoreAfter = score + f->points;
    board_drop(b, &f->distance);
    f->after = b->cells;
}

Game* game_create(void) {
    Game* game = calloc(1, sizeof *game);
    if (game) game_start(game, GEM_CLASSIC, 1);
    return game;
}

void game_destroy(Game* game) {
    if (!game) return;
    list_free(&game->frames);
    free(game);
}

static const GemPos noCell={-1,-1};

/* 开局没有自动消除，优先挑选一步就能合成水晶的布局。 */
static void fresh_layout(State* s, GameMode mode) {
    memset(&s->crystal,0,sizeof s->crystal);
    if(!has_crystals(mode)) {reset_board(&s->board);return;}
    for(int i=0;i<64;++i) {
        RoundPlan plan;
        reset_board(&s->board);
        plan_round(s,mode,noCell,noCell,0,&plan);
        if(!plan.count && crystal_hint(s,mode,NULL,1)) return;
    }
    s->board.cells=lab;
}

void game_start(Game* game, GameMode mode, uint32_t seed) {
    State* s = &game->state;
    memset(s, 0, sizeof *s);
    game->history.used = 0;
    list_free(&game->frames);
    game->mode = mode;
    game->rebuilt = 0;
    s->left = GEM_STEPS;
    s->goal = GEM_TARGET;
    if (mode == GEM_STARS) { s->left = 10; s->goal = 22; }
    if (mode == GEM_FROST) {
        s->left = 11;
        const GemPos frozen[] = {{0,1},{0,6},{1,3},{1,7},{2,1},{2,5},{3,3},
                                 {3,6},{4,4},{5,0},{6,2},{6,7},{7,1},{7,4}};
        s->goal = (int)(sizeof frozen/sizeof frozen[0]);
        for (int i=0; i<s->goal; ++i) s->ice.cell[frozen[i].r][frozen[i].c]=1;
    }
    if (mode == GEM_SUMMIT) { s->left = 14; s->goal = 2600; }
    if (mode == GEM_DAILY)  { s->left = 15; s->goal = 0; }
    if (game_power_mode(game)) s->charge = 6;
    if (mode == GEM_CASCADE) {
        s->board.seed = 10;
        s->board.cells = sample;
    } else if (mode == GEM_CROSS) {
        s->board.seed = 1;
        s->board.cells = cross;
    } else if(mode==GEM_LAB) {
        s->board.seed = 17u;
        s->board.cells = lab;
        s->crystal.cell[1][1]=CR_ROW;
        s->crystal.cell[2][6]=CR_COL;
        s->crystal.cell[6][2]=CR_BLAST;
        s->crystal.cell[6][6]=CR_PRISM;
    } else {
        s->board.seed = seed ? seed : 1u;
        fresh_layout(s,mode);
    }
}

GameStatus game_status(const Game* g) {
    if (g->mode == GEM_DAILY) return g->state.left ? GEM_RUNNING : GEM_COMPLETE;
    int collected = g->mode==GEM_STARS || g->mode==GEM_FROST;
    if ((collected ? g->state.progress : g->state.score) >= g->state.goal) return GEM_WON;
    return g->state.left ? GEM_RUNNING : GEM_LOST;
}

int game_stage_open(int stage, const int ratings[3]) {
    if (!ratings || stage < 0 || stage >= 3) return 0;
    for (int i = 0; i < stage; ++i)
        if (ratings[i] < 1 || ratings[i] > 3) return 0;
    return 1;
}

/* 三个关卡的评级按实际步数确定，未通关为 0 星。 */
int game_rating(const Game* g) {
    if(game_status(g)!=GEM_WON) return 0;
    int left=g->state.left;
    switch(g->mode) {
    case GEM_STARS:  return 1+(left>=3)+(left>=5);
    case GEM_FROST:  return 1+(left>=3)+(left>=5);
    case GEM_SUMMIT: return 1+(left>=3)+(left>=6);
    default: return 0;
    }
}

int game_power_mode(const Game* g) {
    return g->mode==GEM_STARS || g->mode==GEM_FROST || g->mode==GEM_SUMMIT || g->mode==GEM_DAILY;
}
int game_can_burst(const Game* g) {
    return game_power_mode(g) && game_status(g)==GEM_RUNNING && g->state.charge>=GEM_CHARGE;
}

int game_hint(const Game* g, GemMove* out) {
    if (!out || game_status(g) != GEM_RUNNING) return 0;
    if (g->mode==GEM_LAB && !game_can_undo(g)) {
        GemMove makePrism={{3,0},{3,1}};
        *out=makePrism;
        return 1;
    }
    if (!game_can_undo(g) && (g->mode == GEM_CASCADE || g->mode == GEM_CROSS)) {
        int r = g->mode == GEM_CROSS ? 1 : 2;
        GemMove demo = {{r,2},{r+1,2}};
        *out = demo;
        return 1;
    }
    if (has_crystals(g->mode)) return crystal_hint(&g->state,g->mode,out,0);
    return find_hint(&g->state.board.cells, out);
}

/* 整个回合先在副本中计算。无效交换或内存分配失败都不改变原局和旧回放。 */
static PlayResult resolve(Game* g, GemPos a, GemPos b, int maxRounds, int burst) {
    if (maxRounds < 1 || maxRounds > GEM_LIMIT || game_status(g) != GEM_RUNNING ||
        (burst ? !gem_valid(a) || !game_can_burst(g) : !gem_adjacent(a,b))) return GEM_INVALID;
    State next = g->state;
    if (!burst) {
        grid_exchange(&next.board.cells,a,b);
        grid_exchange(&next.crystal,a,b);
    }
    RoundPlan plan;
    plan_round(&next,g->mode,a,b,burst,&plan);
    if(!plan.count) return GEM_NO_MATCH;

    SeqList frames = {0};
    --next.left;
    while (plan.count && frames.used < maxRounds) {
        Frame f={0};
        int manual = burst && frames.used==0;
        f.effects=plan.effects;
        f.triggers=plan.triggers;
        f.before=next.board.cells;
        f.crystalBefore=next.crystal;
        f.born=plan.born;
        f.marked=plan.marked;
        f.count=plan.count;
        f.points=f.count*10*(frames.used+1);
        f.scoreBefore=next.score;
        f.scoreAfter=next.score+f.points;
        /* 原宝石计分一次，合成点替换为同色水晶，然后一起稳定压缩。 */
        for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c) {
            if(!f.marked.cell[r][c]) continue;
            next.crystal.cell[r][c]=f.born.cell[r][c];
            if(!f.born.cell[r][c]) next.board.cells.cell[r][c]=Empty;
        }
        board_drop(&next.board,&f.distance);
        for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c) {
            int from=r-f.distance.cell[r][c];
            if(from>=0) f.crystalAfter.cell[r][c]=next.crystal.cell[from][c];
        }
        next.crystal=f.crystalAfter;
        f.after=next.board.cells;
        f.iceBefore=next.ice;
        f.progressBefore=next.progress;
        f.chargeBefore=next.charge;
        if(game_power_mode(g)) {
            for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c) {
                if(!f.marked.cell[r][c]) continue;
                if(g->mode==GEM_STARS && f.before.cell[r][c]==Yellow) ++next.progress;
                if(next.ice.cell[r][c]) {next.ice.cell[r][c]=0; ++next.progress;}
            }
            /* 主动星爆直接清出的整行整列不自充；同轮被命中的水晶连带清除的格子仍照常蓄能。 */
            int gain = manual ? (f.count > GEM_BURST_CELLS ? f.count - GEM_BURST_CELLS : 0) : f.count;
            next.charge = (manual ? 0 : next.charge) + gain;
            if(next.charge>GEM_CHARGE) next.charge=GEM_CHARGE;
        }
        f.chargeAfter=next.charge;
        f.progressAfter=next.progress;
        f.iceAfter=next.ice;
        if (!list_append(&frames, &f)) {
            list_free(&frames);
            return GEM_NO_MEMORY;
        }
        next.score = f.scoreAfter;
        plan_round(&next,g->mode,noCell,noCell,0,&plan);
    }
    next.lastDepth = frames.used;
    next.lastGain = next.score - g->state.score;
    int rebuild=plan.count || !(has_crystals(g->mode)?crystal_hint(&next,g->mode,NULL,0):
                                find_hint(&next.board.cells,NULL));
    if (rebuild) fresh_layout(&next,g->mode);

    if (!stack_push(&g->history, &g->state)) {
        list_free(&frames);
        return GEM_INVALID;
    }
    list_free(&g->frames);
    g->frames = frames;  /* 新表的所有权交给游戏对象 */
    g->state = next;
    g->rebuilt = rebuild;
    return GEM_PLAYED;
}

PlayResult game_burst(Game* g, GemPos target) {
    return resolve(g,target,target,GEM_LIMIT,1);
}

PlayResult play_limited(Game* g, GemPos a, GemPos b, int maxRounds) {
    return resolve(g,a,b,maxRounds,0);
}

PlayResult game_play(Game* g, GemPos a, GemPos b) {
    return play_limited(g, a, b, GEM_LIMIT);
}

int game_undo(Game* g) {
    if (!stack_pop(&g->history, &g->state)) return 0;
    list_free(&g->frames);
    g->rebuilt = 0;
    return 1;
}

int game_can_undo(const Game* g) { return g->history.used != 0; }
int game_rebuilt(const Game* g) { return g->rebuilt; }
const State* game_state(const Game* g) { return &g->state; }
int game_frame_count(const Game* g) { return g->frames.used; }
const Frame* game_frame(const Game* g, int index) {
    if (index < 0 || index >= g->frames.used) return NULL;
    return &g->frames.data[index];
}
