; 19_hdc1080_humidity - pattern P-C (docs/EDGE_SENSORS.md 4): start a measurement, wait for it, then read the result.
; The HDC1080 is a virtual I2C module made from the sensor definition in board.achw (copied from lib/sensors/HDC1080.achw):
; writing the register pointer 0x00 starts a measurement of temperature and humidity that takes 15 ms (405000 cycles); a read before
; that gives the previous values. The device fixes the values at 25 degC and 50 %RH so the result can be checked by hand:
;   temperature raw = round((25 + 40) / 165 x 65536) = 25817 = 0x64D9      humidity raw = 50 / 100 x 65536 = 32768 = 0x8000
; One Peri timer run is at most 0xFFFF ticks of 13.5 MHz = about 4.85 ms (docs/EDGE_SENSORS.md L-5), and Peri cannot count
; (L-6): the 15 ms wait is four timer runs written out one after the other.

.main
start:
    BR.COND PERI_RESULT_VALID, dispatch
    JMP     start

dispatch:
    MOV PERI_RESULT_META[0..1] -> ALU_OPA
    MOV CONST(SID_HUM_RAW) -> MAIN_SCRATCHPAD[20..21]
    MOV MAIN_SCRATCHPAD[20..21] -> ALU_OPB
    ALU CMP.EQ unsigned
    BR.COND ALU_CMP_TRUE, handle_hum
    JMP     unknown_service

handle_hum:
    MOV PERI_RESULT_SLOT[0..3]  -> MAIN_SCRATCHPAD[0..3]      ; consume: temp_hi temp_lo hum_hi hum_lo
    MOV MAIN_SCRATCHPAD[1..1]   -> MAIN_SCRATCHPAD[8..8]      ; swap each value to little-endian:
    MOV MAIN_SCRATCHPAD[0..0]   -> MAIN_SCRATCHPAD[9..9]      ;   temperature -> scratch[8..9]
    MOV MAIN_SCRATCHPAD[3..3]   -> MAIN_SCRATCHPAD[10..10]
    MOV MAIN_SCRATCHPAD[2..2]   -> MAIN_SCRATCHPAD[11..11]    ;   humidity    -> scratch[10..11]
    EXEC_CSR WRITE_SP HDC_TEMP_RAW_L, len=2, ptr=8            ; 0xD9 0x64
    EXEC_CSR WRITE_SP HDC_HUM_RAW_L, len=2, ptr=10            ; 0x00 0x80
    JMP     start                                             ; (degC = raw x 165 / 65536 - 40 and %RH = raw x 100 / 65536 are left to the host: L-7)

unknown_service:
    MOV PERI_RESULT_SLOT[0..0] -> MAIN_SCRATCHPAD[12..12]     ; consume and drop
    JMP     start

.peri
service_start:
    EXEC_CSR SET8 PERI_CTRL, PERI_RESET
    EXEC_XFER WRITE dev=DEV_HDC1080, addr=0, addrlen=0, data=0x00   ; no register address: the byte IS the register pointer (0x00) -> measurement starts
    EXEC_CSR WRITE8 PERI_TPER, 0xFF                           ; wait 4 x 0xFFFF ticks = about 19.4 ms > 15 ms
    EXEC_CSR WRITE8 PERI_TPER_H, 0xFF
    EXEC_CSR SET8 PERI_CTRL, PERI_TIMER_START
wait1:
    BR.IF_TIMER_NOT_DONE wait1
    EXEC_CSR SET8 PERI_CTRL, PERI_TIMER_START
wait2:
    BR.IF_TIMER_NOT_DONE wait2
    EXEC_CSR SET8 PERI_CTRL, PERI_TIMER_START
wait3:
    BR.IF_TIMER_NOT_DONE wait3
    EXEC_CSR SET8 PERI_CTRL, PERI_TIMER_START
wait4:
    BR.IF_TIMER_NOT_DONE wait4
    EXEC_XFER READ dev=DEV_HDC1080, len=4, ptr=0, ext=[]      ; no register address: read on from the pointer, temperature then humidity
    EXEC_PUB service=SID_HUM_RAW, src=0, len=4
    EXEC_CSR SET8 PERI_CTRL, PERI_DONE
    JMP service_start
