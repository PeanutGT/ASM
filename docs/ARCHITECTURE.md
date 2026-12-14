# CROSSGRID 架構與規格

本機雙人 Quoridor 類遊戲。Windows Console、32 位元 MASM + Irvine32。

## 1. 遊戲規則

- 9 × 9 棋盤，左上 (0,0)，(row, col)。每回合**移動一次或放一道牆**。
- P1 紅方從 (0,4) 出發，目標 row 8 任一格。P2 藍方從 (8,4) 出發，目標 row 0 任一格。**P2 先手。**
- 每人 10 道牆，水平與垂直共用庫存。牆長 2 格，放在格子之間的間隙，放下後不可移動。
- 移動後先判勝，再換手。勝利時不換手。

### 移動與跳躍

1. 往上下左右走一格：界內、沒牆、沒有對手。可以後退。
2. **直跳**：對手在相鄰格、兩人之間沒牆，且對手後方能通行，就跳到對手後方。
3. **側跳**：只有當對手後方是牆或棋盤邊界時，才可從對手位置往與前進方向垂直的兩側走一格（各自檢查牆與邊界）。其他情況不能斜走。
4. 不可隔牆跳；不可停在對手格上。合法落點最多 5 個（`MAX_MOVES`）。

### 放牆

依序檢查，任一失敗就拒絕，不扣牆、不換手：

| 檢查 | 拒絕條件 |
|---|---|
| 範圍、方向、庫存 | 錨點不在 0–7、方向非 H/V、剩餘牆數為 0 |
| 完全重疊 / 交叉 | 同錨點已有任何牆 |
| 部分重疊 | 水平：(r,c−1) 或 (r,c+1) 已有 H。垂直：(r−1,c) 或 (r+1,c) 已有 V |
| 路徑 | 在牆表**副本**上試放後，依序查 P1、P2 的路徑，任一方到不了目標列就立即拒絕 |

端點相接、L 型、T 型都合法。

## 2. 資料表示

- **格號** `cell = r × 9 + c`，0–80。無效值 `NO_CELL = FFFFFFFFh`。
- **錨點**：牆以 2 × 2 區塊左上格 (r,c) 表示，0 ≤ r,c ≤ 7，`anchor = r × 8 + c`，0–63。無效值 `NO_ANCHOR`。注意兩者列寬不同（9 與 8）。
- `H(r,c)` 擋 (r,c)↔(r+1,c) 與 (r,c+1)↔(r+1,c+1)。`V(r,c)` 擋 (r,c)↔(r,c+1) 與 (r+1,c)↔(r+1,c+1)。

```asm
GameState STRUCT                     ; 148 bytes
    players   PlayerState 2 DUP(<>)  ; cellId, remainingWalls（各 DWORD）
    currentPlayer DWORD ?
    wallAt    BYTE 64 DUP(?)         ; 0 空、1 水平、2 垂直。規則與 BFS 只讀這張
    wallOwner BYTE 64 DUP(?)         ; 0 P1、1 P2、FFh 空。只用於配色
GameState ENDS
```

**唯一的查邊路徑**：`GetOpenNeighbor → IsWallBetween → GetWallAt`。移動、跳躍、BFS 都必須走這條，不可另寫擋牆公式。

| 相鄰方向 | 以哪格為基準 | 查哪兩個錨點 |
|---|---|---|
| 上下 | 較上格 (r,c) | (r,c)、(r,c−1) 是否為 H |
| 左右 | 較左格 (r,c) | (r,c)、(r−1,c) 是否為 V |

## 3. 模組與檔案

| 檔案 | 模組 | 責任 |
|---|---|---|
| `main.asm` | Main | 課程入口、`gameData`、依序 INCLUDE 所有模組 |
| `src/config.inc` | Config | 所有常數、結構、前向 PROTO |
| `src/core/board.inc` | Board | 座標換算、牆表讀寫、查邊、`IsGoalCell`。純查詢 |
| `src/core/player.inc` | Player | 玩家位置、庫存（`ResetPlayers`，後續 `MovePlayer`、`SpendWall`） |
| `src/rules/path.inc` | Pathfinding | `HasPathToGoal`（BFS） |
| `src/rules/rules.inc` | Rules | `BuildLegalMoves`、`ValidateMove`、`CheckWallGeometry`、`ValidateWall` |
| `src/game/game.inc` | GameManager | 初始化、提交動作、換手、判勝、重開 |
| `src/ui/input.inc` | Input | 按鍵 → 命令、游標 |
| `src/ui/render.inc` | Renderer | 版面、座標換算、畫棋盤 / 牆 / 棋子 / 側欄 |
| `tests/board_tests.inc` | 棋盤和規則自測 | `RUN_BOARD_TESTS EQU 1` 時引入 |
| `tests/path_tests.inc` | 獨立 BFS 自測 | `RUN_PATH_TESTS` 預設跟隨 `RUN_BOARD_TESTS`，可單獨啟用 |

相依方向（只能由上往下呼叫）：

```text
Main → GameManager → Rules → Pathfinding → Board
                   → Player
Main → Input / Renderer → Board（唯讀）
```

- 只有 **GameManager** 可以修改正式 `gameData`。
- Rules 只讀正式棋局，試放只寫局部副本。
- Pathfinding 忽略對手佔位（棋子會移動，牆不會）。
- Input 只改介面狀態；Renderer 只讀。

## 4. BFS 路徑搜尋（Phase 4A）

`HasPathToGoal(pWalls:PTR BYTE, startCell:DWORD, playerId:DWORD)` 只讀呼叫端提供的 `WALL_COUNT` 個方向位元組，可傳入正式 `wallAt` 或候選副本。`EAX = 1` 表示能走到該玩家的目標列，`EAX = 0` 表示無路、空指標、格號或玩家代號越界。呼叫端負責提供有效且足夠長的牆表。

`ValidateWall` 在局部副本試放後，先檢查 P1，再檢查 P2。任一方無路即可提前回傳 `ERR_WALL_BLOCKS_PATH`，只有兩方都可達才回傳 `RESULT_OK`。搜尋不讀 `gameData`、`wallOwner` 或對手位置，不使用跳躍規則，也不扣牆或換手。

```mermaid
flowchart TD
    A["檢查牆表、玩家與起點"] --> B{"輸入有效？"}
    B -->|否| N["回傳 0"]
    B -->|是| C["清空 visited，標記起點並入列，head = 0，tail = 1"]
    C --> D{"head < tail？"}
    D -->|否| N
    D -->|是| E["取出 cellQueue 的隊首，head 加一"]
    E --> F{"IsGoalCell 成立？"}
    F -->|是| Y["回傳 1"]
    F -->|否| G["從上方開始"]
    G --> H["GetOpenNeighbor 查本方向"]
    H --> I{"格號有效且未拜訪？"}
    I -->|否| J{"還有其他方向？"}
    I -->|是| K{"tail 小於容量？"}
    K -->|否| N
    K -->|是| L["標記、寫入隊尾、tail 加一"]
    L --> J
    J -->|是，切換方向| H
    J -->|否| D
```

- 出列時使用 `IsGoalCell`。起點已在目標列時，第一次出列就成功。P1 的目標是第 8 列，P2 是第 0 列，欄號不限。
- `GetOpenNeighbor` 經由 `IndexToCell`、`CellToIndex` 和 `IsWallBetween` 檢查四方向。以無號比較排除 `NO_CELL`，再以格號存取 `visited`。
- 只有 `[head, tail)` 中的項目待處理。每次呼叫重設兩個索引和整張 `visited`，不讀先前的佇列內容。**入列就標記**，即使多條路通往同一格，該格也只會入列一次。
- `0 ≤ head ≤ tail ≤ CELL_COUNT`。入列前檢查容量，當 `tail = 81` 時，最後寫入位置是 `cellQueue[80]`。防禦性容量檢查失敗時回傳 0。

| 暫存器 | 用途 |
|---|---|
| EAX | 起點、鄰格查詢結果及最終布林值 |
| EBX | 當前方向，從 `DIR_UP` 走到 `DIR_COUNT - 1` |
| ESI | 目前出列的格號，四個方向都以此格為起點 |
| EDI | 先指向 `visited` 供 `rep stosb` 清零，之後固定指向 `cellQueue` |
| ECX | 清零的位元組數，或當下讀寫的佇列索引 |
| EDX | 呼叫子程序時可改寫，不保存跨呼叫資料 |

| 堆疊區域變數 | 型別 | 9 × 9 用量 |
|---|---|---:|
| `cellQueue` | `QUEUE_CAPACITY` 個 DWORD | 324 bytes |
| `visited` | `VISITED_COUNT` 個 BYTE | 81 bytes |
| `head`、`tail` | 兩個 DWORD | 8 bytes |
| 合計 | 兩個陣列的容量均由 `CELL_COUNT` 推導 | **413 bytes** |

資料合計 413 bytes，按 DWORD 對齊時預留 416 bytes。另有 `USES` 保存的 EBX、ESI、EDI 共 12 bytes，參數、返回位址、EBP 和內層呼叫另計。兩次搜尋依序執行，可重用同一段堆疊。`ValidateWall` 的候選牆表另外占 64 bytes，正式 `GameState` 仍是 148 bytes。

每格只入列一次，每次出列最多檢查四個方向，時間為 **O(V + E)**，額外空間為 **O(V)**。V 是棋格數，E 是可通行的相鄰邊數。

## 4.1 Rules 介面

| 程序 | 參數 | 回傳 EAX |
|---|---|---|
| `BuildLegalMoves` | `pGame, playerId, pMoves`（`MAX_MOVES` 個 DWORD） | 落點數 |
| `ValidateMove` | `pGame, playerId, targetCell` | `RESULT_OK` / `ERR_BAD_PLAYER` / `ERR_ILLEGAL_MOVE` |
| `CheckWallGeometry` | `pWalls, gridRow, gridCol, wallKind` | `RESULT_OK` / `ERR_WALL_KIND` / `ERR_WALL_RANGE` / `ERR_WALL_OCCUPIED` / `ERR_WALL_OVERLAP` |
| `ValidateWall` | `pGame, playerId, gridRow, gridCol, wallKind` | 以上加 `ERR_NO_WALLS_LEFT` / `ERR_WALL_BLOCKS_PATH` |

錯誤碼定義在 `config.inc`。Rules 全部唯讀；提交（寫牆、扣牆、移動）由 GameManager 在驗證通過後做。

## 5. 操作（Phase 5）

| 模式 | 按鍵 |
|---|---|
| 移動 | WASD 選格、Enter 確認、F 進入放牆、Esc 暫停 |
| 放牆 | WASD 移動錨點、R 旋轉、Enter 確認、Esc 取消 |
| 暫停 / 結束 | N 新局、M 主選單、Q 離開 |

## 6. 開發階段

| 階段 | 內容 | 狀態 |
|---|---|---|
| 2 | 資料結構、棋盤查詢、靜態預覽、自測 | 已寫，未在 Windows 驗證 |
| 3 | 移動、跳躍、換手、判勝 | Rules 已寫，未在 Windows 驗證；換手、判勝未開始 |
| 4A | BFS 與候選牆路徑檢查 | 已實作，含獨立自測，待 Windows 驗收 |
| 4B | 放牆幾何與正式提交 | 已有幾何檢查，正式提交未開始 |
| 5 | 鍵盤、預覽、局部重畫 | 未開始 |
| 6 | 選單、暫停、重開、結束畫面 | 未開始 |
