#include "Internal.h"
#include <stdlib.h>
#include <string.h>

/* 任务书第 5 页的棋盘和可复现的 T 形样例。 */
static const Grid sample = {{
    {Red,Green,Yellow,Purple,Red,Green},
    {Green,Yellow,Purple,Red,Green,Yellow},
    {Yellow,Blue,Red,Blue,Green,Purple},
    {Purple,Red,Blue,Green,Yellow,Red},
    {Red,Green,Yellow,Purple,Red,Green},
    {Green,Yellow,Purple,Red,Green,Yellow}
}};
static const Grid cross = {{
    {2,4,1,3,4,1}, {4,2,4,4,2,5}, {1,4,3,4,1,1},
    {2,5,4,5,3,5}, {2,2,4,4,1,2}, {5,1,2,1,4,2}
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
    memset(b->power, 0, sizeof b->power);
    for (int trial = 0; trial < 32; ++trial) {
        for (int r = 0; r < GEM_N; ++r) {
            for (int c = 0; c < GEM_N; ++c) {
                int x = draw(b);
                while ((r >= 2 && cells[r-1][c] == x && cells[r-2][c] == x) ||
                       (c >= 2 && cells[r][c-1] == x && cells[r][c-2] == x))
                    x = x % 5 + 1;
                cells[r][c] = x;
            }
        }
        if (find_hint(&b->cells, NULL)) return;
    }
    b->cells = sample;
}

/* 从下向上稳定压缩每一列，空位从下到上补入新宝石。
   特殊宝石标记随原宝石一起下落，新补入的格子标记为普通。 */
void board_drop(Board* b, Grid* distance) {
    unsigned char old[GEM_N][GEM_N], now[GEM_N][GEM_N] = {0};
    memcpy(old, b->power, sizeof old);
    for (int c = 0; c < GEM_N; ++c) {
        int write = GEM_N - 1;
        for (int r = GEM_N - 1; r >= 0; --r) {
            int stone = b->cells.cell[r][c];
            if (stone == Empty) continue;
            b->cells.cell[write][c] = stone;
            distance->cell[write][c] = write - r;
            now[write][c] = old[r][c];
            --write;
        }
        for (int r = write; r >= 0; --r) {
            b->cells.cell[r][c] = draw(b);
            distance->cell[r][c] = write + 1;
        }
    }
    memcpy(b->power, now, sizeof now);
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

/* 第二版：图搜索。四邻域 BFS 找同色连通区域，返回区域大小并把格子写进 out。 */
int component_bfs(const Grid* g, GemPos start, RingQueue* out) {
    int seen[GEM_N][GEM_N] = {0};
    GemPos found[GEM_CELLS];
    GemPos work[GEM_CELLS];
    int head = 0, tail = 0, n = 0;
    if (!gem_valid(start) || g->cell[start.r][start.c] == Empty) return 0;
    int color = g->cell[start.r][start.c];
    seen[start.r][start.c] = 1;
    work[tail++] = start;
    while (head < tail) {
        GemPos p = work[head++];
        found[n++] = p;
        GemPos nb[4] = {{p.r-1,p.c},{p.r+1,p.c},{p.r,p.c-1},{p.r,p.c+1}};
        for (int i = 0; i < 4; ++i) {
            GemPos t = nb[i];
            if (gem_valid(t) && !seen[t.r][t.c] && g->cell[t.r][t.c] == color) {
                seen[t.r][t.c] = 1;
                work[tail++] = t;
            }
        }
    }
    queue_init(out, GEM_CELLS);
    for (int i = 0; i < n; ++i) enqueue(out, found[i]);
    return n;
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

/* 第二版：消除前先展开特殊宝石效果，炸弹覆盖 3×3，彩虹覆盖全盘同色。
   所有格子仍先进队列、去重后一次性清空，计分公式保持 v1 不变。 */
int clear_round_power(Board* b, RingQueue* q, int depth, int score, Frame* f,
                      GemPos spawn, int power) {
    int seen[GEM_N][GEM_N] = {0};
    int queued[GEM_N][GEM_N] = {0};
    GemPos list[GEM_CELLS];
    int n = 0;
    GemPos p;
    memset(f, 0, sizeof *f);
    f->before = b->cells;
    memcpy(f->powerBefore, b->power, sizeof b->power);
    /* 初始队列里的格子先登记为已入队：否则炸弹展开时
       会把队列里尚未处理的格子重复入队，占满容量并漏消。 */
    {
        int initial = q->count;
        for (int i = 0; i < initial; ++i) {
            GemPos t;
            if (!dequeue(q, &t)) break;
            if (gem_valid(t)) queued[t.r][t.c] = 1;
            enqueue(q, t);
        }
    }
    while (dequeue(q, &p)) {
        if (!gem_valid(p) || seen[p.r][p.c]) continue;
        seen[p.r][p.c] = 1;
        list[n++] = p;
        int pw = b->power[p.r][p.c];
        if (pw == GEM_BOMB) {
            for (int dr = -1; dr <= 1; ++dr)
                for (int dc = -1; dc <= 1; ++dc) {
                    GemPos t = {p.r+dr, p.c+dc};
                    if (gem_valid(t) && !queued[t.r][t.c] && b->cells.cell[t.r][t.c] != Empty &&
                        enqueue(q, t)) {
                        queued[t.r][t.c] = 1;
                    }
                }
        } else if (pw == GEM_RAINBOW) {
            int color = b->cells.cell[p.r][p.c];
            for (int r = 0; r < GEM_N; ++r)
                for (int c = 0; c < GEM_N; ++c)
                    if (!queued[r][c] && b->cells.cell[r][c] == color) {
                        GemPos t = {r, c};
                        if (enqueue(q, t)) queued[r][c] = 1;
                    }
        }
    }
    for (int i = 0; i < n; ++i) {
        GemPos t = list[i];
        f->marked.cell[t.r][t.c] = 1;
        b->cells.cell[t.r][t.c] = Empty;
    }
    f->count = n;
    f->points = 10 * depth * n;
    f->scoreBefore = score;
    f->scoreAfter = score + f->points;
    board_drop(b, &f->distance);
    f->after = b->cells;
    if (gem_valid(spawn) && power) b->power[spawn.r][spawn.c] = (unsigned char)power;
    memcpy(f->powerAfter, b->power, sizeof b->power);
    return f->points;
}

void clear_round(Board* b, RingQueue* q, int depth, int score, Frame* f) {
    GemPos none = {-1, -1};
    clear_round_power(b, q, depth, score, f, none, 0);
}

/* 第二版：判断四连、五连或 L/T 连通域，决定生成哪种特殊宝石。 */
static int run_length(const Grid* g, GemPos p, int vertical) {
    int color = g->cell[p.r][p.c];
    int len = 1;
    for (int sign = -1; sign <= 1; sign += 2)
        for (int k = 1; k <= GEM_N; ++k) {
            GemPos t = {p.r + sign*k*(vertical?1:0), p.c + sign*k*(vertical?0:1)};
            if (!gem_valid(t) || g->cell[t.r][t.c] != color) break;
            ++len;
        }
    return len;
}

int plan_spawn(const Grid* g, GemPos a, GemPos b, GemPos* spawn) {
    GemPos seeds[2] = {a, b};
    spawn->r = -1; spawn->c = -1;
    /* 三遍扫描确定优先级：五连 > 四连 > L/T。
       必须在两个端点都看完五连之后再判四连，
       否则端点 a 的四连会挡住端点 b 的五连。 */
    for (int i = 0; i < 2; ++i) {
        GemPos s = seeds[i];
        if (!gem_valid(s)) continue;
        int h = run_length(g, s, 0), v = run_length(g, s, 1);
        if (h >= 5 || v >= 5) { *spawn = s; return GEM_RAINBOW; }
    }
    for (int i = 0; i < 2; ++i) {
        GemPos s = seeds[i];
        if (!gem_valid(s)) continue;
        int h = run_length(g, s, 0), v = run_length(g, s, 1);
        if (h >= 4 || v >= 4) { *spawn = s; return GEM_BOMB; }
    }
    for (int i = 0; i < 2; ++i) {
        GemPos s = seeds[i];
        if (!gem_valid(s)) continue;
        RingQueue comp;
        if (component_bfs(g, s, &comp) >= 5) {
            int minr = GEM_N, maxr = -1, minc = GEM_N, maxc = -1;
            GemPos p;
            while (dequeue(&comp, &p)) {
                if (p.r < minr) minr = p.r;
                if (p.r > maxr) maxr = p.r;
                if (p.c < minc) minc = p.c;
                if (p.c > maxc) maxc = p.c;
            }
            if (maxr > minr && maxc > minc) { *spawn = s; return GEM_BOMB; }
        }
    }
    return GEM_NONE;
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

void game_start(Game* game, GameMode mode, uint32_t seed) {
    State* s = &game->state;
    memset(s, 0, sizeof *s);
    game->history.used = 0;
    list_free(&game->frames);
    game->mode = mode;
    game->rebuilt = 0;
    s->left = GEM_STEPS;
    if (mode == GEM_CASCADE) {
        s->board.seed = 10;
        s->board.cells = sample;
    } else if (mode == GEM_CROSS) {
        s->board.seed = 1;
        s->board.cells = cross;
    } else {
        s->board.seed = seed ? seed : 1;
        reset_board(&s->board);
    }
}

GameStatus game_status(const Game* g) {
    if (g->state.score >= GEM_TARGET) return GEM_WON;
    return g->state.left ? GEM_RUNNING : GEM_LOST;
}

int game_hint(const Game* g, GemMove* out) {
    if (!out || game_status(g) != GEM_RUNNING) return 0;
    if (!game_can_undo(g) && (g->mode == GEM_CROSS || g->mode == GEM_CASCADE)) {
        int r = g->mode == GEM_CROSS ? 1 : 2;
        GemMove demo = {{r,2},{r+1,2}};
        *out = demo;
        return 1;
    }
    return find_hint(&g->state.board.cells, out);
}

/* 整个回合先在副本中计算。无效交换或内存分配失败都不改变原局和旧回放。 */
PlayResult play_limited(Game* g, GemPos a, GemPos b, int maxRounds) {
    if (maxRounds < 1 || maxRounds > GEM_LIMIT || game_status(g) != GEM_RUNNING ||
        !gem_adjacent(a,b)) return GEM_INVALID;
    State next = g->state;
    grid_exchange(&next.board.cells, a, b);
    RingQueue pending;
    scan(&next.board.cells, &pending);
    if (!pending.count) return GEM_NO_MATCH;

    GemPos spawn = {-1, -1};
    int power = g->mode == GEM_ARCADE ? plan_spawn(&next.board.cells, a, b, &spawn) : GEM_NONE;
    SeqList frames = {0};
    --next.left;
    while (pending.count && frames.used < maxRounds) {
        Frame f;
        clear_round_power(&next.board, &pending, frames.used+1, next.score, &f, spawn, power);
        spawn.r = -1; spawn.c = -1; power = GEM_NONE;  /* 特殊宝石只在第一轮的消除处生成 */
        if (!list_append(&frames, &f)) {
            list_free(&frames);
            return GEM_NO_MEMORY;
        }
        next.score = f.scoreAfter;
        scan(&next.board.cells, &pending);
    }
    next.lastDepth = frames.used;
    next.lastGain = next.score - g->state.score;
    int rebuild = pending.count || !find_hint(&next.board.cells, NULL);
    if (rebuild) reset_board(&next.board);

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

PlayResult game_play(Game* g, GemPos a, GemPos b) {
    return play_limited(g, a, b, GEM_LIMIT);
}

int game_undo_many(Game* g, int steps) {
    int n = 0;
    if (!g || steps <= 0) return 0;
    while (n < steps && stack_pop(&g->history, &g->state)) ++n;
    if (n) {
        list_free(&g->frames);
        g->rebuilt = 0;
    }
    return n;
}

int game_undo(Game* g) { return game_undo_many(g, 1) ? 1 : 0; }

int game_undo_count(const Game* g) { return g ? g->history.used : 0; }

int game_power(const Game* g, GemPos p) {
    return (g && gem_valid(p)) ? g->state.board.power[p.r][p.c] : GEM_NONE;
}

int game_can_undo(const Game* g) { return g->history.used != 0; }
int game_rebuilt(const Game* g) { return g->rebuilt; }
const State* game_state(const Game* g) { return &g->state; }
int game_frame_count(const Game* g) { return g->frames.used; }
const Frame* game_frame(const Game* g, int index) {
    if (index < 0 || index >= g->frames.used) return NULL;
    return &g->frames.data[index];
}
