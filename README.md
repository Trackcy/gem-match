# gem-match —— 宝石消消乐

数据结构综合实训项目。用 C 语言实现一款带图形界面的宝石消消乐游戏，重点是用**二维数组、队列、栈、线性表**承担游戏中的状态与算法职责。

> 规则：玩家交换上下或左右相邻的两个宝石，交换后横向或纵向连成 3 个及以上同类宝石才算有效；消除后上方宝石下落、顶部补入新宝石；若补入后再次形成匹配则继续级联（Cascade）。

---

## 一、目录结构
gem-match/ ├─ include/ 头文件（接口已冻结，实现时不要改） │ ├─ board.h 棋盘：二维数组 │ ├─ queue.h 待消除集合：循环队列 │ ├─ match.h 匹配、级联、消除 │ ├─ undo.h 撤销：栈 │ ├─ log.h 得分日志：线性表 │ ├─ input.h 输入事件类型 │ ├─ view.h 图形界面接口 │ └─ game.h 游戏状态机 ├─ src/ │ ├─ board.c 陈盈盈：棋盘初始化/交换/下落 │ ├─ match.c 陈盈盈：匹配判定/收集/级联消除 │ ├─ queue.c 陈盈盈：队列 │ ├─ undo.c 贺童童：撤销栈 │ ├─ log.c 程可欣：得分日志 │ ├─ game.c 程可欣：控制器状态机 │ ├─ main.c 程可欣：主循环入口 │ └─ view.c 王佳欣：图形界面与鼠标输入（Win32 GDI） ├─ Makefile 程可欣：构建脚本 └─ README.md

---

## 二、构建与运行

环境：Windows + MinGW-w64（gcc）。

在仓库根目录执行：

```powershell
mingw32-make          # 编译出 gem-match.exe（装了 make 就直接用 make）
./gem-match.exe       # 运行
mingw32-make clean    # 清理 .o 与 exe
三、团队分工
成员	负责文件	内容
陈盈盈	board.c match.c queue.c	棋盘（二维数组）、匹配与级联、待消除队列
王佳欣	view.c	图形界面与鼠标输入（Win32 GDI）
贺童童	undo.c test.c + 测试文档	撤销栈、测试用例
程可欣	game.c log.c main.c Makefile、仓库	状态机控制、得分日志、主循环、构建与集成
四、模块与数据结构映射
模块	数据结构	职责
board.c	二维数组 int cell[ROWS][COLS]	保存棋盘，按行列定位宝石；交换、下落直观
queue.c	循环队列 PosQueue	待消除格子集合，去重入队，一格只消一次
match.c	队列 + 扫描	判匹配、收集匹配格、级联消除，分数累加
undo.c	栈 UndoStack（快照）	保存历史棋盘与分数，一步撤销
log.c	线性表 ScoreLog（顺序存储）	记录每回合得分：回合号、交换坐标、消除数、得分
view.c	—	Win32 GDI 图形界面、鼠标取格子、画帧
game.c	状态机 GamePhase	协调各模块，推进一回合的完整流程
main.c	—	初始化 → 画帧 → 取输入 → 推进状态机
五、回合状态机（game.h）
PH_INPUT            等待输入（点格子选第一格/第二格）
   │ 选中相邻两格
   ▼
PH_CHECK            交换验证：先压快照→交换→判断有无匹配
   │ 有效                    │ 无效
   ▼                         ▼
PH_SCAN → PH_CLEAR → PH_SETTLE → PH_INPUT
   │           │          │
   │           │          └ 记日志、回合+1
   │           └ 调用 match_resolve 完成完整级联、分数累加
   └ 进入消除阶段

PH_OVER            退出
无效交换：交换后 match_exists 为假 → us_pop 恢复交换前棋盘与分数 → 回 PH_INPUT。
有效交换：match_resolve 一次做完“扫描→入队→消除→下落→再扫描”的级联循环。
撤销：IN_UNDO 时 us_pop 恢复上一回合前的棋盘和分数。
级联流程（队列驱动）
交换并记录两个坐标
扫描全盘，找出所有匹配格
去重后加入待消除队列
清空格子并累计得分
按列压缩下落并补充新宝石
再次扫描，有新匹配则继续一轮；无新匹配或达到上限则结束
六、接口约定（团队已确认）
include/ 中头文件规定了函数签名，以下语义约定经团队确认一致：

view_init()：返回 1 表示成功、0 表示失败（main.c 按 !view_init() 判失败）。【王佳欣确认】
view_poll(Input *in)：返回 1 表示取到事件，in->type 取 IN_SELECT / IN_UNDO / IN_QUIT / IN_NEW，无事件时 in->type 为 IN_NONE；IN_SELECT 时 in->a 为点击的格子 Pos。【王佳欣确认】
界面用 Win32 GDI 实现（纯 C，src/view.c），链接需 -lgdi32；选中的第一格由 Game 的 first/has_first 保存，view_draw 只负责画，view_poll 只返回 Input，不调 game_handle。【王佳欣确认】
match_resolve(b, q, &score)：内部完成完整级联，返回本轮消除格子总数，并把分数累加进 *score。【陈盈盈确认】
us_push / us_pop：保存/恢复“交换前”的棋盘与分数；满时丢最旧、返回 1。【贺童童确认】
log_append：日志满返回 0，调用方忽略即可。【程可欣】
七、测试关注点（最低测试集）
用例	期望
无效交换	交换后无匹配，棋盘恢复原状
交叉匹配	同一格属于横向和纵向匹配时，只消除、只计分一次
连续级联	多轮消除后棋盘无悬空格，分数按规则累计
边界格	首行、末行、首列、末列交换不会越界
八、版本与提交规范
提交前先 git pull 同步队友代码。
每个人用自己的 GitHub 账号提交，提交信息说明做了什么，例如：
feat: 游戏控制器状态机、得分日志、主循环与构建脚本
feat: 棋盘与匹配算法
fix: 边界格交换越界
不要提交 .o / .exe 等中间产物（.gitignore 已忽略）。