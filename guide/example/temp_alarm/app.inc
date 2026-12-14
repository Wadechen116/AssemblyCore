; app.inc - the program's own settings (not facts of the board: those are in board.achw).
; main.asm includes this file with .include "app.inc".

.equ TEMP_LIMIT_C  = 30                    ; the alarm limit in degC
.equ TEMP_LIMIT_Q4 = TEMP_LIMIT_C * 16     ; the same limit in the CSR unit (0.0625 degC per step): 30 x 16 = 480
