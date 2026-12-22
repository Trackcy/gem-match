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

- 完整游戏：`gem-match-game.sln`（含 `GemMatchGame.vcxproj`，包含 `view.c`、`main.c`），运行即打开游戏窗口；也可以用 MinGW + `Makefile`（`mingw32-make` 后运行 `gem-match.exe`）。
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
- 有效交换：`match_resolve` 一次做完“扫描