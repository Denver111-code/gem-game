#ifndef GEM_STRUCTURES_H
#define GEM_STRUCTURES_H
#include "Game.h"

/* 三种专用数据结构。仅供核心和白盒测试使用。 */
enum { GEM_CELLS = GEM_N * GEM_N };
typedef struct {
    GemPos data[GEM_CELLS];
    int head, count, capacity;
} RingQueue;
int queue_init(RingQueue* q, int capacity);
int enqueue(RingQueue* q, GemPos value);
int dequeue(RingQueue* q, GemPos* out);

typedef struct {
    State data[GEM_STEPS];
    int used;
} ArrayStack;
int stack_push(ArrayStack* stack, const State* state);
int stack_pop(ArrayStack* stack, State* state);

/* 独占动态数组。首次使用前清零，最后调用 list_free。 */
typedef struct {
    Frame* data;
    int used, capacity;
} SeqList;
int list_append(SeqList* list, const Frame* item);
void list_free(SeqList* list);
#endif
