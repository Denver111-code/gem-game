# 宝石消消乐 v2（C17 核心与 C++17 界面）

## 启动与构建
Windows x64 可直接运行压缩包中的 宝石消消乐.exe。星空背景和图标已打包到 EXE；程序用 GDI+ 绘制棋盘、五种宝石、特殊宝石标记和控件，使用内存 PCM 波形生成提示音。默认关闭音效，不依赖网络或外部资源目录。

用 Visual Studio 打开 GemLab.sln，选择 x64 下的 Debug 或 Release，按 Ctrl+F5。需安装“使用 C++ 的桌面开发”和 Windows SDK。本机实测 VS Community 18、工具集 v145。VS 2022 对应 v143 配置未实测。解决方案包含 GemLab（启动项目）和 GemCore（静态库）。请运行 GemLab。两个项目都采用 /utf-8。重新编译时请保留 Assets.rc、GemLab.ico 和 Valley.png，输出在 bin 下相应配置目录。

## 操作
- 鼠标点选两颗上下或左右相邻的宝石，或者朝相邻格拖动。点同一格取消，远处点选可改选。键盘可用方向键移动，按空格或 Enter 选择。
- 20 步内达到 1,000 分即通关。有效交换扣 1 步，无效交换回弹，不计分不扣步。每轮得分 = 去重后的消除格数 × 10 × 本轮序号。每次新交换从第 1 轮开始。
- H 提示，U 撤销一步，**Shift+U 撤销本局全部有效交换**，R 逐轮回放最近的有效交换。左右键翻轮，Esc 或 R 退出回放。撤销后清空回放，避免误看已撤销的过程；撤销时分数、步数、随机种子和回放栈一并恢复。
- N 随机新局，D 连消演示，T 交叉演示，**P 扩展模式**。重开或切换模式会清空进度。M 切换音效，F1 打开玩法，Esc 关闭帮助或取消选择。
- 扩展模式中，四连生成炸弹（触发时清除周围 3×3），五连生成彩虹（触发时清除全场同色），L/T 形连通域生成炸弹；用四邻域 BFS 识别连通区域。特殊宝石只在扩展模式生成，经典挑战、连消演示、交叉演示的规则和固定种子结果不变。
- 动画期间锁定棋盘。按 F1 会暂停，关闭帮助后继续。新局无初始匹配并保证可走，遇到无解局面会重新生成棋盘。

## 课堂演示（行列从 1 开始）
1. 按 D，交换第一行左上角两格。棋盘还原，剩余 20 步。接着交换第 3 列的第 3、4 行。蓝三连得 30 分，红三连得 60 分，余 19 步。R 查看两轮，Esc 返回，U 还原后可重复操作。
2. 按 T，向下拖动第 2 行第 3 列的紫宝石。交叉中心只进队一次，5 颗共得 50 分。按 R 可停在高亮画面。
3. 按 P 进入扩展模式，用 H 找到四连或五连交换，观察炸弹（金色圆环）或彩虹（青色圆环）生成；再次消除该格即可看到范围清除。按 Shift+U 可一次撤回本局全部交换。

## 代码分工

| 目录或文件 | 编译方式 | 内容 |
| --- | --- | --- |
| core/Game.c | C17 | 建盘、校验、试交换、匹配、消除、下落、级联、分数、提示、撤销与终局；新增图搜索、特殊宝石规划与展开、多步撤销 |
| core/Structures.c | C17 | 自行实现循环队列、顺序栈与动态顺序表 |
| core/Game.h | C 和 C++ 共用 | 公开函数、只读状态与回放帧。C++ 使用 extern "C" 链接；新增特殊宝石类型查询 |
| core/Internal.h | C 核心内部 | 私有棋局结构与白盒测试接口 |
| ui/Main.cpp、ui/Session.h | C++17 | 窗口、输入、声音、动画阶段和回放控制；新增 P 扩展模式与 Shift+U |
| ui/View.cpp、ui/Art.cpp | C++17 | GDI+ 绘制、宝石切面和操作区；新增特殊宝石标记 |
| tests/Tests.c | C17 | 不依赖窗口的 23 组逻辑与数据结构测试 |

GemCore.vcxproj 使用 /TC /std:c17 生成 GemCore.lib。GemLab.vcxproj 以 /TP /std:c++17 编译用户界面，并引用该库。Tests.c 单独指定为 C。C++ 只拥有 Game* 句柄，不直接改动棋局，也不分配或释放回放数组。程序退出时 Session 调用 game_destroy。Game.c 和 Structures.c 均不依赖 Windows 或 C++ 头文件。

game_play 在副本上结算整个回合，成功后才替换原状态和旧回放。界面读 game_state 和 game_frame 返回的只读数据。下一次交换、撤销、重开或退出前结束引用。每轮分数由 C 核心计算，UI 仅读取 scoreBefore 和 scoreAfter。特殊宝石标记放在 Board.power 平行数组中，颜色仍存在 cell 里，标记随下落移动，新补宝石为普通格。

## 独立编译纯 C 核心与测试

在工程所在目录打开 Visual Studio 的 x64 开发者命令提示符，运行以下命令。无需编译任何 .cpp 文件。

```bat
cl /nologo /TC /std:c17 /utf-8 /W4 /D_CRT_SECURE_NO_WARNINGS /DGEM_TEST_MAIN core\Game.c core\Structures.c tests\Tests.c /Fe:CoreTests.exe
CoreTests.exe
```

使用 GCC 时可改用以下命令。

```sh
gcc -std=c17 -Wall -Wextra -Werror -pedantic -DGEM_TEST_MAIN core/Game.c core/Structures.c tests/Tests.c -o CoreTests.exe
./CoreTests.exe
```

成功时进程退出码为 0，当前目录下的 tests.txt 最后一行应是 23/23 PASS。原有 17 组测试全部保留，第 18 组证明多步撤销与快照一致，第 19 组证明四连/五连/L/T 形判定，第 20、21 组证明炸弹与彩虹的展开范围和计分公式，第 22 组证明端点四连与另一端五连时优先生成彩虹，第 23 组证明连锁炸弹与初始队列重叠时格子不漏消。

## 复测
在压缩包根目录打开 PowerShell。下列命令会在当前工作目录覆盖同名日志或截图。
```powershell
foreach ($option in '--test','--smoke','--capture') {
    $process = Start-Process -FilePath .\宝石消消乐.exe -ArgumentList $option -Wait -PassThru
    Write-Output "$option $($process.ExitCode)"
}
Get-Content .\tests.txt -Encoding UTF8
```
退出码 0 表示成功。--test 检查 23 组逻辑测试，含 500 局回归。--smoke 向隐藏游戏窗口发送鼠标、键盘及尺寸消息，验证 P 扩展模式、撤销全部以及回放中撤销全部会先退出回放。--capture 使用窗口的绘制函数导出界面和棋盘特写，供报告与答辩使用。
