#ifndef GEM_GAME_H
#define GEM_GAME_H
#include <stdint.h>

/* 公共 C 接口。UI 不依赖容器内部布局。坐标下标从 0 开始。 */
#ifdef __cplusplus
extern "C" {
#endif

enum { GEM_N = 6, GEM_STEPS = 20, GEM_TARGET = 1000, GEM_LIMIT = 64 };
typedef enum { Empty, Red, Green, Yellow, Purple, Blue } Stone;
/* GEM_ARCADE 是第二版扩展模式：四连/五连/LT 形会生成特殊宝石。 */
typedef enum { GEM_CLASSIC, GEM_CASCADE, GEM_CROSS, GEM_ARCADE } GameMode;
typedef enum { GEM_NONE = 0, GEM_BOMB = 1, GEM_RAINBOW = 2 } GemPower;
typedef enum { GEM_PLAYED, GEM_NO_MATCH, GEM_INVALID, GEM_NO_MEMORY } PlayResult;
typedef enum { GEM_RUNNING, GEM_WON, GEM_LOST } GameStatus;

typedef struct { int r, c; } GemPos;
typedef struct { GemPos a, b; } GemMove;
typedef struct { int cell[GEM_N][GEM_N]; } Grid;
/* power 与 cells 平行：0 普通，1 炸弹，2 彩虹。颜色仍然存在 cell 里。 */
typedef struct { Grid cells; uint32_t seed; unsigned char power[GEM_N][GEM_N]; } Board;
typedef struct {
    Board board;
    int score, left, lastDepth, lastGain;
} State;
typedef struct {
    Grid before, after, distance, marked;
    /* 与 before/after 对应的特殊宝石标记，供动画和回放阶段绘制圆环。 */
    unsigned char powerBefore[GEM_N][GEM_N];
    unsigned char powerAfter[GEM_N][GEM_N];
    int count, points, scoreBefore, scoreAfter;
} Frame;

/* 由 C 端创建、释放。创建成功后可反复调用 game_start。 */
typedef struct Game Game;
Game* game_create(void);
void game_destroy(Game* game);
void game_start(Game* game, GameMode mode, uint32_t seed);
PlayResult game_play(Game* game, GemPos a, GemPos b);
int game_undo(Game* game);
int game_can_undo(const Game* game);
GameStatus game_status(const Game* game);
int game_rebuilt(const Game* game);
int game_hint(const Game* game, GemMove* out);
int gem_valid(GemPos pos);
int gem_adjacent(GemPos a, GemPos b);

/* 第二版：多步撤销，返回实际撤销的步数（不会超过 history 深度）。 */
int game_undo_many(Game* game, int steps);
int game_undo_count(const Game* game);
/* 第二版：只读查询某格的特殊宝石类型，供界面绘制。 */
int game_power(const Game* game, GemPos pos);

/* 返回只读借用指针。开始新局、交换、撤销或销毁前，调用者必须结束借用。 */
const State* game_state(const Game* game);
int game_frame_count(const Game* game);
const Frame* game_frame(const Game* game, int index);

#ifdef __cplusplus
}
#endif
#endif
