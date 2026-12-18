#include "Structures.h"
#include <stdlib.h>

/* 用元素数区分满和空，因此 36 个位置全部可用。 */
int queue_init(RingQueue* q, int capacity) {
    if (capacity < 1 || capacity > GEM_CELLS) return 0;
    q->head = q->count = 0;
    q->capacity = capacity;
    return 1;
}

int enqueue(RingQueue* q, GemPos value) {
    if (q->count == q->capacity) return 0;
    const int tail = (q->head + q->count) % q->capacity;
    q->data[tail] = value;
    ++q->count;
    return 1;
}

int dequeue(RingQueue* q, GemPos* out) {
    if (q->count == 0) return 0;
    *out = q->data[q->head];
    q->head = (q->head + 1) % q->capacity;
    --q->count;
    return 1;
}

/* 有效交换才消耗步数，满局最多保存 20 个快照。 */
int stack_push(ArrayStack* stack, const State* state) {
    if (stack->used == GEM_STEPS) return 0;
    stack->data[stack->used++] = *state;
    return 1;
}

int stack_pop(ArrayStack* stack, State* state) {
    if (stack->used == 0) return 0;
    *state = stack->data[--stack->used];
    return 1;
}

/* 先分配再替换。分配失败时原表仍有效，item 也可引用原数组。 */
int list_append(SeqList* list, const Frame* item) {
    if (list->used == GEM_LIMIT) return 0;
    if (list->used == list->capacity) {
        int next = list->capacity ? 2 * list->capacity : 2;
        if (next > GEM_LIMIT) next = GEM_LIMIT;
        Frame* buf = malloc(next * sizeof *buf);
        if (!buf) return 0;
        for (int i = 0; i < list->used; ++i) buf[i] = list->data[i];
        buf[list->used] = *item;
        free(list->data);
        list->data = buf;
        list->capacity = next;
    } else {
        list->data[list->used] = *item;
    }
    ++list->used;
    return 1;
}

void list_free(SeqList* list) {
    free(list->data);
    list->data = NULL;
    list->used = list->capacity = 0;
}
