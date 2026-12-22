# gem-match —— 宝石消消乐

数据结构综合实训项目（专题 06）。用 C 语言实现一款带图形界面的宝石消消乐游戏，重点是用**二维数组、队列、栈、线性表**承担游戏中的状态与算法职责。

> 规则：玩家交换上下或左右相邻的两个宝石，交换后横向或纵向连成 3 个及以上同类宝石才算有效（4 连、5 连整段消除）；消除后上方宝石下落、顶部补入新宝石；若补入后再次形成匹配则继续级联（Cascade）。
> 关卡：共 3 关，每关限定步数，在步数内达到目标分即过关；过关后可选择进入下一关或重玩本关；步数用完未达标则本关失败，可重玩本关。

---

## 一、目录结构

```
gem-match/
├─ include/            头文件（接口约定）
│  ├─ board.h         棋盘：二维数组
│  ├─ queue.h         待消除集合：循环队列
│  ├─ match.h         匹配、级联、消除
│  ├─ undo.h          撤销：栈
│  ├─ log.h           得分日志：线性表
│  ├─ input.h         输入事件类型
│  ├─ view.h          图形界面接口
│  └─ game.h          游戏状态机、关卡状态
├─ src/
│  ├─ board.c         陈盈盈：棋盘初始化/交换/下落
│  ├─ match.c         陈盈盈：匹配判定/收集/级联消除
│  ├─ queue.c         陈盈盈：队列
│  ├─ undo.c          贺童童：撤销栈
│  ├─ log.c           程可欣：得分日志
│  ├─ game.c          程可欣：控制器状态机、关卡与步数
│  ├─ main.c          程可欣：主循环入口
│  └─ view.c          王佳欣：图形界面、鼠标输入与交换动画（Win32 GDI）
├─ tests/
│  ├─ test.c          贺童童：自动化测试用例
│  ├─ TESTING.md      贺童童：测试文档（用例、缺陷跟踪、运行方法）
│  ├─ GemMatchTests.vcxproj  测试工程
│  └─ evidence/       测试与构建证据（可复现输出）
├─ Makefile           程可欣：构建脚本
└─ README.md
```

---

## 二、构建与运行

### 方式 A：MinGW + Makefile（命令行）

环境：Windows + MinGW-w64（gcc）。

在仓库根目录执行：

```powershell
mingw32-make          # 编译出 gem-match.exe（装了 make 就直接用 make）
./gem-match.exe       # 运行
mingw32-make clean    # 清理 .o 与 exe
```

> 图形界面由王佳欣用 Win32 GDI（Windows API）实现，`src/view.c` 是普通 C 文件，用 gcc 编译；不依赖第三方图形库；链接时需 `-lgdi32 -luser32 -lwinmm`（已在 Makefile 的 `LDFLAGS` 中）。

### 方式 B：Visual Studio 2026

- 完整游戏：`gem-match.sln` 只用于测试；完整游戏请用 MinGW + `Makefile`（`mingw32-make` 后运行 `gem-match.exe`），或把 `src/*.c`（不含 `main.c`）与 `view.c`、`main.c` 建一个 VS 工程。
- 自动化测试：`gem-match.sln` → `tests/GemMatchTests.vcxproj`，控制台运行测试（不打开窗口）。

测试的运行方法与证据见 `tests/TESTING.md`。

---

## 三、团队分工

| 成员 | 负责文件 | 内容 |
|---|---|---|
| 陈盈盈 | `board.c` `match.c` `queue.c` | 棋盘（二维数组）、匹配与级联、待消除队列 |
| 王佳欣 | `view.c` | 图形界面、鼠标与快捷键输入、交换动画（Win32 GDI） |
| 贺童童 | `undo.c` `tests/test.c` `tests/TESTING.md` | 撤销栈、自动化测试用例、测试文档与证据 |
| 程可欣 | `game.c` `log.c` `main.c` `Makefile`、仓库 | 状态机控制、关卡与步数、得分日志、主循环、构建与集成 |

---

## 四、模块与数据结构映射

| 模块 | 数据结构 | 职责 |
|---|---|---|
| `board.c` | **二维数组** `int cell[ROWS][COLS]` | 保存棋盘，按行列定位宝石；交换、双指针下落 |
| `queue.c` | **循环队列** `PosQueue` | 待消除格子集合，去重入队，一格只消一次 |
| `match.c` | 队列 + 扫描 | 判匹配、收集匹配格、级联消除，分数累加 |
| `undo.c` | **栈** `UndoStack`（快照） | 保存历史棋盘与分数，一步撤销 |
| `log.c` | **线性表** `ScoreLog`（顺序存储） | 记录每回合得分：回合号、交换坐标、消除数、得分 |
| `view.c` | — | Win32 GDI 图形界面、鼠标取格子、画帧、交换动画 |
| `game.c` | **状态机** `GamePhase` + 关卡状态 `LevelState` | 协调各模块，推进一回合与整局流程 |
| `main.c` | — | 初始化 → 画帧 → 取输入 → 推进状态机 |

---

## 五、回合状态机与过关流程（`game.h`）

```
PH_INPUT            等待输入（点格子选第一格/第二格）
   │ 选中相邻两格
   ▼
PH_CHECK            交换验证：压快照 → 交换动画 → 交换 → 判断有无匹配
   │ 有效                    │ 无效
   ▼                         ▼
PH_SCAN → PH_CLEAR → PH_SETTLE → PH_INPUT
   │           │          │
   │           │          └ 记日志、回合+1、扣一步、判定过关/失败
   │           └ 调用 match_resolve 完成完整级联、分数累加
   └ 进入消除阶段

PH_OVER            退出
```

- 无效交换：交换后 `match_exists` 为假 → `us_pop` 恢复交换前棋盘与分数 → 回 `PH_INPUT`（不扣步数）。
- 有效交换：`match_resolve` 一次做完“扫描→入队→消除→下落→再扫描”的级联循环。
- 撤销：`IN_UNDO` 时 `us_pop` 恢复上一回合前的棋盘和分数（步数不退回）。
- 过关/失败：`LevelState` 为 `ST_PASS` / `ST_FAIL`，过关面板：`Enter` 进入下一关、`R` 重玩本关、`Esc` 退出；第 3 关通关后按 `Enter` 完成游戏。失败面板：`Enter`/`R` 重试本关、`N` 重新开始、`Esc` 退出。

### 关卡与步数规则（`game.c`）

| 关卡 | 目标分 | 步数 |
|---|---|---|
| 第 1 关 | 800 | 20 |
| 第 2 关 | 1500 | 22 |
| 第 3 关 | 2400 | 25 |

- 每步有效交换扣 1 步；无效交换不扣步数。
- 步数内 `score >= target` → 过关；步数用完仍未达标 → 本关失败，可重玩。
- 计分：每消除一格 10 分，并乘以级联轮数（第 n 轮 ×n）。

### 交换动画

- `PH_CHECK` 中先调用 `view_animate_swap` 播放交换滑行动画（约 160ms，60 帧/秒，smoothstep 缓动），再执行 `board_swap`；
- 无效交换恢复原状后再次播放一次（视觉上“换过去又换回来”）；
- 动画由 `view.c` 内部按时间插值刷新，`game.c` 只负责调用。

### 级联流程（队列驱动）

1. 交换并记录两个坐标
2. 扫描全盘，找出所有匹配格（长度 ≥3 的横/竖段整段入队，去重）
3. 去重后加入待消除队列
4. 清空格子并累计得分
5. 按列压缩下落并补充新宝石
6. 再次扫描，有新匹配则继续一轮；无新匹配或达到上限则结束

---

## 六、接口约定（团队已确认）

`include/` 中头文件规定了函数签名，以下语义约定经团队确认一致：

- `view_init()`：返回 1 表示成功、0 表示失败（`main.c` 按 `!view_init()` 判失败）。【王佳欣确认】
- `view_poll(Input *in)`：返回 1 表示取到事件，`in->type` 取 `IN_SELECT` / `IN_UNDO` / `IN_QUIT` / `IN_NEW` / `IN_NEXT_LEVEL` / `IN_REPLAY`，无事件时 `in->type` 为 `IN_NONE`；`IN_SELECT` 时 `in->a` 为点击的格子 `Pos`。【王佳欣确认】
- 界面用 Win32 GDI 实现（纯 C，`src/view.c`），链接需 `-lgdi32`；选中的第一格由 `Game` 的 `first`/`has_first` 保存，`view_draw` 只负责画，`view_poll` 只返回 `Input`，不调 `game_handle`。【王佳欣确认】
- `view_draw_level(...)`：画带关卡信息的一帧（关卡、目标分、剩余步数、`LevelState`），`main.c` 使用该函数显示 HUD 与结算面板。【王佳欣确认】
- `view_animate_swap(...)`：播放交换滑行动画，返回后再由调用者执行真正的交换。【王佳欣确认】
- `match_resolve(b, q, &score)`：内部完成完整级联，返回本轮消除格子总数，并把分数累加进 `*score`；`match_collect` 对长度 ≥3 的横/竖段整段入队并用 `q_contains` 去重。【陈盈盈确认】
- `us_push` / `us_pop`：保存/恢复“交换前”的棋盘与分数；满时丢最旧、返回 1。【贺童童确认】
- `log_append`：日志满返回 0，调用方忽略即可。【程可欣】
- 过关选择：`IN_NEXT_LEVEL` 进入下一关，`IN_REPLAY` 重玩本关，`IN_NEW` 从第 1 关重新开始。【程可欣】

---

## 七、测试

自动化测试覆盖撤销栈、分数日志、棋盘、循环队列、匹配与级联、控制器，共 **41 个用例、985 项检查**，在 VS 2026 x64 的 Debug / Release 下全部通过（证据见 `tests/evidence/`）。

| 最低测试集 | 用例 | 结果 |
|---|---|---|
| 无效交换 | G02 | 通过（满栈场景见 D-001） |
| 交叉匹配 | M03 | 通过 |
| 连续级联 | M04 | 通过 |
| 边界格 | G04 | 通过 |
| 直线 4/5 连完整消除 | M06 / G07 | 通过 |

已知未关闭问题（详见 `tests/TESTING.md` 第 9 节）：

- D-001：撤销栈满时，一次无效交换会先丢掉最旧快照（满栈无效交换问题）；
- D-002：撤销只恢复棋盘与分数，不回退 `turn` 与 `ScoreLog`（撤销是否撤销整个回合待确认）；
- D-005：`game.c` 的 `round_score` 可能未初始化（MSVC 警告 C4701）；
- D-006：失败面板之外，控制器仍接受 `IN_NEXT_LEVEL`（界面已限制，控制器层待补状态守卫）。

---

## 八、版本与提交规范

- 提交前先 `git pull` 同步队友代码。
- 每个人用自己的 GitHub 账号提交，提交信息说明做了什么，例如：
  - `feat: 游戏控制器状态机、得分日志、主循环与构建脚本`
  - `feat: 关卡与步数目标（game/input/game.c/main.c）`
  - `feat: 棋盘与匹配算法`
  - `test: 补全核心模块和控制器测试`
- 新功能走分支 + Pull Request，由仓库负责人合并。
- 不要提交 `.o` / `.exe` 等中间产物（`.gitignore` 已忽略）。