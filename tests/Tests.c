#include "../core/Internal.h"
#include <stdio.h>
#include <string.h>

/* 可与窗口程序一起链接，也可以定义 GEM_TEST_MAIN 编译成纯 C 测试程序。 */
static GemPos pos(int r, int c) { GemPos p = {r,c}; return p; }
static int stable(const Grid* board) {
    for (int r=0;r<GEM_N;++r) for (int c=0;c<GEM_N;++c)
        if (board->cell[r][c] < 1 || board->cell[r][c] > 5) return 0;
    RingQueue q;
    scan(board,&q);
    return !q.count && find_hint(board,NULL);
}
static int same(const State* a, const State* b) {
    return !memcmp(a->board.cells.cell,b->board.cells.cell,sizeof a->board.cells.cell)
        && a->board.seed == b->board.seed && a->left == b->left && a->score == b->score
        && a->lastGain == b->lastGain && a->lastDepth == b->lastDepth;
}

#define CHECK(expr) do { if (!(expr)) { fprintf(log,"FAIL %d line %d: %s\n",id,__LINE__,#expr); goto cleanup; } } while (0)
#define PASS(text) fprintf(log,"PASS %02d  %s\n",id++,text)
#define DEMO() game_start(g,GEM_CASCADE,10)
#define SAMPLE_MOVE() game_play(g,pos(2,2),pos(3,2))

int runTests(void) {
    FILE* log = fopen("tests.txt","w");
    if (!log) return 2;
    fprintf(log,"\xef\xbb\xbf" "GemLab / C17 core tests\n");
    int id=1, result=1;
    Game* g=game_create();
    SeqList list={0};
    CHECK(g);
    DEMO();
    State saved=*game_state(g);
    CHECK(game_play(g,pos(0,0),pos(0,1))==GEM_NO_MATCH && same(&saved,&g->state) && !game_can_undo(g));
    PASS("无效交换还原，种子、撤销栈、20 步和 0 分均不变");

    Board b={0};
    b.seed=1;
    for(int i=1;i<=3;++i) b.cells.cell[2][i]=b.cells.cell[i][2]=Red;
    RingQueue q;
    scan(&b.cells,&q);
    CHECK(q.count==5);
    Frame f;
    clear_round(&b,&q,1,0,&f);
    CHECK(f.count==5 && f.points==50 && f.marked.cell[2][2] && !q.count);
    PASS("十字交叉去重，5 格，50 分");

    CHECK(SAMPLE_MOVE()==GEM_PLAYED && game_frame_count(g)==2);
    const Frame *one=game_frame(g,0), *two=game_frame(g,1);
    CHECK(one && two && one->points==30 && two->points==60);
    CHECK(one->scoreBefore==0 && one->scoreAfter==30 && two->scoreBefore==30 && two->scoreAfter==90);
    for(int i=0;i<3;++i) CHECK(one->marked.cell[2][1+i] && two->marked.cell[0][i]);
    CHECK(g->state.score==90 && g->state.left==19 && stable(&g->state.board.cells) && !game_rebuilt(g));
    PASS("固定种子 10，蓝三连与红三连，30 + 60 = 90，剩 19 步");

    State after=g->state;
    CHECK(game_undo(g) && same(&saved,&g->state) && !game_undo(g));
    CHECK(SAMPLE_MOVE()==GEM_PLAYED && same(&after,&g->state));
    PASS("撤销、空栈、重做，完整终态一致");

    int count=0;
    for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c) {
        GemPos a=pos(r,c), adjacent[2]={{r+1,c},{r,c+1}};
        for(int j=0;j<2;++j) {
            GemPos p=adjacent[j];
            if(!gem_valid(p)) continue;
            DEMO();
            Grid trial=saved.board.cells;
            grid_exchange(&trial,a,p);
            scan(&trial,&q);
            CHECK(game_play(g,a,p)==(q.count?GEM_PLAYED:GEM_NO_MATCH));
            CHECK(q.count ? stable(&g->state.board.cells) : same(&saved,&g->state));
            ++count;
        }
    }
    CHECK(count==60 && game_play(g,pos(0,0),pos(-1,0))==GEM_INVALID);
    CHECK(game_play(g,pos(5,5),pos(5,6))==GEM_INVALID);
    CHECK(game_play(g,pos(0,0),pos(1,1))==GEM_INVALID && game_play(g,pos(0,0),pos(0,0))==GEM_INVALID);
    PASS("全部 60 对相邻格覆盖四边，拒绝越界、对角、同格");

    memset(&b,0,sizeof b);
    b.seed=1;
    b.cells.cell[0][0]=Blue; b.cells.cell[2][0]=Red; b.cells.cell[5][0]=Yellow;
    Grid dist;
    board_drop(&b,&dist);
    CHECK(b.cells.cell[3][0]==Blue && b.cells.cell[4][0]==Red && b.cells.cell[5][0]==Yellow);
    CHECK(dist.cell[3][0]==3 && dist.cell[4][0]==2 && dist.cell[5][0]==0);
    PASS("有空洞列保持蓝红黄顺序，分别下落 3、2、0 格");
    Grid row={0};
    for(int c=0;c<GEM_N;++c) row.cell[0][c]=Green;
    scan(&row,&q);
    CHECK(q.count==6);
    PASS("整行六连，忽略空格");

    DEMO();
    g->state.left=1;
    CHECK(SAMPLE_MOVE()==GEM_PLAYED && game_status(g)==GEM_LOST && g->state.left==0);
    CHECK(SAMPLE_MOVE()==GEM_INVALID && game_undo(g) && game_status(g)==GEM_RUNNING);
    g->state.score=950;
    CHECK(SAMPLE_MOVE()==GEM_PLAYED && g->state.score==1040 && game_status(g)==GEM_WON);
    PASS("最后一步结算、终局输入锁定、撤销和达标判定");

    int moves=0,maxDepth=0,rebuilds=0;
    for(uint32_t i=1;i<=500;++i) {
        game_start(g,GEM_CLASSIC,i);
        CHECK(stable(&g->state.board.cells));
        while(game_status(g)==GEM_RUNNING) {
            GemMove h;
            int total=g->state.score, left=g->state.left, depth=0;
            CHECK(game_hint(g,&h) && game_play(g,h.a,h.b)==GEM_PLAYED);
            for(int j=0;j<game_frame_count(g);++j) {
                const Frame* frame=game_frame(g,j);
                CHECK(frame && frame->scoreBefore==total);
                int n=0;
                for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c) n+=frame->marked.cell[r][c];
                CHECK(n>=3 && n==frame->count);
                total+=10*n*(++depth);
                CHECK(frame->scoreAfter==total);
            }
            if(depth>maxDepth) maxDepth=depth;
            if(game_rebuilt(g)) ++rebuilds;
            CHECK(stable(&g->state.board.cells) && g->state.score==total && g->state.left==left-1);
            ++moves;
        }
    }
    CHECK(moves==7920 && maxDepth==8 && rebuilds==0);
    PASS("种子 1 至 500，逐轮核对得分，检查步数、满盘、合法交换和残余匹配");
    fprintf(log,"games=500 moves=%d maxDepth=%d rebuilds=%d\n",moves,maxDepth,rebuilds);

    GemPos out;
    CHECK(!queue_init(&q,0) && !queue_init(&q,GEM_CELLS+1) && queue_init(&q,3));
    CHECK(!dequeue(&q,&out));
    for(int i=1;i<=3;++i) CHECK(enqueue(&q,pos(0,i)));
    CHECK(!enqueue(&q,pos(0,4)) && dequeue(&q,&out) && out.c==1 && enqueue(&q,pos(0,4)));
    for(int i=2;i<=4;++i) CHECK(dequeue(&q,&out) && out.c==i);
    CHECK(!dequeue(&q,&out));
    Grid solid;
    for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c) solid.cell[r][c]=Blue;
    scan(&solid,&q);
    CHECK(q.count==GEM_CELLS);
    PASS("循环队列空、满、回绕和先进先出，全蓝棋盘恰好入队 36 次");

    ArrayStack stack={0};
    State item={0};
    CHECK(!stack_pop(&stack,&item));
    for(int i=0;i<GEM_STEPS;++i) {item.score=i; CHECK(stack_push(&stack,&item));}
    CHECK(!stack_push(&stack,&item));
    for(int i=GEM_STEPS-1;i>=0;--i) CHECK(stack_pop(&stack,&item) && item.score==i);
    CHECK(!stack_pop(&stack,&item));
    PASS("顺序栈满 20 项后拒绝溢出，逆序弹出，拒绝空栈操作");

    for(int i=0;i<GEM_LIMIT;++i) {f.points=i*i; CHECK(list_append(&list,&f));}
    for(int i=0;i<GEM_LIMIT;++i) CHECK(list.data[i].points==i*i);
    CHECK(!list_append(&list,&f));
    list_free(&list);
    CHECK(!list.data && !list.capacity && !list.used && list_append(&list,&f));
    list_free(&list);
    PASS("顺序表扩容至 64 项，拒绝越界，释放后可重新使用");

    game_start(g,GEM_CROSS,1);
    CHECK(stable(&g->state.board.cells) && game_play(g,pos(1,2),pos(2,2))==GEM_PLAYED);
    CHECK(game_frame_count(g)==1 && game_frame(g,0)->count==5 && g->state.score==50);
    for(int j=0;j<3;++j) CHECK(game_frame(g,0)->marked.cell[2][1+j] && game_frame(g,0)->marked.cell[2+j][2]);
    CHECK(stable(&g->state.board.cells) && !game_rebuilt(g));
    PASS("交叉演示，五颗紫宝石形成 T 形，共 50 分");

    DEMO();
    CHECK(play_limited(g,pos(2,2),pos(3,2),1)==GEM_PLAYED && game_rebuilt(g) && g->state.score==30);
    CHECK(stable(&g->state.board.cells) && game_undo(g) && same(&saved,&g->state));
    PASS("上限临时设为 1 轮，强制重排、计分和撤销");

    Grid dead;
    for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c) dead.cell[r][c]=(r+c)%5+1;
    scan(&dead,&q);
    CHECK(!q.count && !find_hint(&dead,NULL));
    PASS("检测没有合法交换的稳定棋盘");

    game_start(g,GEM_CLASSIC,37);
    State snapshots[GEM_STEPS];
    int turns=0;
    while(game_status(g)==GEM_RUNNING) {
        GemMove m;
        CHECK(turns<GEM_STEPS && game_hint(g,&m));
        snapshots[turns++]=g->state;
        CHECK(game_play(g,m.a,m.b)==GEM_PLAYED);
    }
    while(turns>0) CHECK(game_undo(g) && same(&g->state,&snapshots[--turns]));
    CHECK(!game_undo(g));
    PASS("整局逐步撤销，逐项比较历史快照");

    GemMove suggestion;
    DEMO();
    CHECK(!game_frame(g,0) && game_hint(g,&suggestion));
    CHECK(game_play(g,suggestion.a,suggestion.b)==GEM_PLAYED);
    CHECK(same(game_state(g),&after) && !game_frame(g,-1) && !game_frame(g,2));
    CHECK(game_play(g,pos(0,0),pos(0,1))==GEM_NO_MATCH);
    CHECK(game_frame_count(g)==2 && game_frame(g,1)->scoreAfter==90 && same(game_state(g),&after));
    CHECK(game_undo(g) && !game_frame(g,0) && !game_can_undo(g));
    game_start(g,GEM_CROSS,45);
    CHECK(game_hint(g,&suggestion) && game_play(g,suggestion.a,suggestion.b)==GEM_PLAYED);
    CHECK(game_state(g)->score==50);
    PASS("公共 C 接口，演示提示、回放越界、无效操作保留旧回放、撤销清空回放");

    game_start(g,GEM_CLASSIC,37);
    State seq[GEM_STEPS];
    int played=0;
    while(played<3 && game_status(g)==GEM_RUNNING) {
        GemMove m;
        CHECK(game_hint(g,&m));
        seq[played++]=*game_state(g);
        CHECK(game_play(g,m.a,m.b)==GEM_PLAYED);
    }
    CHECK(played==3 && game_undo_count(g)==3 && game_can_undo(g));
    CHECK(game_undo_many(g,2)==2 && same(&seq[1],game_state(g)) && game_undo_count(g)==1);
    CHECK(game_undo_many(g,9)==1 && same(&seq[0],game_state(g)) && !game_can_undo(g));
    CHECK(!game_frame_count(g) && !game_undo_many(g,1));
    PASS("多步撤销：一次回退两步与全部回退，快照与回放栈一致");

    Grid g4;
    memset(&g4,0,sizeof g4);
    for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c) g4.cell[r][c]=(r+c)%5+1;
    for(int c=1;c<=4;++c) g4.cell[2][c]=Red;
    GemPos spawn;
    CHECK(plan_spawn(&g4,pos(2,2),pos(2,3),&spawn)==GEM_BOMB && gem_valid(spawn));
    for(int c=1;c<=5;++c) g4.cell[2][c]=Red;
    CHECK(plan_spawn(&g4,pos(2,2),pos(2,3),&spawn)==GEM_RAINBOW);
    Grid shape;
    memset(&shape,0,sizeof shape);
    for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c) shape.cell[r][c]=(r+2*c)%5+1;
    shape.cell[2][2]=shape.cell[1][2]=shape.cell[3][2]=shape.cell[2][1]=shape.cell[2][3]=Purple;
    shape.cell[4][2]=shape.cell[0][2]=Blue;
    RingQueue comp;
    CHECK(component_bfs(&shape,pos(2,2),&comp)>=5 && comp.count>=5);
    CHECK(plan_spawn(&shape,pos(2,2),pos(2,3),&spawn)==GEM_BOMB && gem_valid(spawn));
    PASS("图搜索：四连生成炸弹，五连生成彩虹，十字连通域判为 L/T 形");

    GemPos none={-1,-1};
    Board bomb;
    memset(&bomb,0,sizeof bomb);
    bomb.seed=1;
    for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c) bomb.cells.cell[r][c]=1+(r+c)%5;
    bomb.power[2][2]=GEM_BOMB;
    RingQueue bq;
    queue_init(&bq,GEM_CELLS);
    enqueue(&bq,pos(2,2));
    Frame bf;
    clear_round_power(&bomb,&bq,1,0,&bf,none,GEM_NONE);
    int marked=0;
    for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c) marked+=bf.marked.cell[r][c];
    CHECK(bf.count>=9 && bf.count==marked && bf.points==10*bf.count && !bomb.power[2][2]);
    PASS("炸弹触发：3×3 邻域一次入队，按去重格数计分");

    Board rb;
    memset(&rb,0,sizeof rb);
    rb.seed=1;
    for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c) rb.cells.cell[r][c]=1+(r+c)%5;
    int color=rb.cells.cell[2][2], total=0;
    for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c) total+=rb.cells.cell[r][c]==color;
    rb.power[2][2]=GEM_RAINBOW;
    RingQueue rq;
    queue_init(&rq,GEM_CELLS);
    enqueue(&rq,pos(2,2));
    Frame rf;
    clear_round_power(&rb,&rq,2,0,&rf,none,GEM_NONE);
    CHECK(rf.count>=total && rf.count<=GEM_CELLS && rf.points==20*rf.count);
    PASS("彩虹触发：同色宝石一次清空，级联倍数参与计分");

    Grid crossPriority;
    memset(&crossPriority,0,sizeof crossPriority);
    for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c)
        crossPriority.cell[r][c]=(r+2*c)%5+1;
    for(int r=1;r<=4;++r) crossPriority.cell[r][1]=Red;
    for(int c=1;c<=5;++c) crossPriority.cell[5][c]=Blue;
    CHECK(plan_spawn(&crossPriority,pos(2,1),pos(5,3),&spawn)==GEM_RAINBOW);
    CHECK(gem_valid(spawn) && spawn.r==5 && spawn.c==3);
    PASS("双端点优先级：一端四连、另一端五连时仍生成彩虹");

    Board chain;
    memset(&chain,0,sizeof chain);
    chain.seed=1;
    for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c)
        chain.cells.cell[r][c]=1+(r+c)%5;
    chain.power[1][1]=GEM_BOMB;
    chain.power[4][4]=GEM_BOMB;
    RingQueue cq;
    queue_init(&cq,GEM_CELLS);
    int seeded=0;
    enqueue(&cq,pos(1,1)); ++seeded;
    enqueue(&cq,pos(4,4)); ++seeded;
    for(int r=0;r<GEM_N && seeded<30;++r) for(int c=0;c<GEM_N && seeded<30;++c) {
        if ((r==1 && c==1) || (r==4 && c==4)) continue;
        enqueue(&cq,pos(r,c)); ++seeded;
    }
    Frame cf;
    clear_round_power(&chain,&cq,1,0,&cf,none,GEM_NONE);
    int cmarked=0;
    for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c) cmarked+=cf.marked.cell[r][c];
    CHECK(seeded==30 && !cq.count && cf.count==33);
    CHECK(cmarked==cf.count && cf.points==10*cf.count);
    CHECK(cf.marked.cell[5][3] && cf.marked.cell[5][4] && cf.marked.cell[5][5]);
    PASS("连锁炸弹：初始队列 30 格与展开范围重叠，补入的 3 格全部消除");

    fprintf(log,"%d/%d PASS\n",id-1,id-1);
    result=0;
cleanup:
    list_free(&list);
    game_destroy(g);
    return fclose(log) ? 2 : result;
}

#ifdef GEM_TEST_MAIN
int main(void) { return runTests(); }
#endif
