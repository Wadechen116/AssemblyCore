; first_sum - 第 2 章的手敲範例（只有 Main）
; 把 1 + 2 + 3 + 4 加起來（結果 10），寫進 CSR RESULT，然後停住。

.csr CTRL   = 0x010                    ; 範例 CSR 位址：實際請用晶片 CSR 表的位址
.csr RESULT = 0x120

.main
start:
    EXEC_CSR WRITE8 CTRL, 0x01                   ; 一個位元組的 CSR 寫入
    MOV CONST(0, 2) -> MAIN_SCRATCHPAD[0..1]     ; sum = 0
    MOV CONST(1, 2) -> MAIN_SCRATCHPAD[2..3]     ; i   = 1
    MOV CONST(1, 2) -> MAIN_SCRATCHPAD[4..5]     ; one = 1
    MOV CONST(5, 2) -> MAIN_SCRATCHPAD[6..7]     ; end = 5（i 到 5 就停）
loop:
    MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA
    MOV MAIN_SCRATCHPAD[2..3] -> ALU_OPB
    ALU ADD unsigned
    MOV ALU_OUT[0..1] -> MAIN_SCRATCHPAD[0..1]   ; sum = sum + i
    MOV MAIN_SCRATCHPAD[2..3] -> ALU_OPA
    MOV MAIN_SCRATCHPAD[4..5] -> ALU_OPB
    ALU ADD unsigned
    MOV ALU_OUT[0..1] -> MAIN_SCRATCHPAD[2..3]   ; i = i + 1
    MOV MAIN_SCRATCHPAD[2..3] -> ALU_OPA
    MOV MAIN_SCRATCHPAD[6..7] -> ALU_OPB
    ALU CMP.EQ unsigned                          ; i == end ?
    BR.COND ALU_CMP_TRUE, finish
    JMP loop
finish:
    EXEC_CSR WRITE_SP RESULT, len=2, ptr=0       ; CSR[RESULT..RESULT+1] = sum（小端）
done:
    JMP done                                     ; 跳到自己 = 程式結束（Main 停住）
