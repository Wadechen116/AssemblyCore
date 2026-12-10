; 23_timing_watch - sample 21 (three sensors with changing generators) made so that EVERY timing block of the ISA Top moves:
;   Frame Timing WCET  a short frame (board.achw [timing]): VBLANK_OPEN opens and closes, "vblank left" counts down
;   Main Timer         Main starts it after each result and waits for MAIN_TIMER_DONE
;   Main Status Flag   PGL_PENDING (Main raises it when it has something to commit), PGL_COMMIT_ELIGIBLE, FRAME_END_EVT (latched at
;                      every frame boundary, Main clears it), VBLANK_OPEN, MAIN_TIMER_DONE, PERI_RESULT_VALID, ALU_CMP_TRUE
;   Peri Timer, Polling, result_slot, the arbiter, the CSRs and the device cards move as in sample 21.
; Main keeps the latest value of each sensor in MAIN_SCRATCHPAD[24..31] (little-endian) and writes all 8 bytes to the CSR block 0x120..0x127
; with ONE commit, only inside the vertical blanking window with at least frame.wcet_pgl cycles left (PGL_COMMIT_ELIGIBLE).
;   [24..25] gyro X raw   [26..27] TMP102 in 0.0625 degC steps   [28..29] HDC1080 temperature raw   [30..31] HDC1080 humidity raw

.main
.const SHADOW_INIT db 0, 0, 0, 0, 0, 0, 0, 0

boot:                                       ; the shadow starts at 0: the first commits write 0 for the sensors not read yet
    MOV MAIN_CONST_POOL[@SHADOW_INIT] -> MAIN_SCRATCHPAD[24..31]
start:
    BR.COND PERI_RESULT_VALID, dispatch
    JMP     start

dispatch:                                   ; compare the id with each service in turn
    MOV PERI_RESULT_META[0..1] -> ALU_OPA
    MOV CONST(SID_GYRO_RAW) -> MAIN_SCRATCHPAD[20..21]
    MOV MAIN_SCRATCHPAD[20..21] -> ALU_OPB
    ALU CMP.EQ unsigned
    BR.COND ALU_CMP_TRUE, handle_gyro
    MOV CONST(SID_TEMP_RAW) -> MAIN_SCRATCHPAD[20..21]
    MOV MAIN_SCRATCHPAD[20..21] -> ALU_OPB
    ALU CMP.EQ unsigned
    BR.COND ALU_CMP_TRUE, handle_temp
    MOV CONST(SID_HUM_RAW) -> MAIN_SCRATCHPAD[20..21]
    MOV MAIN_SCRATCHPAD[20..21] -> ALU_OPB
    ALU CMP.EQ unsigned
    BR.COND ALU_CMP_TRUE, handle_hum
    JMP     unknown_service

handle_gyro:
    MOV PERI_RESULT_SLOT[0..5]  -> MAIN_SCRATCHPAD[0..5]      ; X_hi X_lo Y_hi Y_lo Z_hi Z_lo (one read takes the slot)
    MOV MAIN_SCRATCHPAD[1..1]   -> MAIN_SCRATCHPAD[24..24]    ; X little-endian into the shadow
    MOV MAIN_SCRATCHPAD[0..0]   -> MAIN_SCRATCHPAD[25..25]
    JMP     pace

handle_temp:
    MOV PERI_RESULT_SLOT[0..1]  -> MAIN_SCRATCHPAD[0..1]      ; temp_hi temp_lo
    MOV MAIN_SCRATCHPAD[1..1]   -> MAIN_SCRATCHPAD[8..8]
    MOV MAIN_SCRATCHPAD[0..0]   -> MAIN_SCRATCHPAD[9..9]
    MOV MAIN_SCRATCHPAD[8..9]   -> ALU_OPA
    ALU SHR 4 signed                                          ; 12-bit value in 0.0625 degC steps
    MOV ALU_OUT[0..1]           -> MAIN_SCRATCHPAD[26..27]
    JMP     pace

handle_hum:
    MOV PERI_RESULT_SLOT[0..3]  -> MAIN_SCRATCHPAD[0..3]      ; temp_hi temp_lo hum_hi hum_lo
    MOV MAIN_SCRATCHPAD[1..1]   -> MAIN_SCRATCHPAD[28..28]
    MOV MAIN_SCRATCHPAD[0..0]   -> MAIN_SCRATCHPAD[29..29]
    MOV MAIN_SCRATCHPAD[3..3]   -> MAIN_SCRATCHPAD[30..30]
    MOV MAIN_SCRATCHPAD[2..2]   -> MAIN_SCRATCHPAD[31..31]
    JMP     pace

unknown_service:
    MOV PERI_RESULT_SLOT[0..0] -> MAIN_SCRATCHPAD[12..12]     ; consume and drop
    JMP     start

pace:                                       ; a new value is waiting for the commit
    EXEC_CSR SET8   MAIN_CTRL, PGL_SET                         ; PGL_PENDING = 1
    EXEC_CSR WRITE8 MAIN_TPER, 40                              ; Main's own timer: settle for 40 ticks first
    EXEC_CSR WRITE8 MAIN_TPER_H, 0
    EXEC_CSR SET8   MAIN_CTRL, MAIN_TIMER_START
settle:
    BR.COND MAIN_TIMER_DONE, window
    JMP     settle

window:                                     ; the Frame Timing: in the blanking window, with at least the commit's WCET left
    BR.COND PGL_COMMIT_ELIGIBLE, commit
    JMP     window

.wcet commit_write, commit, committed
commit:
    EXEC_CSR WRITE_SP GYRO_X_RAW_L, len=8, ptr=24              ; all four results: CSR 0x120..0x127
committed:
    EXEC_CSR SET8   MAIN_CTRL, PGL_CLEAR                       ; nothing pending any more
    EXEC_CSR SET8   MAIN_CTRL, FRAME_END_CLEAR                 ; then wait for the end of this frame
frame_end:
    BR.COND FRAME_END_EVT, start
    JMP     frame_end

.peri
; ---- MPU6050: wait for its ready bit (with a timeout), read 6 bytes
gyro_start:
    EXEC_CSR SET8 PERI_CTRL, PERI_RESET
    EXEC_CSR WRITE8 POLL_MASK, 0x01                           ; ready = INT_STATUS (0x3A) bit 0
    EXEC_CSR WRITE8 PERI_TPER, 0xFF                           ; timeout 0x7FFF ticks, started once, outside the poll loop
    EXEC_CSR WRITE8 PERI_TPER_H, 0x7F
    EXEC_CSR SET8 PERI_CTRL, PERI_TIMER_START
gyro_poll:
    EXEC_CSR SET8 POLL_CTRL, POLL_CLEAR_W1P
    EXEC_CSR SET8 POLL_CTRL, POLL_ARM_W1P
    EXEC_XFER READ dev=DEV_MPU6050, addr=0x3A, addrlen=1, ptr=0
    BR.IF_READY       gyro_read
    BR.IF_TIMER_DONE  gyro_timeout
    JMP gyro_poll
gyro_read:
    EXEC_XFER READ dev=DEV_MPU6050, len=6, ptr=0, ext=[MPU6050_GYRO_X]
    EXEC_PUB service=SID_GYRO_RAW, src=0, len=6
    EXEC_CSR SET8 PERI_CTRL, PERI_DONE
    JMP gyro_rest
gyro_timeout:
    EXEC_CSR SET8 PERI_CTRL, PERI_ERROR_SET
    EXEC_CSR SET8 PERI_CTRL, PERI_DONE
gyro_rest:                                                    ; leave Main time to take the result
    EXEC_CSR WRITE8 PERI_TPER, 0xFF
    EXEC_CSR WRITE8 PERI_TPER_H, 0xFF
    EXEC_CSR SET8 PERI_CTRL, PERI_TIMER_START
gyro_wait:
    BR.IF_TIMER_NOT_DONE gyro_wait

; ---- TMP102: read the temperature register
temp_start:
    EXEC_CSR SET8 PERI_CTRL, PERI_RESET
    EXEC_XFER READ dev=DEV_TMP102, len=2, ptr=0, ext=[TMP102_TEMP]
    EXEC_PUB service=SID_TEMP_RAW, src=0, len=2
    EXEC_CSR SET8 PERI_CTRL, PERI_DONE
    EXEC_CSR SET8 PERI_CTRL, PERI_TIMER_START                 ; rest (the period is still 0xFFFF)
temp_wait:
    BR.IF_TIMER_NOT_DONE temp_wait

; ---- HDC1080: start the measurement, wait 4 timer runs (> 15 ms), read 4 bytes
hum_start:
    EXEC_CSR SET8 PERI_CTRL, PERI_RESET
    EXEC_XFER WRITE dev=DEV_HDC1080, addr=0, addrlen=0, data=0x00
    EXEC_CSR SET8 PERI_CTRL, PERI_TIMER_START
hum_wait1:
    BR.IF_TIMER_NOT_DONE hum_wait1
    EXEC_CSR SET8 PERI_CTRL, PERI_TIMER_START
hum_wait2:
    BR.IF_TIMER_NOT_DONE hum_wait2
    EXEC_CSR SET8 PERI_CTRL, PERI_TIMER_START
hum_wait3:
    BR.IF_TIMER_NOT_DONE hum_wait3
    EXEC_CSR SET8 PERI_CTRL, PERI_TIMER_START
hum_wait4:
    BR.IF_TIMER_NOT_DONE hum_wait4
    EXEC_XFER READ dev=DEV_HDC1080, len=4, ptr=0, ext=[]
    EXEC_PUB service=SID_HUM_RAW, src=0, len=4
    EXEC_CSR SET8 PERI_CTRL, PERI_DONE
    EXEC_CSR SET8 PERI_CTRL, PERI_TIMER_START                 ; rest, then start again with the gyro
hum_rest:
    BR.IF_TIMER_NOT_DONE hum_rest
    JMP gyro_start
