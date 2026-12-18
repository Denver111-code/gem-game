#ifndef GEM_GAME_H
#define GEM_GAME_H
#include <stdint.h>

/* 公共 C 接口。UI 不依赖容器内部布局。坐标下标从 0 开始。 */
#ifdef __cplusplus
extern "C" {
#endif

enum { GEM_N = 6, GEM_STEPS = 20, GEM_TARGET = 1000, GEM_LIMIT = 64 };
typedef enum { Empty, Red, Green, Yellow, Purple, Blue } Stone;
typedef enum { GEM_CLASSIC, GEM_CASCADE, GEM_CROSS } GameMode;
typedef enum { GEM_PLAYED, GEM_NO_MATCH, GEM_INVALID, GEM_NO_MEMORY } PlayResult;
typedef enum { GEM_RUNNING, GEM_WON, GEM_LOST } GameStatus;

typedef struct { int r, c; } GemPos;
typedef struct { GemPos a, b; } GemMove;
typedef struct { int cell[GEM_N][GEM_N]; } Grid;
typedef struct { Grid cells; uint32_t seed; } Board;
typedef struct {
    Board board;
    int score, left, lastDepth, lastGain;
} State;
typedef struct {
    Grid before, after, distance, marked;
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

/* 返回只读借用指针。开始新局、交换、撤销或销毁前，调用者必须结束借用。 */
const State* game_state(const Game* game);
int game_frame_count(const Game* game);
const Frame* game_frame(const Game* game, int index);

#ifdef __cplusplus
}
#endif
#endif
