#include "Buffer.h"
#include <cstdio>
#include <windowsx.h>
#include <mmsystem.h>
#include <cwchar>
#pragma comment(lib,"winmm.lib")
using namespace gem;
extern "C" int runTests(void);

namespace {
Session ui;
Art* art=nullptr;
Renderer* renderer=nullptr;
double since=0,pausedAt=0,nextFrame=0;
double lastAmbient=0;
double nowMs() {
    static const double unit=[](){
        LARGE_INTEGER freq;
        QueryPerformanceFrequency(&freq);
        return 1000.0/freq.QuadPart;
    }();
    LARGE_INTEGER counter;
    QueryPerformanceCounter(&counter);
    return counter.QuadPart*unit;
}
uint32_t today() {
    SYSTEMTIME date{};
    GetLocalTime(&date);
    return date.wYear*10000u+date.wMonth*100u+date.wDay;
}
uint32_t newSeed() {
    LARGE_INTEGER q;
    QueryPerformanceCounter(&q);
    return uint32_t(q.QuadPart)^GetTickCount();
}
// 仅记住分数、关卡星级和偏好。用户目录不可写时仍可在内存中游玩。
struct Profile {
    static constexpr int Version=1;
    wchar_t filename[MAX_PATH]{};
    double nextRetry=0; // 写失败后退避，避免每次消息循环都重复访问磁盘。
    int failures=0;
    const wchar_t* keys[5]={L"Classic",L"Stars",L"Frost",L"Summit",L"Daily"};
    const wchar_t* medals[3]={L"StarsRating",L"FrostRating",L"SummitRating"};
    int read(const wchar_t* key,int limit) const {
        UINT value=GetPrivateProfileIntW(L"Game",key,0,filename);
        return value<=UINT(limit)?int(value):0;
    }
    void load() {
        wchar_t dir[MAX_PATH]{};
        DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",dir,MAX_PATH);
        if(!n || n>MAX_PATH-32) return;
        wcscat_s(dir,L"\\GemLab");
        if(!CreateDirectoryW(dir,nullptr) && GetLastError()!=ERROR_ALREADY_EXISTS) return;
        swprintf_s(filename,L"%s\\settings.ini",dir);
        readValues();
    }
    void readValues() const {
        ui.day=today();
        int version=read(L"Version",Version);
        // 旧版本没有版本键，按 v1 读取；更高版本不认识则忽略，保留安全默认值。
        if(version>Version) return;
        ui.effects=!read(L"ReduceMotion",1);ui.night=read(L"Night",1)!=0;
        ui.speed=read(L"Speed",2);ui.sound=read(L"Sound",1)!=0;
        for(int i=0;i<5;++i) ui.best[i]=read(keys[i],99999999);
        for(int i=0;i<3;++i) ui.stars[i]=read(medals[i],3);
        if(uint32_t(read(L"Day",99999999))!=ui.day) ui.best[4]=0;
        if(version<Version) ui.recordDirty=true; // 迁移入口：旧格式读入后回写为新版本。
    }
    void save() {
        if(!ui.recordDirty || !filename[0] || nowMs()<nextRetry) return;
        // 把整组设置合并为一次写入，避免每次刷新纪录连续访问磁盘。
        wchar_t section[512]{};
        int offset=0;
        auto add=[&](const wchar_t* key,int value) {
            offset+=swprintf_s(section+offset,512-offset,L"%s=%d",key,value)+1;
        };
        add(L"Version",Version);
        add(L"ReduceMotion",!ui.effects);add(L"Night",ui.night);
        add(L"Speed",ui.speed);add(L"Sound",ui.sound);
        add(L"Day",int(ui.day));
        for(int i=0;i<5;++i) add(keys[i],ui.best[i]);
        for(int i=0;i<3;++i) add(medals[i],ui.stars[i]);
        // 先写临时文件再整体替换，避免中途失败留下半份配置。
        wchar_t temp[MAX_PATH]{};
        if(!swprintf_s(temp,MAX_PATH,L"%s.tmp",filename)) return;
        if(!WritePrivateProfileSectionW(L"Game",section,temp)) {backoff();return;}
        BOOL ok=ReplaceFileW(filename,temp,nullptr,0,0,0);
        DWORD error=ok?ERROR_SUCCESS:GetLastError();
        if(!ok && error==ERROR_FILE_NOT_FOUND)
            ok=MoveFileExW(temp,filename,MOVEFILE_REPLACE_EXISTING); // 首次写入尚无目标文件。
        if(ok) {ui.recordDirty=false;failures=0;nextRetry=0;}
        else {DeleteFileW(temp);backoff();}
    }
    void backoff() {
        // 失败次数越多退避越久，上限 30 秒；期间不再重试，鼠标移动不会反复访问磁盘。
        ++failures;
        double wait=500.0*(1<<(failures<6?failures:6));
        nextRetry=nowMs()+(wait<30000.0?wait:30000.0);
    }
} profile;
float scale=1, ox=0, oy=0;

// 用内存中的短 PCM 波形生成提示音，不调系统音量，不需要音频文件。
struct Tone {
    char riff[4]={'R','I','F','F'};
    DWORD length=sizeof(Tone)-8;
    char wave[8]={'W','A','V','E','f','m','t',' '};
    DWORD headerSize=16;
    WORD format=1,channels=1;
    DWORD hz=22050,bytes=44100;
    WORD align=2,bits=16;
    char data[4]={'d','a','t','a'};
    DWORD size=8820;
    short samples[4410]{};
    void make(int index) {
        float freq=330.f*std::pow(2.f,index/5.f);
        for(int i=0;i<4410;++i) {
            float t=i/22050.f, a=2*Pi*t*freq;
            samples[i]=short(6200*std::sin(a)*std::exp(-21*t)*clamp(t*200));
        }
    }
};
static_assert(sizeof(Tone)==44+8820);
void chime(int k) {
    if(!ui.sound) return;
    static Tone tones[9];
    static bool ready=false;
    if(!ready) {for(int i=0;i<9;++i) tones[i].make(i); ready=true;}
    PlaySound(reinterpret_cast<LPCWSTR>(&tones[k%9]),nullptr,SND_MEMORY|SND_ASYNC|SND_NODEFAULT);
}
void fit(int w,int h) {
    scale=float(w)/W;
    if(h<scale*H) scale=float(h)/H;
    if(scale<=0) scale=1;
    ox=(w-W*scale)/2;oy=(h-H*scale)/2;
}
void act(Action a) {
    bool wasHelp=ui.help;
    bool ok=ui.enabled(a);
    ui.action(a,(a==Daily || (a==Reset && ui.mode==Daily))?today():newSeed());
    if (wasHelp!=ui.help && ui.locked()) {
        if(ui.help) pausedAt=nowMs()-since;
        else {nextFrame=nowMs();since=nextFrame-pausedAt;}
    }
    if (ok && a!=Help && a!=Score) chime(2);
    if (a==Sound && !ui.sound) PlaySound(nullptr,nullptr,0);
}
void begin() {
    if(!ui.locked()) return;
    since=nowMs();nextFrame=since+1000.0/60;ui.hot=None;
    chime(ui.phase==Bounce?0:3);
}
void enterCard(int index) {
    bool denied=ui.levels() && !ui.open(index);
    ui.chooseCard(index,!ui.levels() && index==Daily?today():newSeed());
    chime(denied?0:2);
}
void followGuide() {
    Action target=ui.guideLink();
    if(target==None) return;
    act(Help);
    if(target==Replay) act(Replay);
    else ui.reset(target,newSeed());
}
void keyEvent(WPARAM k) {
    if(ui.menu!=NoMenu) {
        if(k==VK_ESCAPE) ui.chooseMenu(-1,0);
        else if(k>='1' && k<='3') ui.chooseMenu(int(k-'1'),newSeed());
        else if(k==VK_DOWN || k==VK_UP)
            ui.option=ui.option<0?0:(ui.option+(k==VK_DOWN?1:2))%3;
        else if(k==VK_RETURN && ui.option>=0) ui.chooseMenu(ui.option,newSeed());
        return;
    }
    if(ui.help) {
        if(k==VK_ESCAPE || k==VK_RETURN || k==VK_F1 || (k==VK_F2 && ui.guide==ScoreGuide)) act(Help);
        else if((k=='D' && ui.guideLink()==Cascade) || (k=='C' && ui.guideLink()==Lab) ||
                (k=='R' && ui.guideLink()==Replay)) followGuide();
        else if(k==VK_F2) ui.guide=ScoreGuide;
        else if(k==VK_LEFT || k==VK_RIGHT || k==VK_TAB)
            ui.guide=HelpPage((ui.guide+(k==VK_LEFT?2:1))%3);
        else if(k>='1' && k<='3') ui.guide=HelpPage(k-'1');
        ui.guideHover=-1;return;
    }
    if(k==VK_F2) {act(Score);return;}
    if(k==VK_F1) {act(Help);return;}
    if(k=='M') {act(Sound);return;}
    if(k=='V') {act(Sparkles);return;}
    if(k=='L') {act(Theme);return;}
    if(k==VK_HOME) {act(Home);return;}
    if(!ui.playing()) {
        if(k>='1' && k<='3') enterCard(int(k-'1'));
        else if(k==VK_LEFT || k==VK_RIGHT || k==VK_TAB) {
            ui.keyboard=true;ui.hot=None;
            ui.focusCard=(ui.focusCard+(k==VK_LEFT?2:1))%3;
        } else if(k==VK_RETURN || k==VK_SPACE) enterCard(ui.focusCard);
        else if(k==VK_ESCAPE && ui.levels()) act(Home);
        else if(k=='N') act(Classic);
        else if(k=='A') act(Journey);
        else if(k=='Y') act(Daily);
        else if(k=='F') act(Speed);
        else if(k=='D' || k=='C' || k=='T') ui.reset(k=='D'?Cascade:k=='C'?Lab:Cross,newSeed());
        return;
    }
    if(ui.locked()) {if(k==VK_SPACE || k==VK_RETURN) ui.skip();return;}
    ui.hot=None;ui.down={};
    if(ui.celebrating() && (k==VK_RETURN || k==VK_SPACE)) {act(Reset);return;}
    if(ui.celebrating() && k==VK_ESCAPE) {act(ui.mode==Journey?Journey:Home);return;}
    if (ui.phase==Review) {
        if(k==VK_LEFT) act(Hint);
        if(k==VK_RIGHT) act(Undo);
        if(k==VK_ESCAPE || k=='R' || k==VK_RETURN) act(Replay);
        return;
    }
    switch(k) {
    case 'F':act(Speed);break;
    case 'A':act(Journey);break;
    case 'Y':act(Daily);break;
    case 'B':act(Burst);break;
    case 'N':act(Classic);break;
    case 'D':act(Cascade);break;
    case 'T':act(Cross);break;
    case 'C':act(Lab);break;
    case 'H':act(Hint);break;
    case 'U':act(Undo);break;
    case 'R':act(Replay);break;
    case VK_ESCAPE:
        if(ui.aiming || ui.selected.valid() || ui.hint || ui.down.valid()) {
            ui.aiming=false;ui.selected={};ui.hint={};ui.keyboard=false;ui.tell(L"已取消选择");
        } else act(Home);
        break;
    case VK_SPACE:case VK_RETURN: ui.keyboard=true;ui.select(ui.cursor);begin();break;
    case VK_LEFT:case VK_RIGHT:case VK_UP:case VK_DOWN: {
        ui.keyboard=true;
        Pos p=ui.cursor;
        p.r+=(k==VK_DOWN)-(k==VK_UP);p.c+=(k==VK_RIGHT)-(k==VK_LEFT);
        if(p.valid()) ui.cursor=p;
        break;
    }}
}

LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM key,LPARAM param) {
    switch(msg) {
    case WM_ERASEBKGND:return 1;
    case WM_GETMINMAXINFO: {
        auto info=reinterpret_cast<MINMAXINFO*>(param);
        info->ptMinTrackSize={744,540};return 0;
    }
    case WM_SIZE:
        if(key!=SIZE_MINIMIZED) fit(LOWORD(param),HIWORD(param));
        break;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc=BeginPaint(hwnd,&ps);
        RECT rc;GetClientRect(hwnd,&rc);
        renderer->paint(dc,rc.right,rc.bottom,ui,*art,true);
        EndPaint(hwnd,&ps);return 0;
    }
    case WM_MOUSEMOVE:case WM_LBUTTONDOWN:case WM_LBUTTONUP: {
        int x=int((GET_X_LPARAM(param)-ox)/scale),y=int((GET_Y_LPARAM(param)-oy)/scale);
        if(ui.help) {
            int item=guideItem(x,y,ui.guideLink()!=None);
            SetCursor(LoadCursor(nullptr,item>=0?IDC_HAND:IDC_ARROW));
            if(msg==WM_MOUSEMOVE && ui.guideHover!=item) ui.guideHover=item;
            else if(msg==WM_LBUTTONDOWN && item>=0) {
                if(item==4) followGuide();
                else if(item==3) act(Help);
                else ui.guide=HelpPage(item);
            } else return 0;
            break;
        }
        if(ui.menu!=NoMenu) {
            int row=menuRow(x,y);
            bool open=row>=0;
            SetCursor(LoadCursor(nullptr,open?IDC_HAND:IDC_ARROW));
            if(msg==WM_LBUTTONDOWN) {
                if(open) {ui.chooseMenu(row,newSeed());chime(2);}
                else if(x<299 || x>901 || y<140 || y>652 || (x>807 && y<228) || y>560)
                    ui.chooseMenu(-1,0);
            } else if(msg==WM_MOUSEMOVE && row!=ui.option) ui.option=row;
            else return 0;
            break;
        }
        if(!ui.playing()) {
            Action hit=hitPortal(x,y,ui.levels());
            bool denied=ui.levels() && hit<=Daily && !ui.open(hit);
            SetCursor(LoadCursor(nullptr,hit==None?IDC_ARROW:denied?IDC_NO:IDC_HAND));
            if(msg==WM_MOUSEMOVE) {
                if(ui.hot==hit && !ui.keyboard) return 0;
                TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,hwnd,0};TrackMouseEvent(&track);
                ui.hot=hit;ui.keyboard=false;
                if(hit>=Classic && hit<=Daily) ui.focusCard=hit;
            } else if(msg==WM_LBUTTONDOWN && hit!=None) {
                if(hit>=Classic && hit<=Daily) enterCard(hit);
                else act(hit);
            } else return 0;
            break;
        }
        if(ui.celebrating()) {
            Action hit=ui.prizeHit(x,y);
            SetCursor(LoadCursor(nullptr,hit!=None && ui.enabled(hit)?IDC_HAND:IDC_ARROW));
            if(msg==WM_MOUSEMOVE && ui.hot!=hit) {
                TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,hwnd,0};TrackMouseEvent(&track);
                ui.hot=hit;
            } else if(msg==WM_LBUTTONDOWN && hit!=None && ui.enabled(hit)) act(hit);
            else return 0;
            break;
        }
        Pos p=hitCell(x,y);Action a=hitButton(x,y);
        if(a==Burst && !ui.power()) a=None;
        bool hand=(ui.locked() && p.valid()) || (a!=None && ui.enabled(a)) ||
                   (ui.phase==Idle && !ui.over() && p.valid());
        SetCursor(LoadCursor(nullptr,hand?IDC_HAND:IDC_ARROW));
        if (msg==WM_MOUSEMOVE) {
            if(ui.help || ui.locked()) return 0;
            if(p==ui.hover && a==ui.hot && !ui.keyboard) return 0;
            TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,hwnd,0};TrackMouseEvent(&track);
            bool tilesOnly=ui.hot==None && a==None && ui.phase==Idle && !ui.over();
            int prior=ui.focusedCrystal();
            ui.hover=p;ui.hot=a;ui.keyboard=false;
            if(prior!=ui.focusedCrystal()) tilesOnly=false;
            RECT board{};
            if(tilesOnly && renderer->hover(board)) {
                InvalidateRect(hwnd,&board,FALSE);
                return 0;
            }
        } else if (msg==WM_LBUTTONDOWN) {
            ui.keyboard=false;
            if(ui.locked() && p.valid()) ui.skip();
            else if(a!=None && ui.enabled(a)) act(a);
            else if(ui.phase==Idle && p.valid() && !ui.over()) {
                ui.down=p;ui.cursor=p;ui.hover=p;SetCapture(hwnd);
            }
        } else if (ui.down.valid()) {
            ui.pointerUp(p);ReleaseCapture();
            if(p.valid())ui.cursor=p;
            begin();
        } else {if(GetCapture()==hwnd) ReleaseCapture();return 0;}
        break;
    }
    case WM_MOUSELEAVE:ui.hot=None;ui.hover={};ui.option=ui.guideHover=-1;if(ui.locked())return 0;break;
    case WM_CAPTURECHANGED:ui.down={};break;
    case WM_KEYDOWN:
        if(ui.locked() && !ui.help && key!='V' && key!='L' && key!=VK_F1 && key!=VK_F2 && key!=VK_HOME && key!=VK_SPACE && key!=VK_RETURN && key!='M') return 0;
        if ((param&(1L<<30)) && (key<VK_LEFT || key>VK_DOWN)) return 0;
        if(GetCapture()==hwnd) ReleaseCapture();
        keyEvent(key);break;
    case WM_TIMER:
        if(key==2) {
            if(!ui.ambient() || !lastAmbient) return 0;
            double now=nowMs(),delta=now-lastAmbient;
            int elapsed=int(delta>120?120:delta);
            lastAmbient=delta>120?now:lastAmbient+elapsed;
            ui.advanceAmbient(elapsed);
            InvalidateRect(hwnd,nullptr,FALSE);
            return 0;
        }
        if (ui.help || !ui.locked()) return 0;
        ui.tick(int((nowMs()-since)*(1.0+ui.speed*.5)));
        if(ui.celebrating()) chime(8);
        if (ui.phase==Resolve && ui.round!=ui.announced) {
            ui.announced=ui.round;chime(4+ui.round%5);
        }

        break;
    case WM_DESTROY:KillTimer(hwnd,2);if(ui.locked()) ui.skip();profile.save();PostQuitMessage(0);return 0;
    default:return DefWindowProc(hwnd,msg,key,param);
    }
    if(msg!=WM_TIMER) renderer->invalidate();
    RECT dirty{};
    if(msg==WM_TIMER && renderer->motionOnly(ui,dirty)) InvalidateRect(hwnd,&dirty,FALSE);
    else InvalidateRect(hwnd,nullptr,FALSE);
    return 0;
}

// 使用真实的交换和星爆推进指定的重现局，不写入玩家存档。
bool playToEnd(Action mode,uint32_t seed) {
    ui.reset(mode,seed);
    if(ui.mode!=mode || !ui.playing()) return false;
    for(int i=0;i<GEM_STEPS && !ui.over();++i) {
        if(game_can_burst(ui.game)) {
            ui.action(Burst,0);ui.burst({2,2});
        } else {
            Move m=ui.suggested();
            if(!m) return false;
            ui.play(m.a,m.b);
        }
        if(!ui.locked()) return false;
        ui.skip();
    }
    return ui.over();
}
// 隐藏窗口回归测试与真实窗口走同一个消息处理函数。
bool smoke(HWND win) {
    // 走一次真实窗口定时器，确认后台时钟消息能改变可见像素。
    Renderer before;
    before.paint(nullptr,900,600,ui,*art,true);
    lastAmbient=nowMs();
    if(!SetTimer(win,2,30,nullptr)) return false;
    MSG timerMsg{};
    if(GetMessage(&timerMsg,win,WM_TIMER,WM_TIMER)<=0) return false;
    DispatchMessage(&timerMsg);
    KillTimer(win,2);lastAmbient=0;
    renderer->paint(nullptr,900,600,ui,*art,true);
    if(!ui.cycle || renderer->sameImage(before)) return false;
    auto key=[&](int k){ SendMessage(win,WM_KEYDOWN,k,0); };
    auto at=[&](int x,int y){return MAKELPARAM(int(x*scale+ox),int(y*scale+oy));};
    auto drag=[&](int x,int y,int u,int v) {
        SendMessage(win,WM_LBUTTONDOWN,MK_LBUTTON,at(x,y));
        SendMessage(win,WM_MOUSEMOVE,MK_LBUTTON,at(u,v));
        SendMessage(win,WM_LBUTTONUP,0,at(u,v));
    };
    auto click=[&](int x,int y){drag(x,y,x,y);};
    auto cellAt=[&](int r,int c){return std::pair<int,int>(X+c*S+S/2,Y+r*S+S/2);};
    auto cellClick=[&](int r,int c){auto p=cellAt(r,c);click(p.first,p.second);};
    auto cellDrag=[&](int r,int c,int u,int v){auto p=cellAt(r,c),q=cellAt(u,v);drag(p.first,p.second,q.first,q.second);};
    auto finish=[&](){since-=5000;SendMessage(win,WM_TIMER,1,0);};
    constexpr int widths[]={900,1200,1550};
    for(int width:widths) {
        SendMessage(win,WM_SIZE,SIZE_RESTORED,MAKELPARAM(width,800));
        if(ui.playing() || ui.levels()) return false;
        for(int& star:ui.stars) star=0;
        auto pulse=[&](){lastAmbient=nowMs()-48;SendMessage(win,WM_TIMER,2,0);};
        float savedCycle=ui.cycle;
        pulse();if(ui.cycle==savedCycle) return false;
        click(1080,58);if(ui.effects || ui.ambient()) return false;
        savedCycle=ui.cycle;pulse();if(ui.cycle!=savedCycle) return false;
        key('V');if(!ui.ambient()) return false;
        click(180,56);if(!ui.night) return false;
        key('L');if(ui.night) return false;
        click(810,686);if(!ui.help || ui.guide!=ScoreGuide) return false;
        click(368,146);if(ui.guide!=PlayGuide) return false;
        key(VK_RIGHT);if(ui.guide!=ScoreGuide) return false;
        click(445,680);
        if(ui.help || ui.mode!=Cascade || !ui.playing()) return false;
        cellClick(2,2);cellClick(3,2);key(VK_SPACE);
        if(ui.state().lastGain!=90) return false;
        key(VK_F2);click(445,680);
        if(ui.phase!=Review || ui.help) return false;
        key(VK_RIGHT);if(ui.round!=1) return false;
        key(VK_ESCAPE);key(VK_HOME);
        key(VK_F1);key('C');if(ui.help || ui.mode!=Lab || !ui.playing()) return false;
        key(VK_HOME);
        click(275,400);if(!ui.playing() || ui.mode!=Classic) return false;
        click(796,60);if(ui.effects || ui.ambient()) return false;
        click(796,60);if(!ui.effects || !ui.ambient()) return false;
        click(990,160);if(!ui.help || ui.guide!=ScoreGuide) return false;
        key(VK_ESCAPE);
        const Board original=ui.state().board;
        click(174,61);
        key('1');if(memcmp(&ui.state().board,&original,sizeof original)) return false;
        click(174,61);
        if(ui.playing()) return false;
        click(600,426);if(!ui.levels()) return false;
        key(VK_ESCAPE);if(ui.levels()) return false;
        click(367,690);if(ui.menu!=Lessons) return false;
        click(500,285);if(ui.mode!=Cascade || !ui.playing()) return false;
        cellClick(2,2);cellClick(3,2);
        if(ui.phase!=Exchange || ui.state().score!=90) return false;
        key('U');if(!ui.locked() || ui.state().left!=19) return false;
        key(VK_F1);if(!ui.help || ui.ambient()) return false;
        key(VK_F2);if(!ui.help || ui.guide!=ScoreGuide) return false;
        key(VK_ESCAPE);finish();
        key('R');key(VK_RIGHT);
        if(ui.phase!=Review || ui.round!=1) return false;
        key(VK_LEFT);if(ui.round!=0) return false;
        key(VK_ESCAPE);click(900,515);
        if(ui.state().score!=0 || ui.state().left!=20) return false;
        click(540,60);click(585,386);cellDrag(1,2,2,2);
        if(ui.state().score!=50 || ui.mode!=Cross) return false;
        finish();key('D');key(VK_SPACE);key(VK_DOWN);key(VK_SPACE);
        if(ui.phase!=Exchange || ui.state().score!=90) return false;
        finish();key('U');cellDrag(0,0,0,1);
        if(ui.phase!=Bounce || ui.state().left!=20) return false;
        finish();key('N');key('H');if(!ui.hint || ui.mode!=Classic) return false;
        click(183,61);click(600,396);click(954,455);
        if(!ui.levels()) return false;
        key('2');key(VK_RETURN);key('3');key(VK_SPACE);
        if(!ui.levels() || ui.open(1) || ui.open(2)) return false;
        key('1');
        if(ui.mode!=Journey || ui.stage!=0 || !playToEnd(Journey,118)) return false;
        // 8×8 棋盘下提示能稳定通关第一关，这里验证首关至少一星与解锁。
        if(!ui.celebrating() || game_rating(ui.game)<1) return false;
        if(!ui.open(1) || ui.open(2) || !ui.justOpened) return false;
        pulse();if(!ui.prizeMs) return false;
        click(705,709);if(ui.phase!=Review) return false;
        key(VK_ESCAPE);if(!ui.celebrating()) return false;
        click(502,710);if(ui.over() || !ui.open(1)) return false;
        if(!playToEnd(Journey,1) || ui.justOpened) return false;
        click(704,596);
        if(ui.stage!=1 || ui.state().goal!=14 || ui.over()) return false;
        if(!playToEnd(Journey,2) || !ui.open(2) || !ui.justOpened) return false;
        key(VK_RETURN);
        if(ui.stage!=2 || ui.state().goal!=2600 || ui.over()) return false;
        if(!playToEnd(Journey,1) || !ui.celebrating() || ui.nextStage() || ui.completed()!=3) return false;
        click(420,590);if(!ui.levels()) return false;
        click(954,455);if(ui.mode!=Journey || ui.stage!=2 || ui.state().goal!=2600) return false;
        key('A');key('2');if(ui.stage!=1 || ui.state().goal!=14) return false;
        key('C');if(ui.mode!=Lab || ui.crystalAt({1,1})!=CR_ROW) return false;
        if(!ui.hint) return false;
        cellDrag(3,0,3,1);
        if(!ui.locked() || game_frame(ui.game,0)->born.cell[3][0]!=CR_PRISM) return false;
        key(VK_SPACE);
        if(ui.crystalAt({5,0})!=CR_PRISM) return false;
        key('U');
        cellDrag(1,1,2,1);
        if(!ui.locked() || !(game_frame(ui.game,0)->effects&POWER_LINE)) return false;
        key(VK_SPACE);key('R');if(ui.phase!=Review) return false;
        key(VK_ESCAPE);key('U');if(ui.crystalAt({1,1})!=CR_ROW) return false;
        key(VK_HOME);key('2');
        if(!ui.levels()) return false;
        click(262,426);
        if(ui.mode!=Journey || !ui.power() || ui.stage!=0) return false;
        click(906,60); if(ui.speed!=(width==900?1:width==1200?2:0)) return false;
        key('Y');
        if(ui.mode!=Daily || ui.day!=today() || ui.state().left!=15) return false;
        const Board opening=ui.state().board;
        for(int j=0;j<3 && !game_can_burst(ui.game);++j) {
            Move m=ui.suggested();
            if(!m) return false;
            cellDrag(m.a.r,m.a.c,m.b.r,m.b.c);
            if(!ui.locked()) return false;
            key(VK_SPACE);
        }
        if(!game_can_burst(ui.game)) return false;
        int left=ui.state().left;
        click(910,446); if(!ui.aiming) return false;
        key(VK_ESCAPE);if(ui.aiming) return false;
        key('B');cellClick(3,3);
        if(ui.phase!=Resolve || ui.state().left!=left-1 || game_frame(ui.game,0)->count<GEM_BURST_CELLS) return false;
        key(VK_RETURN);key('U');
        if(!game_can_burst(ui.game) || ui.state().left!=left) return false;
        click(175,60);key('1');if(ui.mode!=Classic) return false;
        key(VK_HOME);click(928,406);if(ui.mode!=Daily || ui.state().left!=left) return false;
        click(901,632);
        if(ui.state().left!=15 || memcmp(&opening,&ui.state().board,sizeof opening)) return false;
        key(VK_ESCAPE);if(ui.playing()) return false;
        key('2');key('2');
        Move iceHint=ui.suggested();
        cellDrag(iceHint.a.r,iceHint.a.c,iceHint.b.r,iceHint.b.c);
        if(!ui.locked()) return false;
        key(VK_HOME);
        if(ui.playing() || ui.locked()) return false;
        int iceScore=ui.state().score;
        key('2');key('2');
        if(ui.state().score!=iceScore || !game_can_undo(ui.game)) return false;
        key('U');key(VK_HOME);
    }
    // 独立临时文件验证关卡解锁随设置保存，完全避开玩家的配置目录。
    Profile test;
    wchar_t dir[MAX_PATH]{};
    DWORD n=GetTempPathW(MAX_PATH,dir);
    if(!n || n>=MAX_PATH || !GetTempFileNameW(dir,L"GML",0,test.filename)) return false;
    ui.recordDirty=true;test.save();
    for(int& rating:ui.stars) rating=0;
    test.readValues();
    DeleteFileW(test.filename);
    return !ui.recordDirty && ui.completed()==3 && ui.open(2);
}
bool capture() {
    CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
    auto save=[&](const wchar_t* name) {
        renderer->invalidate();
        renderer->paint(nullptr,W,H,ui,*art,true);
        return renderer->save(name,png);
    };
    ui.navigate(Page::Start);
    if(!save(L"home.png")) return false;
    act(Theme);if(!save(L"evening.png")) return false;act(Theme);
    ui.hot=Journey;ui.cycle=.28f;
    if(!save(L"hover.png")) return false;
    ui.hot=None;ui.cycle=0;
    act(Score);if(!save(L"rules.png")) return false;
    ui.guide=KeyGuide;if(!save(L"keys.png")) return false;
    act(Help);act(Journey);if(!save(L"levels.png")) return false;
    ui.reset(Lab,17);
    if(!save(L"lab.png")) return false;
    ui.down={4,4};ui.hover={4,3};
    if(!save(L"preview.png")) return false;
    ui.pointerUp(ui.hover);ui.tick(SwapMs+125);
    if(!save(L"prism.png")) return false;
    ui.skip();ui.reset(Classic,17);
    ui.play({3,0},{3,1});ui.skip();
    if(!save(L"crafted.png")) return false;
    ui.reset(Classic,37);
    if(!save(L"classic.png")) return false;
    ui.reset(Cascade,10);
    if(!save(L"start.png")) return false;
    auto detail=[&](const wchar_t* name) {
        Bitmap bmp(870,870,PixelFormat32bppPARGB);
        { Graphics g(&bmp);g.ScaleTransform(1.5f,1.5f);g.TranslateTransform(-120.f,-118.f); render(g,ui,*art); }
        return bmp.Save(name,&png,nullptr)==Ok;
    };
    if(!detail(L"beforeBoard.png")) return false;
    ui.select({2,2});ui.select({3,2});
    if(!ui.locked() || game_frame_count(ui.game)!=2) return false;
    ui.tick(SwapMs+140);if(!save(L"first.png") || !detail(L"blueBoard.png")) return false;
    ui.tick(SwapMs+355);if(!save(L"fall.png")) return false;
    ui.tick(SwapMs+RoundMs+140);if(!save(L"second.png") || !detail(L"redBoard.png")) return false;
    ui.tick(4000);if(!save(L"end.png")) return false;
    act(Score);if(!save(L"earned.png")) return false;act(Help);
    act(Replay);act(Undo);if(!save(L"review.png")) return false;
    act(Replay);act(Undo);ui.play({0,0},{0,1});ui.tick(900);
    if(!save(L"invalid.png")) return false;
    act(Cross);ui.play({1,2},{2,2});ui.tick(SwapMs+150);
    if(!save(L"cross.png") || !detail(L"crossBoard.png")) return false;
    ui.tick(2000);act(Help);if(!save(L"help.png")) return false;
    act(Help);ui.reset(Classic,37);
    while(!ui.over()) {
        Move m=ui.suggested();
        if(!m || game_play(ui.game,m.a,m.b)!=GEM_PLAYED)return false;
    }
    ui.finishMove();ui.prizeMs=1800;
    if(!save(L"finish.png")) return false;
    ui.stage=0;if(!playToEnd(Journey,1)) return false;
    ui.prizeMs=1800;ui.cycle=.265f;
    if(!ui.victory() || !ui.stars[0] || !save(L"passed.png")) return false;
    act(Journey);
    if(!save(L"map.png")) return false;
    ui.chooseMenu(1,6);
    if(!save(L"ice.png")) return false;
    for(int i=0;i<4 && !game_can_burst(ui.game);++i) {
        Move move=ui.suggested();ui.play(move.a,move.b);ui.skip();
    }
    if(!game_can_burst(ui.game)) return false;
    act(Burst);ui.hover={3,3};
    if(!save(L"aim.png")) return false;
    ui.burst(ui.hover);ui.tick(201);
    if(!save(L"burst.png")) return false;
    ui.skip();ui.reset(Daily,today());
    if(!save(L"daily.png")) return false;
    if(!playToEnd(Daily,today())) return false;
    ui.prizeMs=1500;if(!save(L"complete.png")) return false;
    ui.stage=1;if(!playToEnd(Journey,1)) return false;
    ui.prizeMs=1700;if(!save(L"two.png")) return false;
    act(Reset);if(!playToEnd(Journey,1)) return false;
    ui.prizeMs=1500;act(Theme);if(!save(L"summit.png")) return false;act(Theme);
    ui.stage=0;ui.reset(Journey,42);
    return save(L"journey.png");
}
// 按正常顺序逐帧合成，和每次清空缓存重新合成的画面逐字节核对。
int verifyFrames() {
    Renderer reference;
    FILE* log=nullptr;
    if(fopen_s(&log,"frames.txt","w") || !log) return 1;
    int frames=0;
    const int widths[]={900,1740,1920};
    for(int w:widths) {
        int h=w==900?800:w==1920?1080:1160;
        auto check=[&]() {
            renderer->paint(nullptr,w,h,ui,*art,false);
            reference.invalidate();
            reference.paint(nullptr,w,h,ui,*art,false);
            ++frames;
            if(renderer->sameImage(reference)) return true;
            fprintf(log,"FAIL %d size=%dx%d phase=%d round=%d ms=%d\n",frames,w,h,ui.phase,ui.round,ui.ms);
            fclose(log);
            return false;
        };
        ui.navigate(Page::Start);renderer->invalidate();
        if(!check()) return 2;
        for(int i=0;i<8;++i) {ui.cycle=i/8.f;if(!check()) return 2;}
        ui.night=true;renderer->invalidate();if(!check()) return 2;
        ui.night=false;renderer->invalidate();if(!check()) return 2;
        ui.hot=Daily;renderer->invalidate();
        if(!check()) return 2;
        act(Score);renderer->invalidate();if(!check()) return 2;
        act(Help);act(Journey);renderer->invalidate();if(!check()) return 2;
        ui.chooseCard(0,11);renderer->invalidate();if(!check()) return 2;
        for(int i=0;i<8;++i) {ui.cycle=i/8.f;if(!check()) return 2;}
        ui.effects=false;renderer->invalidate();if(!check()) return 2;
        ui.effects=true;renderer->invalidate();if(!check()) return 2;
        ui.reset(Cascade,10);renderer->invalidate();
        if(!check()) return 2;
        ui.play({2,2},{3,2});renderer->invalidate();
        for(int t=0;t<=1240;t+=53) {ui.tick(t);if(!check()) return 2;}
        ui.reset(Lab,17);renderer->invalidate();
        if(!check()) return 2;
        ui.play({1,1},{2,1});renderer->invalidate();
        for(int t=0;t<=1250;t+=63) {ui.tick(t);if(!check()) return 2;if(!ui.locked()) break;}
        ui.skip();ui.reset(Classic,17);renderer->invalidate();
        ui.play({3,0},{3,1});
        for(int t=0;t<=1100;t+=59) {ui.tick(t);if(!check()) return 2;if(!ui.locked()) break;}
        ui.skip();ui.stage=0;if(!playToEnd(Journey,1)) return 3;
        renderer->invalidate();
        for(int i=0;i<12;++i) {ui.advanceAmbient(92);if(!check()) return 2;}
        act(Sparkles);renderer->invalidate();if(!check()) return 2;
        act(Sparkles);renderer->invalidate();if(!check()) return 2;
        act(Replay);renderer->invalidate();if(!check()) return 2;
        act(Replay);renderer->invalidate();if(!check()) return 2;
        ui.stage=1;ui.reset(Journey,6);renderer->invalidate();
        if(!check()) return 2;
        Move m=ui.suggested();ui.play(m.a,m.b);renderer->invalidate();
        for(int t=0;t<=910;t+=71) {ui.tick(t);if(!check()) return 2;}
        ui.skip();
        for(int k=0;k<8 && !game_can_burst(ui.game);++k) {
            Move step=ui.suggested();if(!step) break;
            ui.play(step.a,step.b);ui.skip();
        }
        if(!game_can_burst(ui.game)) {fclose(log);return 3;}
        act(Burst);renderer->invalidate();
        if(!check()) return 2;
        for(int i=0;i<6;++i) {
            RECT rc{};ui.hover={i,5-i};
            if(!renderer->hover(rc)) {fclose(log);return 4;}
            if(!check()) return 2;
        }
        ui.burst({3,3});renderer->invalidate();
        for(int t=0;t<=2200;t+=80) {ui.tick(t);if(!check()) return 2;if(!ui.locked()) break;}
    }
    fprintf(log,"PASS %d frames\n",frames);fclose(log);return 0;
}

// 固定时间轴，包含交换、两轮消除、下落，渲染到离屏目标并等待 GDI 完成。
// 不用真实显示器刷新率计时。结果表示 CPU 合成开销，不等于屏幕帧率。
int benchmark(HINSTANCE inst) {
    (void)inst;
    FILE* out=nullptr;
    if(fopen_s(&out,"bench.txt","w") || !out) return 1;
    const int widths[]={1200,1740,2280};
    for(int w:widths) {
        int h=w*2/3;
        fit(w,h);
        HDC screen=GetDC(nullptr);
        HDC dc=CreateCompatibleDC(screen);
        HBITMAP image=CreateCompatibleBitmap(screen,w,h);
        auto prev=SelectObject(dc,image);
        ReleaseDC(nullptr,screen);
        LARGE_INTEGER freq, start, finish;
        QueryPerformanceFrequency(&freq);
        const int samples=90;
        double timings[samples],total=0;
        for(int i=-5;i<samples;++i) {
            if(i==-5 || i==0) {
                ui.reset(Cascade,10);ui.play({2,2},{3,2});
            }
            ui.tick(i<0 ? i+5 : i*(SwapMs+RoundMs*2)/samples);
            QueryPerformanceCounter(&start);
            renderer->paint(dc,w,h,ui,*art,false);
            GdiFlush();
            QueryPerformanceCounter(&finish);
            if (i<0) continue;
            double elapsed=1000.*double(finish.QuadPart-start.QuadPart)/double(freq.QuadPart);
            total+=elapsed;
            int j=i;
            while(j>0 && timings[j-1]>elapsed) {timings[j]=timings[j-1];--j;}
            timings[j]=elapsed;
        }
        fprintf(out,"%dx%d samples=%d mean=%.3f ms median=%.3f ms p95=%.3f ms max=%.3f ms\n",
            w,h,samples,total/samples,timings[samples/2],timings[85],timings[samples-1]);
        // 单独测量首页浮动装饰与棋盘待机闪光，排除首次建缓存的成本。
        for(int page=0;page<2;++page) {
            if(page==0) ui.navigate(Page::Start); else ui.reset(Classic,17);
            renderer->invalidate();renderer->paint(dc,w,h,ui,*art,true);
            double sum=0,peak=0;
            for(int i=0;i<60;++i) {
                ui.cycle=(i+1)/60.f;
                QueryPerformanceCounter(&start);
                renderer->paint(dc,w,h,ui,*art,true);
                GdiFlush();
                QueryPerformanceCounter(&finish);
                double cost=1000.*double(finish.QuadPart-start.QuadPart)/double(freq.QuadPart);
                sum+=cost;if(cost>peak) peak=cost;
            }
            fprintf(out,"  %s mean=%.3f ms max=%.3f ms\n",page?"board idle":"home loop",sum/60,peak);
        }
        fflush(out);
        SelectObject(dc,prev);DeleteObject(image);DeleteDC(dc);
    }
    fclose(out);
    return 0;
}


int run(HINSTANCE inst,PWSTR cmd,int show) {
    Art assets;art=&assets;
    Renderer cache;renderer=&cache;
    if(!assets.scene || assets.scene->GetLastStatus()!=Ok || !assets.evening || assets.evening->GetLastStatus()!=Ok) return 7;
    if(!wcscmp(cmd,L"--preview") || !wcscmp(cmd,L"--prize") || !wcscmp(cmd,L"--night")) {
        // 按 20 帧/秒导出一个动画周期的原始 BGRA 帧，便于离线复测。
        bool victory=!wcscmp(cmd,L"--prize");
        ui.night=!wcscmp(cmd,L"--night");
        ui.navigate(Page::Start);
        if(victory && (!playToEnd(Journey,1) || !ui.celebrating())) return 2;
        FILE* file=nullptr;
        if(fopen_s(&file,victory?"prize.bgra":ui.night?"night.bgra":"home.bgra","wb") || !file) return 1;
        for(int i=0;i<120;++i) {
            ui.cycle=i/120.f;ui.prizeMs=i*50;
            renderer->paint(nullptr,900,600,ui,*art,false);
            if(!renderer->writeFrame(file)) {fclose(file);return 2;}
        }
        return fclose(file)?1:0;
    }
    if(!wcscmp(cmd,L"--verify")) return verifyFrames();
    if(!wcscmp(cmd,L"--bench")) return benchmark(inst);
    if(!wcscmp(cmd,L"--capture")) return capture()?0:5;
    WNDCLASS wc{};
    wc.hInstance=inst;wc.lpfnWndProc=proc;wc.lpszClassName=L"GemLab";
    wc.hIcon=LoadIcon(inst,MAKEINTRESOURCE(1));
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW);RegisterClass(&wc);
    RECT area{};SystemParametersInfo(SPI_GETWORKAREA,0,&area,0);
    int w=area.right-area.left,h=area.bottom-area.top;
    float k=(h-80.f)/H;
    if(k>1.45f) k=1.45f;
    if(k*W>w-42) k=(w-42.f)/W;
    RECT rc{0,0,LONG(W*k),LONG(H*k)};
    AdjustWindowRect(&rc,WS_OVERLAPPEDWINDOW,FALSE);
    int bw=rc.right-rc.left,bh=rc.bottom-rc.top;
    if(wcscmp(cmd,L"--smoke")) profile.load();
    ui.navigate(Page::Start);
    HWND win=CreateWindow(wc.lpszClassName,L"宝石消消乐",WS_OVERLAPPEDWINDOW,area.left+(w-bw)/2,
        area.top+(h-bh)/2,bw,bh,nullptr,nullptr,inst,nullptr);
    if(!win) return 1;
    if(!wcscmp(cmd,L"--smoke")) {
        bool ok=smoke(win);DestroyWindow(win);return ok?0:6;
    }
    ShowWindow(win,show);
    MSG msg{};
    // 菜单和待机使用低频的普通窗口定时器。失焦、最小化、弹窗、操作动画中停用。
    int interval=0;
    // 交换、消除按独立的高精度时钟推进。
    constexpr double step=1000.0/60;
    HANDLE timer=CreateWaitableTimerExW(nullptr,nullptr,0x2,TIMER_MODIFY_STATE|SYNCHRONIZE);
    if(!timer) timer=CreateWaitableTimerW(nullptr,FALSE,nullptr);
    for(;;) {
        int desired=ui.ambient() && !IsIconic(win) && GetForegroundWindow()==win?
            (ui.playing() && !ui.celebrating()?48:30):0;
        if(desired!=interval) {
            if(interval) KillTimer(win,2);
            interval=desired;
            lastAmbient=interval?nowMs():0;
            if(interval) SetTimer(win,2,interval,nullptr);
        }
        if(ui.locked() && !ui.help && !IsIconic(win)) {
            double remaining=nextFrame-nowMs();
            if(remaining<=0) {
                SendMessage(win,WM_TIMER,1,0);
                UpdateWindow(win);
                nextFrame+=step;
                if(nextFrame<nowMs()-step) nextFrame=nowMs();
                if(!PeekMessage(&msg,nullptr,0,0,PM_REMOVE)) continue;
            } else {
                LARGE_INTEGER due{};
                due.QuadPart=-LONGLONG(remaining*10000+1);
                bool armed=timer && SetWaitableTimer(timer,&due,0,nullptr,nullptr,FALSE);
                MsgWaitForMultipleObjectsEx(armed?1:0,armed?&timer:nullptr,armed?INFINITE:DWORD(remaining+1),
                                            QS_ALLINPUT,MWMO_INPUTAVAILABLE);
                if(!PeekMessage(&msg,nullptr,0,0,PM_REMOVE)) continue;
            }
            if(msg.message==WM_QUIT) break;
        } else {
            if(!ui.locked() && ui.recordDirty && !PeekMessage(&msg,nullptr,0,0,PM_NOREMOVE)) profile.save();
            if(GetMessage(&msg,nullptr,0,0)<=0) break;
        }
        TranslateMessage(&msg);DispatchMessage(&msg);
    }
    if(timer) CloseHandle(timer);
    PlaySound(nullptr,nullptr,0);
    return 0;
}
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR cmd,int show) {
    // 去掉命令行首尾空白：PowerShell 的 Start-Process -ArgumentList 传单个参数
    // 会拼出尾随空格，而下面各模式都用 wcscmp 精确匹配，空白会导致误入游戏窗口。
    if(cmd) {
        while(*cmd==L' ' || *cmd==L'\t') ++cmd;
        size_t len=wcslen(cmd);
        while(len && (cmd[len-1]==L' ' || cmd[len-1]==L'\t')) cmd[--len]=L'\0';
    }
    if(!wcscmp(cmd,L"--test")) return runTests();
    if(!ui.game) return 8;
    SetProcessDPIAware();
    ULONG_PTR token;
    GdiplusStartupInput init;
    if(GdiplusStartup(&token,&init,nullptr)!=Ok) return 1;
    int code=run(inst,cmd,show);
    GdiplusShutdown(token);
    return code;
}
