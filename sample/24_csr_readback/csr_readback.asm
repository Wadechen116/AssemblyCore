; 24_csr_readback - reading CSRs back through MAIN_CSR_DATA_BUF.
; MAIN_CSR_DATA_BUF cannot be written by MOV (E202): only EXEC_CSR READ8 / READ_BUF fill it.
; The program writes two CSRs, reads them back into the buffer, checks the copy with the ALU,
; then does read-modify-write (read, add 1, write back) five times.
; On the ISA Top view: READ8 / READ_BUF light the READ wire (CSR Arbiter -> MAIN_CSR_DATA_BUF),
; a MOV out of the buffer lights the MOV wire (MAIN_CSR_DATA_BUF -> MAIN_SCRATCHPAD).
.include "defs.inc"

.main
start:
    MOV CONST(0x1234, 2) -> MAIN_SCRATCHPAD[0..1]         ; value to write
    EXEC_CSR WRITE_SP GYRO_X_CORR_L, len=2, ptr=0          ; CSR 0x120..0x121 = 0x1234 (low byte first)
    EXEC_CSR WRITE8 AE_CTRL, 0x5A                          ; CSR 0x010 = 0x5A

    ; --- read back into MAIN_CSR_DATA_BUF ---
    EXEC_CSR READ_BUF GYRO_X_CORR_L, len=2, ptr=0          ; MAIN_CSR_DATA_BUF[0..1] = CSR 0x120..0x121
    EXEC_CSR READ8 AE_CTRL -> MAIN_CSR_DATA_BUF[2]         ; MAIN_CSR_DATA_BUF[2] = CSR 0x010

    ; --- check the copy: buffer == what was written ? ---
    MOV MAIN_CSR_DATA_BUF[0..1] -> ALU_OPA                 ; MOV out of the buffer, straight into the ALU
    MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPB
    ALU CMP.EQ unsigned
    MOV CONST(0, 2) -> MAIN_SCRATCHPAD[8..9]               ; check flag: 0 = mismatch
    BR.COND ALU_CMP_TRUE, same
    JMP rmw_init
same:
    MOV CONST(1, 2) -> MAIN_SCRATCHPAD[8..9]               ; check flag: 1 = the read-back matches
rmw_init:
    MOV MAIN_CSR_DATA_BUF[2..2] -> MAIN_SCRATCHPAD[10..10] ; keep the AE_CTRL byte
    MOV CONST(1, 2) -> MAIN_SCRATCHPAD[2..3]               ; step = 1
    MOV CONST(0, 2) -> MAIN_SCRATCHPAD[4..5]               ; pass counter
    MOV CONST(5, 2) -> MAIN_SCRATCHPAD[6..7]               ; passes

    ; --- read-modify-write, five times ---
rmw:
    EXEC_CSR READ_BUF GYRO_X_CORR_L, len=2, ptr=0          ; read
    MOV MAIN_CSR_DATA_BUF[0..1] -> MAIN_SCRATCHPAD[12..13] ; buffer -> scratchpad
    MOV MAIN_SCRATCHPAD[12..13] -> ALU_OPA
    MOV MAIN_SCRATCHPAD[2..3] -> ALU_OPB
    ALU ADD unsigned                                       ; modify: + 1
    MOV ALU_OUT[0..1] -> MAIN_SCRATCHPAD[12..13]
    EXEC_CSR WRITE_SP GYRO_X_CORR_L, len=2, ptr=12         ; write back
    MOV MAIN_SCRATCHPAD[4..5] -> ALU_OPA
    MOV MAIN_SCRATCHPAD[2..3] -> ALU_OPB
    ALU ADD unsigned
    MOV ALU_OUT[0..1] -> MAIN_SCRATCHPAD[4..5]             ; pass counter += 1
    MOV MAIN_SCRATCHPAD[4..5] -> ALU_OPA
    MOV MAIN_SCRATCHPAD[6..7] -> ALU_OPB
    ALU CMP.EQ unsigned
    BR.COND ALU_CMP_TRUE, finish
    JMP rmw
finish:
    EXEC_CSR READ_BUF GYRO_X_CORR_L, len=2, ptr=0          ; final read-back
    MOV MAIN_CSR_DATA_BUF[0..1] -> MAIN_SCRATCHPAD[14..15]
done:
    JMP done                                               ; Main halts
