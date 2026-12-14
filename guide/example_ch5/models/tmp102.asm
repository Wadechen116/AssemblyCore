; 18_tmp102_temperature - pattern P-A (docs/EDGE_SENSORS.md 4): a sensor that measures continuously; Peri reads its data register now and then.
; The TMP102 is a virtual I2C module made from the sensor definition in board.achw (copied from lib/sensors/TMP102.achw); the device
; replaces the definition's generator with a fixed 25 degC, so the result can be checked by hand:
;   register = 25 / 0.00390625 = 6400 = 0x1900 (12-bit value left-justified, high byte first)  ->  >> 4 = 400 = 0x0190  (400 x 0.0625 = 25.0 degC)
; Every name below (DEV_TMP102, TMP102_TEMP, SID_TEMP_RAW, TEMP_Q4_L, PERI_CTRL ...) comes from board.achw.

.main
start:
    BR.COND PERI_RESULT_VALID, dispatch
    JMP     start

dispatch:                                   ; which service? (BR does not compare ids: ALU does)
    MOV PERI_RESULT_META[0..1] -> ALU_OPA
    MOV CONST(SID_TEMP_RAW) -> MAIN_SCRATCHPAD[20..21]
    MOV MAIN_SCRATCHPAD[20..21] -> ALU_OPB
    ALU CMP.EQ unsigned
    BR.COND ALU_CMP_TRUE, handle_temp
    JMP     unknown_service

handle_temp:
    MOV PERI_RESULT_SLOT[0..1]  -> MAIN_SCRATCHPAD[0..1]      ; consume: temp_hi temp_lo (the order on the bus)
    MOV MAIN_SCRATCHPAD[1..1]   -> MAIN_SCRATCHPAD[8..8]      ; high byte first on the bus, ALU operands are little-endian:
    MOV MAIN_SCRATCHPAD[0..0]   -> MAIN_SCRATCHPAD[9..9]      ; swap into scratch[8..9]
    MOV MAIN_SCRATCHPAD[8..9]   -> ALU_OPA                    ; 0x1900
    ALU SHR 4 signed                                          ; the 12-bit value: 0x0190 = 400 steps of 0.0625 degC (signed: below 0 degC stays negative)
    MOV ALU_OUT[0..1]           -> MAIN_SCRATCHPAD[10..11]
    EXEC_CSR WRITE_SP TEMP_Q4_L, len=2, ptr=10                ; TEMP_Q4_L = 0x90, TEMP_Q4_H = 0x01
    JMP     start

unknown_service:                            ; the unknown-id path must be explicit (spec 12.7)
    MOV PERI_RESULT_SLOT[0..0] -> MAIN_SCRATCHPAD[12..12]     ; consume and drop
    JMP     start

.peri
service_start:
    EXEC_CSR SET8 PERI_CTRL, PERI_RESET                       ; clear the latches of the previous service
    EXEC_XFER READ dev=DEV_TMP102, len=2, ptr=0, ext=[TMP102_TEMP]   ; the temperature register, 2 bytes
    EXEC_PUB service=SID_TEMP_RAW, src=0, len=2
    EXEC_CSR SET8 PERI_CTRL, PERI_DONE
    EXEC_CSR WRITE8 PERI_TPER, 0xFF                           ; then rest about 4.85 ms (0xFFFF ticks of 13.5 MHz) before the next reading
    EXEC_CSR WRITE8 PERI_TPER_H, 0xFF
    EXEC_CSR SET8 PERI_CTRL, PERI_TIMER_START
rest:
    BR.IF_TIMER_NOT_DONE rest
    JMP service_start
