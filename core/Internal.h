#ifndef GEM_INTERNAL_H
#define GEM_INTERNAL_H
#include "Structures.h"

/* 私有实现，仅核心和独立 C 测试使用。 */
struct Game {
    State state;
    ArrayStack history;
    SeqList frames;
    GameMode mode;
    int rebuilt;
};

void grid_exchange(Grid* g, GemPos a, GemPos b);
void board_drop(Board* board, Grid* distance);
void scan(const Grid* grid, RingQueue* out);
int find_hint(const Grid* grid, GemMove* out);
void clear_round(Board* b, RingQueue* q, int depth, int score, Frame* frame);

/* 第二版白盒接口：支持特殊宝石展开与图搜索测试。 */
int clear_round_power(Board* b, RingQueue* q, int depth, int score, Frame* f,
                      GemPos spawn, int power);
int component_bfs(const Grid* g, GemPos start, RingQueue* out);
int plan_spawn(const Grid* g, GemPos a, GemPos b, GemPos* spawn);
PlayResult play_limited(Game* game, GemPos a, GemPos b, int maxRounds);
#endif
