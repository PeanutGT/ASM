; ==================================================
; Procedure : HasPathToGoal
; 功能      : 從指定格號以 BFS 搜尋玩家目標列的任一格
; 輸入      : pWalls 指向 WALL_COUNT 個 BYTE（正式或候選牆表）
;             startCell 為起點格號，playerId 為玩家代號
; 輸出      : EAX = 1 可達，0 不可達或輸入無效
; 修改      : EAX、ECX、EDX、旗標，EBX、ESI、EDI 由 USES 保存
; 副作用    : 只寫本次呼叫的區域變數，清除方向旗標 DF
; 演算法    : FIFO 逐層展開，入列時標記，出列時判斷終點。
;             棋子會移動，所以只查牆和邊界，不查對手的位置。
; ==================================================
HasPathToGoal PROC USES ebx esi edi, pWalls:PTR BYTE, startCell:DWORD, playerId:DWORD
    LOCAL head:DWORD, tail:DWORD
    LOCAL cellQueue[QUEUE_CAPACITY]:DWORD
    LOCAL visited[VISITED_COUNT]:BYTE

    cmp pWalls, 0
    je noPath
    cmp playerId, MAX_PLAYERS
    jae noPath
    cmp startCell, CELL_COUNT
    jae noPath

    ; 每次呼叫獨立清空拜訪記錄。佇列只讀 [head, tail)，不需清除舊格號。
    lea edi, visited
    mov ecx, VISITED_COUNT
    xor eax, eax
    cld
    rep stosb

    lea edi, cellQueue              ; EDI 固定指向佇列開頭
    mov eax, startCell
    mov visited[eax], 1
    mov [edi], eax
    mov head, 0                     ; 下一筆要取出的索引
    mov tail, 1                     ; 下一個空位，起點已入列

dequeueCell:
    mov ecx, head
    cmp ecx, tail
    jae noPath
    mov esi, [edi+ecx*TYPE DWORD]   ; ESI 保留目前格號，跨呼叫仍有效
    inc head
    invoke IsGoalCell, playerId, esi
    test eax, eax
    jnz pathFound

    mov ebx, DIR_UP                 ; EBX 依序走訪上、右、下、左
visitDirection:
    invoke GetOpenNeighbor, pWalls, esi, ebx
    cmp eax, CELL_COUNT             ; 無號比較也排除 NO_CELL
    jae skipNeighbor
    cmp visited[eax], 0
    jne skipNeighbor

    ; 每格最多入列一次。容量檢查必須在寫入前，tail 可以剛好等於容量。
    mov ecx, tail
    cmp ecx, QUEUE_CAPACITY
    jae noPath
    mov visited[eax], 1
    mov [edi+ecx*TYPE DWORD], eax
    inc tail
skipNeighbor:
    inc ebx
    cmp ebx, DIR_COUNT
    jb visitDirection
    jmp dequeueCell

pathFound:
    mov eax, 1
    ret
noPath:
    xor eax, eax
    ret
HasPathToGoal ENDP
