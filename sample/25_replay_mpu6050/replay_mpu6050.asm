; 25_replay_mpu6050 - the program of sample 22, its MPU6050 answering from a RECORDING (docs/SIM.md 4e, docs/EDGE_SENSORS.md 10.16, W-9a).
; board.achw: [datasource] mpu6050 = replay mpu6050_bench.rec -- every EXEC_XFER to DEV_MPU6050 is answered by the next transaction
; recorded, in order, in the IDE and with asmsim --replay mpu6050=mpu6050_bench.rec. A transaction the recording does not have next stops
; the run ("replay mismatch"); on_mismatch=virtual would let the virtual I2C module go on instead.
; Unlike sample 02, Peri first does what a real MPU6050 needs:
;   PWR_MGMT_1   (0x6B) = 0x00   wake up (it starts asleep, 0x40: the gyro reads 0)
;   INT_ENABLE   (0x38) = 0x01   DATA_RDY_EN, so INT_STATUS (0x3A) bit 0 says a new sample is ready
;   WHO_AM_I     (0x75)          0x68 when an MPU6050 answers; 0xFF on a CH341 when nothing does (it cannot see a NACK)
; then reads the gyro (6 bytes from 0x43, high byte first) whenever a sample is ready, and publishes it.
; Main writes WHO_AM_I to IMU_WHO_AM_I and the three axes, little-endian, to GYRO_X/Y/Z_RAW.

.main
start:
    BR.COND PERI_RESULT_VALID, dispatch
    JMP     start

dispatch:
    MOV PERI_RESULT_META[0..1] -> ALU_OPA
    MOV CONST(SID_WHO_AM_I) -> MAIN_SCRATCHPAD[20..21]
    MOV MAIN_SCRATCHPAD[20..21] -> ALU_OPB
    ALU CMP.EQ unsigned
    BR.COND ALU_CMP_TRUE, handle_who
    MOV CONST(SID_GYRO_RAW) -> MAIN_SCRATCHPAD[20..21]
    MOV MAIN_SCRATCHPAD[20..21] -> ALU_OPB
    ALU CMP.EQ unsigned
    BR.COND ALU_CMP_TRUE, handle_gyro
    MOV PERI_RESULT_SLOT[0..0] -> MAIN_SCRATCHPAD[12..12]     ; an unknown service: consume and drop
    JMP     start

handle_who:
    MOV PERI_RESULT_SLOT[0..0]  -> MAIN_SCRATCHPAD[0..0]
    EXEC_CSR WRITE_SP IMU_WHO_AM_I, len=1, ptr=0
    JMP     start

handle_gyro:
    MOV PERI_RESULT_SLOT[0..5]  -> MAIN_SCRATCHPAD[0..5]      ; X_hi X_lo Y_hi Y_lo Z_hi Z_lo
    MOV MAIN_SCRATCHPAD[1..1]   -> MAIN_SCRATCHPAD[8..8]      ; to little-endian
    MOV MAIN_SCRATCHPAD[0..0]   -> MAIN_SCRATCHPAD[9..9]
    MOV MAIN_SCRATCHPAD[3..3]   -> MAIN_SCRATCHPAD[10..10]
    MOV MAIN_SCRATCHPAD[2..2]   -> MAIN_SCRATCHPAD[11..11]
    MOV MAIN_SCRATCHPAD[5..5]   -> MAIN_SCRATCHPAD[12..12]
    MOV MAIN_SCRATCHPAD[4..4]   -> MAIN_SCRATCHPAD[13..13]
    EXEC_CSR WRITE_SP GYRO_X_RAW_L, len=6, ptr=8                ; X, Y, Z little-endian (0x120..0x125)
    JMP     start

.peri
; ---- once: wake the sensor up, enable data ready, read WHO_AM_I
init:
    EXEC_CSR SET8 PERI_CTRL, PERI_RESET
    EXEC_XFER WRITE dev=DEV_MPU6050, addr=0x6B, addrlen=1, data=0x00     ; PWR_MGMT_1: wake up, internal 8 MHz clock
    EXEC_XFER WRITE dev=DEV_MPU6050, addr=0x38, addrlen=1, data=0x01     ; INT_ENABLE: DATA_RDY_EN
    EXEC_XFER READ dev=DEV_MPU6050, addr=MPU6050_ID, addrlen=1, ptr=0    ; WHO_AM_I
    EXEC_PUB service=SID_WHO_AM_I, src=0, len=1
    EXEC_CSR SET8 PERI_CTRL, PERI_DONE
    EXEC_CSR WRITE8 PERI_TPER, 0xFF                           ; rest one timer run: Main takes the result
    EXEC_CSR WRITE8 PERI_TPER_H, 0xFF
    EXEC_CSR SET8 PERI_CTRL, PERI_TIMER_START
init_wait:
    BR.IF_TIMER_NOT_DONE init_wait

; ---- every round: wait for a sample (with a timeout), read the gyro, publish, rest
gyro_start:
    EXEC_CSR SET8 PERI_CTRL, PERI_RESET
    EXEC_CSR WRITE8 POLL_MASK, 0x01                           ; ready = INT_STATUS (0x3A) bit 0
    EXEC_CSR WRITE8 PERI_TPER, 0xFF                           ; timeout 0x7FFF ticks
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
gyro_rest:
    EXEC_CSR WRITE8 PERI_TPER, 0xFF
    EXEC_CSR WRITE8 PERI_TPER_H, 0xFF
    EXEC_CSR SET8 PERI_CTRL, PERI_TIMER_START
gyro_wait:
    BR.IF_TIMER_NOT_DONE gyro_wait
    JMP gyro_start
