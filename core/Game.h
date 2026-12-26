#ifndef GEM_GAME_H
#define GEM_GAME_H
#include <stdint.h>

/* 公共 C 接口。UI 不依赖容器内部布局。坐标下标从 0 开始。 */
#ifdef __cplusplus
extern "C" {
#endif

enum { GEM_N = 8, GEM_BURST_CELLS = 2*GEM_N-1, GEM_STEPS = 20, GEM_TARGET = 1000, GEM_LIMIT = 64 };
typedef enum { Empty, Red, Green, Yellow, Purple, Blue } Stone;
typedef enum { GEM_CLASSIC, GEM_CASCADE, GEM_CROSS, GEM_STARS, GEM_FROST, GEM_SUMMIT, GEM_DAILY, GEM_CRYSTAL, GEM_LAB } GameMode;
typedef enum { GEM_PLAYED, GEM_NO_MATCH, GEM_INVALID, GEM_NO_MEMORY } PlayResult;
typedef enum { GEM_RUNNING, GEM_WON, GEM_LOST, GEM_COMPLETE } GameStatus;

/* 水晶保留宝石原色，功能单独存储。可以随宝石一起交换、下落、撤销。 */
typedef enum { CR_NONE, CR_ROW, CR_COL, CR_BLAST, CR_PRISM } Crystal;
enum { GEM_CHARGE = 15, POWER_LINE=1, POWER_COLOR=2, POWER_AREA=4, POWER_BURST=8, POWER_ALL=16 };
typedef struct { int r, c; } GemPos;
typedef struct { GemPos a, b; } GemMove;
typedef struct { int cell[GEM_N][GEM_N]; } Grid;
typedef struct { Grid cells; uint32_t seed; } Board;
typedef struct {
    Board board;
    int score, left, lastDepth, lastGain;
    Grid crystal;
    Grid ice; /* 冰层固定在格子上，不跟宝石下落 */
    int progress, goal, charge;
} State;
typedef struct {
    Grid before, after, distance, marked;
    int count, points, scoreBefore, scoreAfter;
    Grid iceBefore, iceAfter;
    int progressBefore, progressAfter, chargeBefore, chargeAfter;
    Grid crystalBefore, crystalAfter;
    Grid born; /* 合成位置采用下落前的坐标。新水晶从下一轮起可被触发。 */
    int effects, triggers;
} Frame;

/* 由 C 端创建、释放。创建成功后可反复调用 game_start。 */
typedef struct Game Game;
Game* game_create(void);
void game_destroy(Game* game);
void game_start(Game* game, GameMode mode, uint32_t seed);
PlayResult game_play(Game* game, GemPos a, GemPos b);
PlayResult game_burst(Game* game, GemPos target);
/* 只读预览。返回直接命中的格数，排除后续随机补落。 */
int game_preview(const Game* game, GemPos a, GemPos b, Grid* marked);
/* 星爆只读预览，复用核心第一轮范围计算，含命中水晶的连锁扩展。 */
int game_burst_preview(const Game* game, GemPos target, Grid* marked);
int game_power_mode(const Game* game);
int game_rating(const Game* game);
/* 关卡从 0 开始。只有连续通关记录可以解锁后面的关卡。 */
int game_stage_open(int stage, const int ratings[3]);
int game_can_burst(const Game* game);
int game_undo(Game* game);
int game_can_undo(const Game* game);
GameStatus game_status(const Game* game);
int game_rebuilt(const Game* game);
int game_hint(const Game* game, GemMove* out);
int gem_valid(GemPos pos);
int gem_adjacent(GemPos a, GemPos b);

/* 返回只读借用指针。开始新局、交换、撤销或销毁前，调用者必须结束借用。 */
const State* game_state(const Game* game);
int game_frame_count(const Game* game);
const Frame* game_frame(const Game* game, int index);

#ifdef __cplusplus
}
#endif
#endif
