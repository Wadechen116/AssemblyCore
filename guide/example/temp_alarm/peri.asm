; peri.asm - the Peri sequencer: read the TMP102 again and again and hand each raw reading to Main.
; DEV_TMP102, TMP102_TEMP, SID_TEMP_RAW, PERI_CTRL ... come from board.gen.inc (the first source of the project).

.peri
service_start:
    EXEC_CSR SET8 PERI_CTRL, PERI_RESET                              ; clear the done / error latches of the previous round
    EXEC_XFER READ dev=DEV_TMP102, len=2, ptr=0, ext=[TMP102_TEMP]   ; 2 bytes from register 0x00 -> PERI_RX_BUF[0..1]
    BR.IF_ERROR finish                                               ; no answer (NACK): PERI_RX_BUF still holds old bytes, do not publish
publish:
    EXEC_PUB service=SID_TEMP_RAW, src=0, len=2                      ; PERI_RX_BUF[0..1] -> result slot, service id SID_TEMP_RAW
finish:
    EXEC_CSR SET8 PERI_CTRL, PERI_DONE                               ; this round is over
    EXEC_CSR WRITE8 PERI_TPER, 0xFF                                  ; rest 0xFFFF timer ticks (about 4.85 ms at 13.5 MHz) ...
    EXEC_CSR WRITE8 PERI_TPER_H, 0xFF
    EXEC_CSR SET8 PERI_CTRL, PERI_TIMER_START                        ; ... starting now
rest:
    BR.IF_TIMER_NOT_DONE rest                                        ; wait here until the timer has run out
    JMP service_start                                                ; then read again
