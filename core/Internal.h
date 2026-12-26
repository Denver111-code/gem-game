#ifndef GEM_INTERNAL_H
#define GEM_INTERNAL_H
#include "Structures.h"

/* 私有实现，仅核心和独立 C 测试可用。 */
struct Game {
    State state;
    ArrayStack history;
    SeqList frames;
    GameMode mode;
    int rebuilt;
};

extern const Grid lab; /* 练习局与随机建盘的保底盘 */
void grid_exchange(Grid* g, GemPos a, GemPos b);
void board_drop(Board* board, Grid* distance);
typedef struct {
    Grid marked, born;
    int count, effects, triggers, created;
} RoundPlan;
int has_crystals(GameMode mode);
void plan_round(const State* s, GameMode mode, GemPos a, GemPos b, int burst, RoundPlan* plan);
int crystal_hint(const State* s, GameMode mode, GemMove* out, int wantBirth);
void scan(const Grid* grid, RingQueue* out);
int find_hint(const Grid* grid, GemMove* out);
void clear_round(Board* board, RingQueue* q, int depth, int score, Frame* frame);
PlayResult play_limited(Game* game, GemPos a, GemPos b, int maxRounds);
#endif
