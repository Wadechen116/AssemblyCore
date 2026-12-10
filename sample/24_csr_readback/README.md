# 24_csr_readback

把 CSR 讀回 `MAIN_CSR_DATA_BUF`，再從 buffer 搬出來用。

先寫兩個 CSR：`GYRO_X_CORR_L` 寫 0x1234，`AE_CTRL` 寫 0x5A。接著用 `READ_BUF`／`READ8` 讀回 buffer，再用 ALU 比對讀回的值是否正確。最後做 5 次「讀出 → 加 1 → 寫回」，然後停機。

## MAIN_CSR_DATA_BUF 的讀與寫
- **寫入 buffer**：只能用 `EXEC_CSR READ8 csr -> MAIN_CSR_DATA_BUF[n]` 或 `EXEC_CSR READ_BUF csr, len=N, ptr=P`，把 CSR 的值讀進來。
  - 用 `MOV ... -> MAIN_CSR_DATA_BUF` 會得到 E202，範例 07 就是這個錯誤示範。
- **從 buffer 讀出**：用 `MOV MAIN_CSR_DATA_BUF[a..b] -> MAIN_SCRATCHPAD[..]`，或直接搬進 `ALU_OPA`／`ALU_OPB`。
  - 讀取還沒被 READ 寫過的位元組，會得到 W502。
- **寫回 CSR**：`MAIN_CSR_DATA_BUF` 不能直接寫回 CSR，要先搬到 scratchpad，再用 `EXEC_CSR WRITE_SP` 寫出去（v31 起的規則）。

## 試試看
1. **建置（F7）**：輸出面板顯示 `OK`，零警告。
2. **ISA Top**：
   1. 打開 ISA Top，在 `rmw:` 設中斷點，按 F5。
   2. 用 F10 單步：
      - 執行 `READ_BUF` 時，CSR Arbiter 下方的 **READ** 線會亮，MAIN_CSR_DATA_BUF 方塊會閃。
      - 執行 `MOV MAIN_CSR_DATA_BUF[..] -> ...` 時，**MOV** 線（buffer → MAIN_SCRATCHPAD）會亮。
      - 執行 `WRITE_SP` 時，READ 線不會亮。
3. **Memory 面板**：`csrbuf[0..1]` 每圈會跟著 CSR 加 1，變動的位元組會標紅。
4. **CSR 面板**：停機後 `0x120` 是 `0x39`，`0x121` 是 `0x12`，`0x010` 是 `0x5A`。
5. **故意弄錯**：把第一行 `READ_BUF` 刪掉再建置，後面的 `MOV MAIN_CSR_DATA_BUF[0..1]` 會出現 W502，因為讀到了沒寫過的位元組。

## 預期（情境腳本）
`asmsim -I ../common csr_readback.asm --scenario csr_readback.scn` 的結果是 `PASS (7 checks)`，約在第 737,013 週期停機（預設每條指令都從 I2C EEPROM 讀取）。
