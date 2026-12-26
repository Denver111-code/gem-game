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
        && a->lastGain == b->lastGain && a->lastDepth == b->lastDepth
        && a->progress == b->progress && a->goal == b->goal && a->charge == b->charge
        && !memcmp(&a->crystal,&b->crystal,sizeof a->crystal)
        && !memcmp(&a->ice,&b->ice,sizeof a->ice);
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
    CHECK(count==2*GEM_N*(GEM_N-1) && game_play(g,pos(0,0),pos(-1,0))==GEM_INVALID);
    CHECK(game_play(g,pos(GEM_N-1,GEM_N-1),pos(GEM_N-1,GEM_N))==GEM_INVALID);
    CHECK(game_play(g,pos(0,0),pos(1,1))==GEM_INVALID && game_play(g,pos(0,0),pos(0,0))==GEM_INVALID);
    PASS("全部相邻格覆盖四边，拒绝越界、对角、同格");

    memset(&b,0,sizeof b);
    b.seed=1;
    b.cells.cell[0][0]=Blue; b.cells.cell[2][0]=Red; b.cells.cell[GEM_N-1][0]=Yellow;
    Grid dist;
    board_drop(&b,&dist);
    CHECK(b.cells.cell[GEM_N-3][0]==Blue && b.cells.cell[GEM_N-2][0]==Red && b.cells.cell[GEM_N-1][0]==Yellow);
    CHECK(dist.cell[GEM_N-3][0]==GEM_N-3 && dist.cell[GEM_N-2][0]==GEM_N-4 && dist.cell[GEM_N-1][0]==0);
    PASS("有空洞列保持蓝红黄顺序，分别下落 5、4、0 格");
    Grid row={0};
    for(int c=0;c<GEM_N;++c) row.cell[0][c]=Green;
    scan(&row,&q);
    CHECK(q.count==GEM_N);
    PASS("整行八连，忽略空格");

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
    CHECK(moves==7674 && maxDepth==8 && rebuilds==0);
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
    PASS("循环队列空、满、回绕和先进先出，全蓝棋盘恰好入队 64 次");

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

    State trial={0};
    RoundPlan plan;
    GemPos off=pos(-1,-1);
    trial.board.cells=dead;
    for(int i=0;i<4;++i) trial.board.cells.cell[0][i]=Blue;
    trial.board.cells.cell[0][4]=Green;
    plan_round(&trial,GEM_CRYSTAL,pos(1,2),pos(0,2),0,&plan);
    CHECK(plan.count==4 && plan.born.cell[0][2]==CR_ROW && !plan.triggers && !plan.effects);
    trial.board.cells.cell[0][4]=Blue;
    plan_round(&trial,GEM_CRYSTAL,pos(1,2),pos(0,2),0,&plan);
    CHECK(plan.count==5 && plan.born.cell[0][2]==CR_PRISM && plan.created==1);
    trial.board.cells=dead;
    for(int i=0;i<4;++i) trial.board.cells.cell[i][0]=Blue;
    trial.board.cells.cell[4][0]=Green;
    plan_round(&trial,GEM_DAILY,pos(2,1),pos(2,0),0,&plan);
    CHECK(plan.count==4 && plan.born.cell[2][0]==CR_COL);
    PASS("横竖四连生成直线水晶，五连生成彩虹，合成当轮不会自爆");

    game_start(g,GEM_CROSS,1);
    g->mode=GEM_SUMMIT;
    saved=g->state;
    CHECK(game_play(g,pos(1,2),pos(2,2))==GEM_PLAYED);
    one=game_frame(g,0);
    CHECK(one && one->count==5 && one->born.cell[2][2]==CR_BLAST && one->points==50);
    CHECK(one->crystalAfter.cell[4][2]==CR_BLAST && one->distance.cell[4][2]==2);
    CHECK(game_undo(g) && same(&g->state,&saved));
    trial.board.cells=dead;
    for(int r=0;r<2;++r) for(int c=0;c<2;++c) trial.board.cells.cell[r][c]=Red;
    plan_round(&trial,GEM_FROST,off,off,0,&plan);
    CHECK(plan.count==4 && plan.created==1 && plan.born.cell[0][0]==CR_BLAST);
    plan_round(&trial,GEM_CLASSIC,off,off,0,&plan);
    CHECK(!plan.count && !plan.created);
    PASS("T 形和 2×2 生成爆破水晶，随下落移动并可撤销，基础规则不受影响");

    game_start(g,GEM_CRYSTAL,9);
    g->state.board.cells=dead;
    g->state.crystal.cell[2][1]=CR_ROW;
    g->state.crystal.cell[3][4]=CR_COL;
    g->state.crystal.cell[1][4]=CR_BLAST;
    saved=g->state;
    Grid preview;
    CHECK(game_preview(g,pos(2,1),pos(3,1),&preview)>11 && same(&saved,&g->state));
    CHECK(game_play(g,pos(2,1),pos(3,1))==GEM_PLAYED);
    one=game_frame(g,0);
    CHECK(one && one->triggers==3 && one->effects==(POWER_AREA|POWER_LINE));
    CHECK(!memcmp(&one->marked,&preview,sizeof preview));
    CHECK(one->count==21 && one->points==210 && g->state.left==19);
    after=g->state;
    CHECK(game_undo(g) && same(&g->state,&saved));
    CHECK(game_play(g,pos(2,1),pos(3,1))==GEM_PLAYED && same(&g->state,&after));
    PASS("无三连也能交换水晶，直线引发三次连锁，预览与实际范围一致，撤销后可重现");

    game_start(g,GEM_DAILY,17);
    g->state.board.cells=dead;
    g->state.crystal.cell[0][0]=CR_PRISM;
    CHECK(game_play(g,pos(0,0),pos(0,1))==GEM_PLAYED);
    one=game_frame(g,0);
    CHECK(one->effects==POWER_COLOR && one->triggers==1);
    for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c)
        CHECK(one->marked.cell[r][c]==((r==0 && c==1) || one->before.cell[r][c]==Green));
    CHECK(game_undo(g));
    g->state.crystal.cell[0][1]=CR_PRISM;
    CHECK(game_play(g,pos(0,0),pos(0,1))==GEM_PLAYED);
    one=game_frame(g,0);
    CHECK(one->count==GEM_CELLS && one->effects==POWER_ALL && one->triggers==2);
    CHECK(one->points==GEM_CELLS*10 && g->state.left==14);
    PASS("彩虹交换选择指定颜色，双彩虹清全盘，每格只计分一次");

    game_start(g,GEM_CRYSTAL,14);
    g->state.board.cells=dead;
    g->state.crystal.cell[0][1]=CR_BLAST;
    CHECK(game_play(g,pos(0,1),pos(0,0))==GEM_PLAYED);
    CHECK(game_frame(g,0)->count==4 && game_frame(g,0)->triggers==1);
    for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c) trial.crystal.cell[r][c]=CR_BLAST;
    trial.board.cells=dead;
    plan_round(&trial,GEM_SUMMIT,pos(1,1),pos(1,1),1,&plan);
    CHECK(plan.count==GEM_CELLS && plan.triggers==GEM_CELLS && plan.effects==(POWER_AREA|POWER_BURST));
    PASS("角落爆破自动裁切，星爆连锁触发 64 颗水晶无溢出、无重复");

    for(int seed=1;seed<=100;++seed) {
        game_start(g,GEM_CRYSTAL,(uint32_t)seed);
        CHECK(crystal_hint(&g->state,g->mode,NULL,1));
        plan_round(&g->state,g->mode,off,off,0,&plan);
        CHECK(!plan.count);
        while(game_status(g)==GEM_RUNNING) {
            CHECK(game_hint(g,&suggestion));
            saved=g->state;
            CHECK(game_preview(g,suggestion.a,suggestion.b,&preview)>0);
            CHECK(game_play(g,suggestion.a,suggestion.b)==GEM_PLAYED);
            CHECK(!memcmp(&preview,&game_frame(g,0)->marked,sizeof preview));
            plan_round(&g->state,g->mode,off,off,0,&plan);
            CHECK(!plan.count);
            for(int j=0;j<game_frame_count(g);++j) {
                const Frame* frame=game_frame(g,j);
                for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c) {
                    int prev=r-frame->distance.cell[r][c];
                    int kind=prev<0?0:frame->marked.cell[prev][c]?frame->born.cell[prev][c]:
                             frame->crystalBefore.cell[prev][c];
                    CHECK(kind==frame->crystalAfter.cell[r][c]);
                }
            }
            after=g->state;
            CHECK(game_undo(g) && same(&g->state,&saved));
            CHECK(game_play(g,suggestion.a,suggestion.b)==GEM_PLAYED && same(&g->state,&after));
        }
    }
    PASS("100 局默认挑战，验证开局可合成、提示、预览、逐帧水晶位置、撤销与重做");

    game_start(g,GEM_LAB,92);
    CHECK(game_hint(g,&suggestion) && game_play(g,suggestion.a,suggestion.b)==GEM_PLAYED);
    CHECK(g->state.crystal.cell[5][0]==CR_PRISM && g->state.crystal.cell[6][6]==CR_PRISM);
    CHECK(game_undo(g) && g->state.crystal.cell[1][1]==CR_ROW && g->state.crystal.cell[2][6]==CR_COL);
    PASS("练习局第一步按提示合成彩虹，撤销后四种水晶完整保留");

    game_start(g,GEM_FROST,16);
    saved=g->state;
    CHECK(!game_can_burst(g) && game_burst(g,pos(3,1))==GEM_INVALID && same(&saved,&g->state));
    g->state.charge=GEM_CHARGE;
    saved=g->state;
    CHECK(game_can_burst(g) && game_burst(g,pos(-1,1))==GEM_INVALID && !game_can_undo(g));
    CHECK(game_burst_preview(g,pos(3,1),&preview)==GEM_BURST_CELLS);
    CHECK(game_burst(g,pos(3,1))==GEM_PLAYED && g->state.left==10);
    one=game_frame(g,0);
    CHECK(one && one->count==GEM_BURST_CELLS && one->chargeAfter==0 && one->effects==POWER_BURST);
    CHECK(!memcmp(&preview,&one->marked,sizeof preview));
    CHECK(one->progressBefore==0 && one->progressAfter==5 && one->points==GEM_BURST_CELLS*10);
    CHECK(one->iceBefore.cell[3][3] && !one->iceAfter.cell[3][3]);
    after=g->state;
    CHECK(game_undo(g) && same(&saved,&g->state) && !game_frame_count(g));
    CHECK(game_burst(g,pos(3,1))==GEM_PLAYED && same(&after,&g->state));
    PASS("星爆拒绝能量不足和越界，清整行整列 15 格、消耗 1 步、破 5 块冰，可撤销重做");

    game_start(g,GEM_STARS,7);
    g->state.charge=GEM_CHARGE;
    g->state.crystal.cell[3][3]=CR_BLAST;
    saved=g->state;
    CHECK(game_burst(g,pos(3,3))==GEM_PLAYED);
    one=game_frame(g,0);
    CHECK(one && one->count>GEM_BURST_CELLS && (one->effects & POWER_BURST));
    CHECK(one->chargeAfter==one->count-GEM_BURST_CELLS && one->chargeAfter<GEM_CHARGE);
    CHECK(game_undo(g) && same(&saved,&g->state));
    PASS("星爆命中爆破水晶，额外清除格子照常回充，撤销可恢复");

    int freq[6]={0}, samples=0;
    for(uint32_t seed=1;seed<=400;++seed) {
        game_start(g,GEM_CLASSIC,seed);
        for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c) {
            ++freq[g->state.board.cells.cell[r][c]];
            ++samples;
        }
    }
    CHECK(samples>=20000);
    for(int k=1;k<=5;++k) CHECK(freq[k]>samples/8);
    PASS("建盘颜色分布，2.56 万格每种颜色都不低于八分之一");

    game_start(g,GEM_DAILY,20261218);
    saved=g->state;
    for(int i=0;i<15;++i) {
        CHECK(game_hint(g,&suggestion) && game_play(g,suggestion.a,suggestion.b)==GEM_PLAYED);
        CHECK(g->state.left==14-i && g->state.charge<=GEM_CHARGE);
    }
    after=g->state;
    CHECK(game_status(g)==GEM_COMPLETE && !game_hint(g,&suggestion) && !game_can_burst(g));
    CHECK(game_undo(g) && game_status(g)==GEM_RUNNING);
    game_start(g,GEM_DAILY,20261218);
    CHECK(same(&saved,&g->state));
    for(int i=0;i<15;++i)
        CHECK(game_hint(g,&suggestion) && game_play(g,suggestion.a,suggestion.b)==GEM_PLAYED);
    CHECK(same(&after,&g->state));
    game_start(g,GEM_DAILY,20261219);
    CHECK(memcmp(&saved.board.cells,&g->state.board.cells,sizeof(Grid)));
    PASS("每日 15 步独立结算，同一天的初盘、补充和终盘可重复，跨日更换");

    for(int mode=GEM_STARS;mode<=GEM_DAILY;++mode) {
        int wins=0,total=0;
        for(uint32_t i=1;i<=100;++i) {
            game_start(g,(GameMode)mode,i);
            int initial=g->state.left;
            CHECK(stable(&g->state.board.cells));
            while(game_status(g)==GEM_RUNNING) {
                saved=g->state;
                if(game_can_burst(g)) {
                    int best=-1;
                    GemPos center={0,0};
                    for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c) {
                        int value=0;
                        for(int y=0;y<GEM_N;++y) for(int x=0;x<GEM_N;++x)
                            if(y==r || x==c) value+=mode==GEM_FROST?saved.ice.cell[y][x]:
                                saved.board.cells.cell[y][x]==Yellow;
                        if(value>best) {best=value;center=pos(r,c);}
                    }
                    CHECK(game_burst(g,center)==GEM_PLAYED);
                } else {
                    CHECK(game_hint(g,&suggestion) && game_play(g,suggestion.a,suggestion.b)==GEM_PLAYED);
                }
                plan_round(&g->state,g->mode,off,off,0,&plan);
                CHECK(!plan.count && crystal_hint(&g->state,g->mode,NULL,0) && g->state.left==saved.left-1);
                int gained=0;
                for(int k=0;k<game_frame_count(g);++k) {
                    const Frame* frame=game_frame(g,k);
                    CHECK(frame->points==frame->count*10*(k+1) && frame->scoreBefore==saved.score+gained);
                    int n=0;
                    for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c)
                        if(frame->marked.cell[r][c]) {
                            n++;
                            if(mode==GEM_STARS && frame->before.cell[r][c]==Yellow) saved.progress++;
                            if(saved.ice.cell[r][c]) {saved.ice.cell[r][c]=0;saved.progress++;}
                        }
                    CHECK(frame->count==n && frame->progressAfter==saved.progress);
                    CHECK(frame->chargeAfter>=0 && frame->chargeAfter<=GEM_CHARGE);
                    gained+=frame->points;
                }
                CHECK(g->state.score==saved.score+gained && g->state.progress==saved.progress);
                CHECK(!memcmp(&saved.ice,&g->state.ice,sizeof(Grid)));
                ++total;
            }
            if(game_status(g)==GEM_WON) ++wins;
            else CHECK(!g->state.left && game_status(g)==(mode==GEM_DAILY?GEM_COMPLETE:GEM_LOST));
            CHECK(g->state.left<initial);
        }
        fprintf(log,"mode=%d games=100 moves=%d wins=%d\n",mode,total,wins);
        CHECK(mode==GEM_DAILY || wins>0);
    }
    PASS("400 局关卡及每日模拟，检查逐帧计分、技能与目标进度、终局及棋盘稳定性");

    for(int mode=GEM_STARS;mode<=GEM_SUMMIT;++mode) {
        game_start(g,(GameMode)mode,1);
        CHECK(game_rating(g)==0);
        g->state.score=g->state.progress=g->state.goal;
        g->state.left=mode==GEM_SUMMIT?6:5;
        CHECK(game_rating(g)==3);
        --g->state.left;
        CHECK(game_rating(g)==2);
        g->state.left=0;
        CHECK(game_rating(g)==1);
    }
    game_start(g,GEM_CLASSIC,1);g->state.score=GEM_TARGET;
    CHECK(game_status(g)==GEM_WON && game_rating(g)==0);
    PASS("关卡达标才有星级，三星、二星与最后一步通关边界，经典不评级");

    int ratings[3]={0,0,0};
    CHECK(!game_stage_open(-1,ratings) && !game_stage_open(3,ratings));
    CHECK(game_stage_open(0,ratings) && !game_stage_open(1,ratings) && !game_stage_open(2,ratings));
    game_start(g,GEM_STARS,1);
    g->state.score=9000;g->state.left=0;g->state.progress=g->state.goal-1;
    ratings[0]=game_rating(g);
    CHECK(game_status(g)==GEM_LOST && !game_stage_open(1,ratings));
    ++g->state.progress;
    ratings[0]=game_rating(g);
    CHECK(ratings[0]==1 && game_stage_open(1,ratings) && !game_stage_open(2,ratings));
    ratings[1]=1;
    CHECK(game_stage_open(2,ratings));
    PASS("按序解锁，分数再高也不能替代收集目标，最后一步达标也能开下一关");
    ratings[0]=0;ratings[1]=3;ratings[2]=3;
    CHECK(!game_stage_open(1,ratings) && !game_stage_open(2,ratings));
    ratings[0]=4;
    CHECK(!game_stage_open(1,ratings) && !game_stage_open(2,ratings));
    ratings[0]=3;
    CHECK(game_stage_open(2,ratings) && !game_stage_open(3,ratings));
    PASS("保留旧星级，跳关旧记录和非法星级不能绕过前置关卡");

    /* 随机建盘保底盘必须满足同一约束：无初始匹配，且一步可合成水晶。 */
    {
        State check={0};
        check.board.cells=lab;
        plan_round(&check,GEM_CRYSTAL,off,off,0,&plan);
        CHECK(!plan.count && crystal_hint(&check,GEM_CRYSTAL,NULL,1));
    }
    /* 全部 64 个星爆中心的预览必须与实际第一帧完全一致，含四角与中心。 */
    for(int r=0;r<GEM_N;++r) for(int c=0;c<GEM_N;++c) {
        game_start(g,GEM_SUMMIT,23);
        g->state.charge=GEM_CHARGE;
        GemPos center=pos(r,c);
        int n=game_burst_preview(g,center,&preview);
        CHECK(n==GEM_BURST_CELLS);
        CHECK(game_burst(g,center)==GEM_PLAYED);
        const Frame* one=game_frame(g,0);
        CHECK(one && one->count==n && !memcmp(&preview,&one->marked,sizeof preview));
        for(int k=0;k<GEM_N;++k) CHECK(preview.cell[r][k] && preview.cell[k][c]);
    }
    game_start(g,GEM_SUMMIT,23);
    CHECK(!game_burst_preview(g,pos(3,3),&preview));
    g->state.charge=GEM_CHARGE;
    CHECK(!game_burst_preview(g,pos(-1,0),&preview));
    /* 命中直线与爆破水晶后，预览同步反映连锁扩展，不出现多高亮或少清除。 */
    game_start(g,GEM_SUMMIT,23);
    g->state.charge=GEM_CHARGE;
    g->state.crystal.cell[3][0]=CR_BLAST;
    g->state.crystal.cell[0][3]=CR_ROW;
    g->state.crystal.cell[5][3]=CR_PRISM;
    saved=g->state;
    int burstCount=game_burst_preview(g,pos(3,3),&preview);
    CHECK(burstCount>GEM_BURST_CELLS);
    CHECK(game_burst(g,pos(3,3))==GEM_PLAYED);
    const Frame* burstFrame=game_frame(g,0);
    CHECK(burstFrame && burstFrame->count==burstCount && !memcmp(&preview,&burstFrame->marked,sizeof preview));
    int expectedCharge=burstCount-GEM_BURST_CELLS;
    if(expectedCharge>GEM_CHARGE) expectedCharge=GEM_CHARGE;
    CHECK(burstFrame->chargeAfter==expectedCharge);
    CHECK(game_undo(g) && same(&saved,&g->state));
    PASS("星爆预览与真实范围 64 落点逐一一致，含四角、中心、水晶连锁与保底盘");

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
