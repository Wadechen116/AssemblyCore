; main.asm - the Main sequencer: take each temperature from the result slot, convert it, write it to a CSR and compare it
; with the alarm limit. The board's names come from board.gen.inc (the first source); the limit comes from app.inc.
.include "app.inc"

.main
.wcet convert, take, check                               ; ask the build: worst-case cycles from take: to check:

wait:
    BR.COND PERI_RESULT_VALID, dispatch                  ; has Peri published something?
    JMP     wait

dispatch:                                                ; which service is it? (a branch cannot compare ids: the ALU does)
    MOV PERI_RESULT_META[0..1]  -> ALU_OPA                ; the service id of the result
    MOV CONST(SID_TEMP_RAW)     -> MAIN_SCRATCHPAD[20..21]
    MOV MAIN_SCRATCHPAD[20..21] -> ALU_OPB
    ALU CMP.EQ unsigned
    BR.COND ALU_CMP_TRUE, take
    JMP     drop

take:                                                    ; consume the 2 bytes: temp_hi temp_lo, in the order of the bus
    MOV PERI_RESULT_SLOT[0..1]  -> MAIN_SCRATCHPAD[0..1]
    MOV MAIN_SCRATCHPAD[1..1]   -> MAIN_SCRATCHPAD[8..8]  ; the ALU is little-endian: swap the bytes
    MOV MAIN_SCRATCHPAD[0..0]   -> MAIN_SCRATCHPAD[9..9]
    MOV MAIN_SCRATCHPAD[8..9]   -> ALU_OPA
    ALU SHR 4 signed                                     ; 12-bit value, left-justified: >> 4 gives 0.0625 degC steps, sign kept
    MOV ALU_OUT[0..1]           -> MAIN_SCRATCHPAD[10..11]
    EXEC_CSR WRITE_SP TEMP_Q4_L, len=2, ptr=10           ; TEMP_Q4_L / TEMP_Q4_H = the temperature

check:                                                   ; the threshold: temperature >= limit ?
    MOV MAIN_SCRATCHPAD[10..11] -> ALU_OPA
    MOV CONST(TEMP_LIMIT_Q4)    -> MAIN_SCRATCHPAD[16..17]
    MOV MAIN_SCRATCHPAD[16..17] -> ALU_OPB
    ALU CMP.GE signed
    BR.COND ALU_CMP_TRUE, too_hot
    EXEC_CSR WRITE8 TEMP_ALARM, 0                        ; below the limit: alarm off
    JMP     wait
too_hot:
    EXEC_CSR WRITE8 TEMP_ALARM, 1                        ; at or above the limit: alarm on
    JMP     wait

drop:                                                    ; an id Main does not know: consume it and drop it (spec 12.7)
    MOV PERI_RESULT_SLOT[0..0]  -> MAIN_SCRATCHPAD[12..12]
    JMP     wait
