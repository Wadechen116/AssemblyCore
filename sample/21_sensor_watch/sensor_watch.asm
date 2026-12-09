; 21_sensor_watch - the program of 20_multi_sensor, made to be WATCHED: the devices' generators change (board.achw), and the project
; runs the simulator at 100000 cycles per second (sensor_watch.simparams). Press F5 and look at the ISA Top device cards (docs/EDGE_SENSORS.md
; 10.13): the cards' values move, the line from i2cm_top lights the branch of the device Peri talks to.
;   MPU6050 (gyroscope, pattern P-A with a ready bit)   service 1, 6 bytes    gyro X: sine +-100 dps, Y: ramp -50..50 dps, Z: noise around 0
;   TMP102  (temperature, pattern P-A)                 service 2, 2 bytes    ramp 20 -> 35 degC
;   HDC1080 (humidity, pattern P-C: start, wait, read)  service 3, 4 bytes    temp: sine 20..30 degC, hum: sine 30..70 %RH + noise
; There is ONE result slot and it keeps the old result and drops the new one when Main has not taken it yet (ISA, "Keep Old, Drop New");
; Peri cannot see whether Main has taken it. So Peri rests one timer run (about 4.85 ms) after every publish - far longer than Main needs.
; Main writes the raw values to CSRs as sample 20 does; the scenario checks them against the generators' ranges (they change, so no exact value).

.main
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
    MOV PERI_RESULT_SLOT[0..5]  -> MAIN_SCRATCHPAD[0..5]      ; X_hi X_lo Y_hi Y_lo Z_hi Z_lo
    MOV MAIN_SCRATCHPAD[1..1]   -> MAIN_SCRATCHPAD[8..8]      ; swap X to little-endian
    MOV MAIN_SCRATCHPAD[0..0]   -> MAIN_SCRATCHPAD[9..9]
    EXEC_CSR WRITE_SP GYRO_X_RAW_L, len=2, ptr=8                ; X little-endian
    JMP     start

handle_temp:
    MOV PERI_RESULT_SLOT[0..1]  -> MAIN_SCRATCHPAD[0..1]      ; temp_hi temp_lo
    MOV MAIN_SCRATCHPAD[1..1]   -> MAIN_SCRATCHPAD[8..8]
    MOV MAIN_SCRATCHPAD[0..0]   -> MAIN_SCRATCHPAD[9..9]
    MOV MAIN_SCRATCHPAD[8..9]   -> ALU_OPA
    ALU SHR 4 signed                                          ; 12-bit value in 0.0625 degC steps
    MOV ALU_OUT[0..1]           -> MAIN_SCRATCHPAD[10..11]
    EXEC_CSR WRITE_SP TEMP_Q4_L, len=2, ptr=10               ; 0.0625 degC steps
    JMP     start

handle_hum:
    MOV PERI_RESULT_SLOT[0..3]  -> MAIN_SCRATCHPAD[0..3]      ; temp_hi temp_lo hum_hi hum_lo
    MOV MAIN_SCRATCHPAD[1..1]   -> MAIN_SCRATCHPAD[8..8]
    MOV MAIN_SCRATCHPAD[0..0]   -> MAIN_SCRATCHPAD[9..9]
    MOV MAIN_SCRATCHPAD[3..3]   -> MAIN_SCRATCHPAD[10..10]
    MOV MAIN_SCRATCHPAD[2..2]   -> MAIN_SCRATCHPAD[11..11]
    EXEC_CSR WRITE_SP HDC_TEMP_RAW_L, len=2, ptr=8            ; little-endian
    EXEC_CSR WRITE_SP HDC_HUM_RAW_L, len=2, ptr=10           ; little-endian
    JMP     start

unknown_service:
    MOV PERI_RESULT_SLOT[0..0] -> MAIN_SCRATCHPAD[12..12]     ; consume and drop
    JMP     start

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
