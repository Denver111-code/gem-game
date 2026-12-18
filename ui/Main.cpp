#include "Art.h"
#include <windowsx.h>
#include <mmsystem.h>
#include <cwchar>
#pragma comment(lib,"winmm.lib")
using namespace gem;
extern "C" int runTests(void);

namespace {
Session ui;
Art* art=nullptr;
ULONGLONG since=0;
int pausedAt=0;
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
    ui.action(a,static_cast<uint32_t>(GetTickCount64()));
    if (wasHelp!=ui.help && ui.locked()) {
        if(ui.help) pausedAt=int(GetTickCount64()-since);
        else since=GetTickCount64()-pausedAt;
    }
    if (ok && a!=Help) chime(2);
    if (a==Sound && !ui.sound) PlaySound(nullptr,nullptr,0);
}
void begin(HWND hwnd) {
    if(!ui.locked()) return;
    since=GetTickCount64();SetTimer(hwnd,1,16,nullptr);
    chime(ui.phase==Bounce?0:3);
}
void keyEvent(HWND hwnd,WPARAM k) {
    if (ui.help) {if(k==VK_ESCAPE || k==VK_F1 || k==VK_RETURN) act(Help);return;}
    if(k==VK_F1) {act(Help);return;}
    if(k=='M') {act(Sound);return;}
    if(ui.locked()) return;
    ui.hot=None;ui.down={};
    if (ui.phase==Review) {
        if(k==VK_LEFT) act(Hint);
        if(k==VK_RIGHT) act(Undo);
        if(k=='U' && (GetKeyState(VK_SHIFT)&0x8000)) act(UndoAll);
        if(k==VK_ESCAPE || k=='R' || k==VK_RETURN) act(Replay);
        return;
    }
    switch(k) {
    case 'N':act(Classic);break;
    case 'D':act(Cascade);break;
    case 'T':act(Cross);break;
    case 'H':act(Hint);break;
    case 'U':if(GetKeyState(VK_SHIFT)&0x8000) act(UndoAll); else act(Undo); break;
    case 'P':act(Arcade);break;
    case 'R':act(Replay);break;
    case VK_ESCAPE: ui.selected={};ui.hint={};ui.keyboard=false;ui.tell(L"已取消选择");break;
    case VK_SPACE:case VK_RETURN: ui.keyboard=true;ui.select(ui.cursor);begin(hwnd);break;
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
        if(rc.right>0 && rc.bottom>0) {
            Bitmap back(rc.right,rc.bottom,PixelFormat32bppPARGB);
            {
                Graphics g(&back);g.Clear(0xff070e23);
                g.TranslateTransform(ox,oy);g.ScaleTransform(scale,scale);
                render(g,ui,*art);
            }
            Graphics front(dc);front.DrawImage(&back,0,0,rc.right,rc.bottom);
        }
        EndPaint(hwnd,&ps);return 0;
    }
    case WM_MOUSEMOVE:case WM_LBUTTONDOWN:case WM_LBUTTONUP: {
        int x=int((GET_X_LPARAM(param)-ox)/scale),y=int((GET_Y_LPARAM(param)-oy)/scale);
        Pos p=hitCell(x,y);Action a=hitButton(x,y);
        bool hand=ui.help || (a!=None && ui.enabled(a)) ||
                   (ui.phase==Idle && !ui.over() && p.valid());
        SetCursor(LoadCursor(nullptr,hand?IDC_HAND:IDC_ARROW));
        if (msg==WM_MOUSEMOVE) {
            if(p==ui.hover && a==ui.hot && !ui.keyboard) return 0;
            TRACKMOUSEEVENT track{sizeof(track),TME_LEAVE,hwnd,0};TrackMouseEvent(&track);
            ui.hover=p;ui.hot=a;ui.keyboard=false;
        } else if (msg==WM_LBUTTONDOWN) {
            ui.keyboard=false;
            if(ui.help) act(Help);
            else if(a!=None) { if(a!=ui.mode) act(a); }
            else if(ui.phase==Idle && p.valid() && !ui.over()) {
                ui.down=p;ui.cursor=p;ui.hover=p;SetCapture(hwnd);
            }
        } else if (ui.down.valid()) {
            ui.pointerUp(p);ReleaseCapture();
            if(p.valid())ui.cursor=p;
            begin(hwnd);
        }
        break;
    }
    case WM_MOUSELEAVE:ui.hot=None;ui.hover={};break;
    case WM_CAPTURECHANGED:ui.down={};break;
    case WM_KEYDOWN:
        if ((param&(1L<<30)) && (key<VK_LEFT || key>VK_DOWN)) return 0;
        keyEvent(hwnd,key);break;
    case WM_TIMER:
        if (ui.help) return 0;
        ui.tick(int(GetTickCount64()-since));
        if (ui.phase==Resolve && ui.round!=ui.announced) {
            ui.announced=ui.round;chime(4+ui.round%5);
        }
        if(!ui.locked()) KillTimer(hwnd,1);
        break;
    case WM_DESTROY:KillTimer(hwnd,1);PostQuitMessage(0);return 0;
    default:return DefWindowProc(hwnd,msg,key,param);
    }
    InvalidateRect(hwnd,nullptr,FALSE);
    return 0;
}

// 隐藏窗口回归测试与真实窗口走同一个消息处理函数。
bool smoke(HWND win) {
    auto key=[&](int k){ SendMessage(win,WM_KEYDOWN,k,0); };
    auto at=[&](int x,int y){return MAKELPARAM(int(x*scale+ox),int(y*scale+oy));};
    auto drag=[&](int x,int y,int u,int v) {
        SendMessage(win,WM_LBUTTONDOWN,MK_LBUTTON,at(x,y));
        SendMessage(win,WM_MOUSEMOVE,MK_LBUTTON,at(u,v));
        SendMessage(win,WM_LBUTTONUP,0,at(u,v));
    };
    auto click=[&](int x,int y){drag(x,y,x,y);};
    auto finish=[&](){since-=5000;SendMessage(win,WM_TIMER,1,0);};
    constexpr int widths[]={900,1200,1550};
    for(int width:widths) {
        SendMessage(win,WM_SIZE,SIZE_RESTORED,MAKELPARAM(width,800));
        key('D');click(365,363);click(365,453);
        if(ui.phase!=Exchange || ui.state().score!=90) return false;
        key('U');if(!ui.locked() || ui.state().left!=19) return false;
        key(VK_F1);if(!ui.help) return false;
        key(VK_ESCAPE);finish();
        key('R');key(VK_RIGHT);
        if(ui.phase!=Review || ui.round!=1) return false;
        key(VK_LEFT);if(ui.round!=0) return false;
        // 回放中撤销全部：先退出回放，再真正撤销本局交换
        if(game_undo_count(ui.game)<1) return false;
        ui.action(UndoAll,0);
        if(ui.phase!=Idle || game_undo_count(ui.game)!=0 || ui.state().score!=0) return false;
        key(VK_ESCAPE);click(900,515);
        if(ui.state().score!=0 || ui.state().left!=20) return false;
        click(1000,165);drag(365,273,365,363);
        if(ui.state().score!=50 || ui.mode!=Cross) return false;
        finish();key('D');key(VK_SPACE);key(VK_DOWN);key(VK_SPACE);
        if(ui.phase!=Exchange || ui.state().score!=90) return false;
        finish();key('U');drag(185,183,275,183);
        if(ui.phase!=Bounce || ui.state().left!=20) return false;
        finish();key('N');key('H');if(!ui.hint || ui.mode!=Classic) return false;
        key('P');if(ui.mode!=Arcade) return false;
        int scoreBefore=ui.state().score;
        for(int i=0;i<3;++i) {
            Move m=ui.suggested();
            if(!m || game_play(ui.game,m.a,m.b)!=GEM_PLAYED) return false;
        }
        if(game_undo_count(ui.game)!=3) return false;
        ui.action(UndoAll,0);
        if(game_undo_count(ui.game)!=0 || ui.state().score!=scoreBefore) return false;
    }
    return true;
}
bool capture() {
    CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
    auto save=[&](const wchar_t* name) {
        Bitmap bmp(W,H,PixelFormat32bppPARGB);
        { Graphics g(&bmp);render(g,ui,*art); }
        return bmp.Save(name,&png,nullptr)==Ok;
    };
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
    ui.tick(SwapMs+580);if(!save(L"fall.png")) return false;
    ui.tick(SwapMs+RoundMs+140);if(!save(L"second.png") || !detail(L"redBoard.png")) return false;
    ui.tick(4000);if(!save(L"end.png")) return false;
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
    ui.tell(L"挑战结束");
    return save(L"finish.png");
}
int run(HINSTANCE inst,PWSTR cmd,int show) {
    Art assets;art=&assets;
    if(!assets.scene || assets.scene->GetLastStatus()!=Ok) return 7;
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
    act(Classic);
    HWND win=CreateWindow(wc.lpszClassName,L"宝石消消乐",WS_OVERLAPPEDWINDOW,area.left+(w-bw)/2,
        area.top+(h-bh)/2,bw,bh,nullptr,nullptr,inst,nullptr);
    if(!win) return 1;
    if(!wcscmp(cmd,L"--smoke")) {
        bool ok=smoke(win);DestroyWindow(win);return ok?0:6;
    }
    ShowWindow(win,show);
    MSG msg{};
    while (GetMessage(&msg,nullptr,0,0)>0) {TranslateMessage(&msg);DispatchMessage(&msg);}
    PlaySound(nullptr,nullptr,0);
    return 0;
}
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR cmd,int show) {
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
