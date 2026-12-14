; 獨立的 BFS 自測。棋盤與副本皆為 LOCAL，不依賴 board_tests.inc 或 gameData。
IF QUEUE_CAPACITY NE CELL_COUNT
    .ERR <BFS queue must hold one entry per cell>
ENDIF
IF VISITED_COUNT NE CELL_COUNT
    .ERR <BFS visited must hold one byte per cell>
ENDIF

.data
    pathPassText BYTE "  [PASS] BFS    ",0
    pathFailText BYTE "  [FAIL] BFS case ",0

.code
; ==================================================
; Procedure : TestPathCandidate
; 功能      : 確認 ValidateWall 在副本封路後拒絕候選，原棋局逐位元組不變
; 輸入      : pGame 指向測試棋局，gridRow、gridCol 是候選水平牆的錨點
; 輸出      : EAX = 1 通過，0 失敗
; 修改      : EAX、ECX、EDX、旗標，ESI、EDI 由 USES 保存
; 副作用    : 只寫堆疊上的備份，方向旗標清零
; 演算法    : 備份整份 GameState，核對錯誤碼，再比較方向、所有權及玩家資料
; ==================================================
TestPathCandidate PROC USES esi edi, pGame:PTR GameState, gridRow:DWORD, gridCol:DWORD
    LOCAL snapshot:GameState

    mov esi, pGame
    lea edi, snapshot
    mov ecx, SIZEOF GameState
    cld
    rep movsb

    mov esi, pGame
    mov edx, [esi].GameState.currentPlayer
    invoke ValidateWall, esi, edx, gridRow, gridCol, WALL_HORIZONTAL
    cmp eax, ERR_WALL_BLOCKS_PATH
    jne candidateFailed
    lea edi, snapshot
    mov ecx, SIZEOF GameState
    cld
    repe cmpsb
    jne candidateFailed
    mov eax, 1
    ret
candidateFailed:
    xor eax, eax
    ret
TestPathCandidate ENDP

; ==================================================
; Procedure : TestPaths
; 功能      : 驗證兩方目標、通路、封鎖、搜尋隔離與陣列邊界
; 輸入      : 無
; 輸出      : EAX = 1 通過，0 失敗。失敗時 EDX 為案例編號
; 修改      : EAX、ECX、EDX、旗標，EBX、ESI、EDI 由 USES 保存
; 副作用    : 只使用局部棋局及測試牆表
; 演算法    : EBX 記錄案例，ESI 指向局部方向表，EDI 指向局部棋局。
;             先測單次查詢，再從 ValidateWall 驗證候選牆，最後交錯兩份牆表。
; ==================================================
TestPaths PROC USES ebx esi edi
    LOCAL fixture:GameState, openWalls[WALL_COUNT]:BYTE

    lea edi, fixture
    lea esi, [edi].GameState.wallAt
    invoke InitializeGame, edi

    ; B01：空盤，兩位玩家都能從各自的起點到達對面。
    mov ebx, 1
    invoke HasPathToGoal, esi, P1_START_CELL, PLAYER_ONE
    cmp eax, 1
    jne pathsFailed
    invoke HasPathToGoal, esi, P2_START_CELL, PLAYER_TWO
    cmp eax, 1
    jne pathsFailed

    ; B02：已經在對面角落，起點本身就是終點。
    mov ebx, 2
    invoke HasPathToGoal, esi, CELL_COUNT - 1, PLAYER_ONE
    cmp eax, 1
    jne pathsFailed
    invoke HasPathToGoal, esi, 0, PLAYER_TWO
    cmp eax, 1
    jne pathsFailed

    ; B03：單一水平牆擋住第一步，仍可繞過。
    mov ebx, 3
    invoke WriteWall, esi, 0, CENTER_COL, WALL_HORIZONTAL
    test eax, eax
    jz pathsFailed
    invoke HasPathToGoal, esi, P1_START_CELL, PLAYER_ONE
    cmp eax, 1
    jne pathsFailed

    ; B04：單一垂直牆不阻擋上下通行。
    mov ebx, 4
    invoke ClearBoard, esi
    invoke WriteWall, esi, 0, CENTER_COL, WALL_VERTICAL
    test eax, eax
    jz pathsFailed
    invoke HasPathToGoal, esi, P1_START_CELL, PLAYER_ONE
    cmp eax, 1
    jne pathsFailed

    ; B05：P1 從 (1,0) 出發，必須先回到 row 0，才可向右繞出。
    mov ebx, 5
    invoke ClearBoard, esi
    invoke WriteWall, esi, 1, 0, WALL_HORIZONTAL
    test eax, eax
    jz pathsFailed
    invoke WriteWall, esi, 1, 1, WALL_VERTICAL
    test eax, eax
    jz pathsFailed
    invoke HasPathToGoal, esi, BOARD_COLS, PLAYER_ONE
    cmp eax, 1
    jne pathsFailed

    ; B06 / T16：左下角唯一通路 (6,0) → (7,0) → (8,0)，中間格有 P2。
    mov ebx, 6
    invoke ClearBoard, esi
    mov [edi].GameState.players.cellId, (BOARD_ROWS - 3) * BOARD_COLS
    lea edx, [edi].GameState.players
    add edx, SIZEOF PlayerState
    mov [edx].PlayerState.cellId, (BOARD_ROWS - 2) * BOARD_COLS
    invoke WriteWall, esi, BOARD_ROWS - 4, 0, WALL_HORIZONTAL
    test eax, eax
    jz pathsFailed
    invoke WriteWall, esi, BOARD_ROWS - 3, 0, WALL_VERTICAL
    test eax, eax
    jz pathsFailed
    invoke HasPathToGoal, esi, [edi].GameState.players.cellId, PLAYER_ONE
    cmp eax, 1
    jne pathsFailed

    ; B07：四面封死 (1,1)。漏查任何一種牆都會誤判為可達。
    mov ebx, 7
    invoke ClearBoard, esi
    invoke WriteWall, esi, 0, 1, WALL_HORIZONTAL
    test eax, eax
    jz pathsFailed
    invoke WriteWall, esi, 1, 1, WALL_VERTICAL
    test eax, eax
    jz pathsFailed
    invoke WriteWall, esi, 1, 0, WALL_HORIZONTAL
    test eax, eax
    jz pathsFailed
    invoke WriteWall, esi, 0, 0, WALL_VERTICAL
    test eax, eax
    jz pathsFailed
    invoke HasPathToGoal, esi, BOARD_COLS + 1, PLAYER_ONE
    test eax, eax
    jnz pathsFailed

    ; B08：人工重疊水平牆，將最後一列與其餘格子完全隔開。
    mov ebx, 8
    invoke ClearBoard, esi
    xor edx, edx
sealLastRow:
    mov BYTE PTR [esi+edx+(WALL_ROWS-1)*WALL_COLS], WALL_HORIZONTAL
    inc edx
    cmp edx, WALL_COLS
    jb sealLastRow
    invoke HasPathToGoal, esi, P1_START_CELL, PLAYER_ONE
    test eax, eax
    jnz pathsFailed

    ; B09 / T15：右上角只有 P2 會被 H(0,7) 封住，驗證第二次搜尋。
    mov ebx, 9
    invoke InitializeGame, edi
    lea edx, [edi].GameState.players
    add edx, SIZEOF PlayerState
    mov [edx].PlayerState.cellId, 3 * BOARD_COLS - 1
    invoke WriteWall, esi, 2, WALL_COLS - 1, WALL_HORIZONTAL
    test eax, eax
    jz pathsFailed
    invoke WriteWall, esi, 1, WALL_COLS - 1, WALL_VERTICAL
    test eax, eax
    jz pathsFailed
    invoke HasPathToGoal, esi, 3 * BOARD_COLS - 1, PLAYER_TWO
    cmp eax, 1
    jne pathsFailed
    invoke TestPathCandidate, edi, 0, WALL_COLS - 1
    test eax, eax
    jz pathsFailed
    invoke WriteWall, esi, 0, WALL_COLS - 1, WALL_HORIZONTAL
    test eax, eax
    jz pathsFailed
    invoke HasPathToGoal, esi, P1_START_CELL, PLAYER_ONE
    cmp eax, 1
    jne pathsFailed
    invoke HasPathToGoal, esi, 3 * BOARD_COLS - 1, PLAYER_TWO
    test eax, eax
    jnz pathsFailed

    ; B10 / T14：左下角只有 P1 會被 H(7,0) 封住。
    mov ebx, 10
    invoke InitializeGame, edi
    mov [edi].GameState.players.cellId, (BOARD_ROWS - 3) * BOARD_COLS
    invoke WriteWall, esi, BOARD_ROWS - 4, 0, WALL_HORIZONTAL
    test eax, eax
    jz pathsFailed
    invoke WriteWall, esi, BOARD_ROWS - 3, 0, WALL_VERTICAL
    test eax, eax
    jz pathsFailed
    invoke TestPathCandidate, edi, WALL_ROWS - 1, 0
    test eax, eax
    jz pathsFailed
    invoke WriteWall, esi, WALL_ROWS - 1, 0, WALL_HORIZONTAL
    test eax, eax
    jz pathsFailed
    invoke HasPathToGoal, esi, [edi].GameState.players.cellId, PLAYER_ONE
    test eax, eax
    jnz pathsFailed
    invoke HasPathToGoal, esi, P2_START_CELL, PLAYER_TWO
    cmp eax, 1
    jne pathsFailed

    ; B11：同一起點交替傳入空盤及 B10 的封閉棋盤，結果須為 1、0、1。
    mov ebx, 11
    invoke ClearBoard, ADDR openWalls
    invoke HasPathToGoal, ADDR openWalls, [edi].GameState.players.cellId, PLAYER_ONE
    cmp eax, 1
    jne pathsFailed
    invoke HasPathToGoal, esi, [edi].GameState.players.cellId, PLAYER_ONE
    test eax, eax
    jnz pathsFailed
    invoke HasPathToGoal, ADDR openWalls, [edi].GameState.players.cellId, PLAYER_ONE
    cmp eax, 1
    jne pathsFailed

    ; B12：從格號 80 出發，只留頂排左端入口，須走到格號 0。
    ; 先成功搜尋，再封住最後入口，讓佇列走到 head = tail。
    ; 另測超出上界、負值、玩家編號及空指標，皆須在定址前拒絕。
    mov ebx, 12
    invoke ClearBoard, esi
    mov edx, 1
sealFirstRow:
    mov BYTE PTR [esi+edx], WALL_HORIZONTAL
    inc edx
    cmp edx, WALL_COLS
    jb sealFirstRow
    invoke HasPathToGoal, esi, CELL_COUNT - 1, PLAYER_TWO
    cmp eax, 1
    jne pathsFailed
    mov BYTE PTR [esi], WALL_HORIZONTAL
    invoke HasPathToGoal, esi, CELL_COUNT - 1, PLAYER_TWO
    test eax, eax
    jnz pathsFailed
    invoke HasPathToGoal, esi, CELL_COUNT, PLAYER_ONE
    test eax, eax
    jnz pathsFailed
    invoke HasPathToGoal, esi, NO_CELL, PLAYER_TWO
    test eax, eax
    jnz pathsFailed
    invoke HasPathToGoal, esi, 0, MAX_PLAYERS
    test eax, eax
    jnz pathsFailed
    invoke HasPathToGoal, 0, 0, PLAYER_TWO
    test eax, eax
    jnz pathsFailed
    mov eax, 1
    ret
pathsFailed:
    mov edx, ebx
    xor eax, eax
    ret
TestPaths ENDP

; ==================================================
; Procedure : RunPathTests
; 功能      : 獨立執行 BFS 測試，失敗時顯示第一個失敗的案例編號
; 輸入      : 無
; 輸出      : 無
; 修改      : EAX、ECX、EDX、旗標，EBX 由 USES 保存
; 副作用    : 輸出測試摘要，與 WaitMsg 共用最後一行
; 演算法    : TestPaths 回傳失敗時先保存案例編號，再呼叫 Irvine32 輸出
; ==================================================
RunPathTests PROC USES ebx
    call TestPaths
    test eax, eax
    jz reportPathFailure
    mov edx, OFFSET pathPassText
    call WriteString
    ret
reportPathFailure:
    mov ebx, edx
    mov edx, OFFSET pathFailText
    call WriteString
    mov eax, ebx
    call WriteDec
    mov al, ' '
    call WriteChar
    ret
RunPathTests ENDP
