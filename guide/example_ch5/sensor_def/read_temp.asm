; Chapter 5 (sensor definition variant): register name TEMP_TEMP comes from the TMP102 definition
.main
start:
    BR.COND PERI_RESULT_VALID, take        ; wait until Peri has published a result
    JMP start
take:
    MOV PERI_RESULT_SLOT[0..1] -> MAIN_SCRATCHPAD[0..1]   ; the 2 bytes as they came on the bus (high byte first)
done:
    BR.COND ALWAYS, done                   ; a branch to itself: Main stops here

.peri
    EXEC_XFER READ dev=DEV_TEMP, len=2, ptr=0, ext=[TEMP_TEMP]   ; read registers 0x00..0x01 of the sensor
    EXEC_PUB service=SID_TEMP, src=0, len=2                       ; hand the 2 bytes to Main
stop:
    BR.ALWAYS stop                         ; Peri stops here
