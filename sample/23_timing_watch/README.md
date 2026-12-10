# 23_timing_watch

**ISA Top 上每個時序方塊都會動的範例**：以範例 21（三顆 sensor、產生器會變化）為基礎，加上**畫面時序**（Frame Timing）與 **Main Timer**，Main 依「PGL 提交」的規則把結果寫進 CSR。打開專案、按 F5，切到「模擬器」頁（`Ctrl+Shift+M`）看 ISA Top。

範例 21 的 Main 只是輪詢結果槽，沒有用到 Main Timer，環境也沒有畫面時序，所以那兩個方塊不會動；這個範例把它們用上。

## 每個方塊什麼時候會動

| 方塊 | 會動的列 | 什麼時候 |
|---|---|---|
| **Frame Timing WCET** | `VBLANK_OPEN`、`vblank left` | 一幀 20,000 週期（每秒 10 萬週期 → 0.2 秒），最後 4,000 週期是消隱視窗：`VBLANK_OPEN` 每 0.2 秒開 0.04 秒，`vblank left` 在視窗內倒數 |
| **Main Timer** | `done`、`restarts` | Main 每收到一筆結果就啟動一次（40 ticks），跑完 `done` 變 1；`restarts` 每筆加一 |
| **Main Status Flag** | `PERI_RESULT_VALID` | Peri 發佈一筆結果時變 1，Main 取走後變 0 |
| | `PGL_PENDING` | Main 換算完、要提交時設 1（`MAIN_CTRL` bit1），提交後清 0（bit2） |
| | `MAIN_TIMER_DONE` | Main Timer 跑完 |
| | `VBLANK_OPEN` | 同 Frame Timing |
| | `FRAME_END_EVT` | 每個幀邊界鎖存成 1；Main 提交後清掉（bit3），等下一個幀邊界再變 1 |
| | `ALU_CMP_TRUE` | Main 比對 service id（三次 `CMP.EQ`） |
| **ALU** | `OPA`、`OPB`、`OUT` | 比對 service id；TMP102 的值右移 4 |
| **MAIN_SCRATCHPAD** | `[24..31]` | 四個值的影子（下面「CSR」） |
| **CSR** | `GYRO_X_RAW`…`HDC_HUM_RAW` | 每次提交一次寫 8 個 byte |
| **Peri Timer**、**Polling**、**result_slot**、**Arbiter**、裝置卡片 | | 同範例 21：Peri 輪流讀三顆 sensor、等 ready 位元、等量測、發佈後休息 |

**不會動的兩列**：Frame Timing 的 `wcet_pgl`、`wcet_ae` 是 WCET 暫存器，是**固定的參數**（`timing_watch.simparams` 的 `frame.wcet_pgl = 22`），本來就不會隨時間改變。Main Timer 的 `period` 也只在開始時寫一次（40）。

建議觀察方式：
* 把「模擬器」頁的時間軸縮放到約 100,000 週期寬，看得到 5 個幀、消隱視窗的藍色區段，以及 Main 在視窗內的提交。
* 想慢慢看一次提交：在 `commit:` 那一行設中斷點，停下時看 `VBLANK_OPEN`、`vblank left`、`PGL_PENDING`。

## Main 的流程

```
等 PERI_RESULT_VALID → 比對 service id → 取走、換算，存進影子 [24..31]
→ 設 PGL_PENDING → 啟動 Main Timer，等 MAIN_TIMER_DONE
→ 等 PGL_COMMIT_ELIGIBLE（PGL_PENDING、消隱視窗開著、剩餘週期 ≥ frame.wcet_pgl）
→ commit：EXEC_CSR WRITE_SP 一次寫 0x120..0x127
→ 清 PGL_PENDING、清 FRAME_END_EVT → 等 FRAME_END_EVT（下一個幀邊界）→ 回到開頭
```

`.wcet commit_write` 標出提交；`asmc` 算出它最壞 22 週期，`frame.wcet_pgl` 就設成 22：視窗剩不到 22 週期時不算「可提交」，提交一定在視窗內完成。

## CSR（和範例 21 不同：四個值排成一塊）

| CSR | 位址 | 內容 |
|---|---|---|
| `GYRO_X_RAW` | 0x120..0x121 | MPU6050 gyro X 原始值（小端） |
| `TEMP_Q4` | 0x122..0x123 | TMP102，0.0625 °C 為單位 |
| `HDC_TEMP_RAW` | 0x124..0x125 | HDC1080 溫度原始值 |
| `HDC_HUM_RAW` | 0x126..0x127 | HDC1080 濕度原始值 |
| `MAIN_TPER` | 0x320..0x321 | Main Timer 週期 |
| `MAIN_CTRL` | 0x322 | bit0 啟動 Main Timer、bit1 設 PGL_PENDING、bit2 清 PGL_PENDING、bit3 清 FRAME_END_EVT |

Main 把四個值的最新值放在 `MAIN_SCRATCHPAD[24..31]`，每次提交一起寫出，所以只需要一個提交（一個 `.wcet`）。開機時影子清成 0：還沒讀到的 sensor 先寫 0。

## 為什麼用 frontend 抓指令

`timing_watch.simparams` 設 `fetch.source = frontend`：開機時把程式載入程式 SRAM，一條指令只要幾個週期。

硬體預設（範例 21）是每條指令都經 I2C 從 EEPROM 抓，一條約 7,000 週期。一幀只有 20,000 週期、視窗 4,000 週期時，Main 在視窗內判斷「可提交」，下一條提交指令光抓就要 7,000 週期，寫入會落到視窗外（實際跑過：提交落在幀內第 13,717 週期，視窗是 16,000～20,000）。要用 EEPROM 抓指令，幀和視窗都得拉長好幾倍，畫面上就很難看出開關。

## 時間（每秒 100,000 週期）

實際跑過（`asmsim`，用 `timing_watch.simparams`）：

| 事件 | 週期 | 真實時間 |
|---|---|---|
| 第一筆結果（陀螺儀）發佈 | 約 210,000 | 約 2.1 秒 |
| 第一次提交 | 約 216,000（幀內 16,005，視窗剛開） | 約 2.2 秒 |
| 三顆讀完一輪 | 約 930,000 | 約 9.3 秒 |

6,000,000 週期內 20 筆結果、20 次提交，全部在視窗內，沒有 overrun。

## 情境檢查

`timing_watch.scn`：service 1 → 2 → 3 → 1 的順序；每筆都經過 `PGL_PENDING`、提交時 `VBLANK_OPEN == 1`；Main Timer 每筆啟動一次；寫進 CSR 的值在產生器範圍內（範圍同範例 21 README）；Main 清掉 `FRAME_END_EVT` 後，它在幀邊界再變 1（此時視窗關閉）；`slot.overrun == 0`、`peri.error == 0`。

注意：`check_samples.py` 跑情境時會套用專案的 `.simparams`（和 IDE 一樣），這個範例的 `fetch.source` 與 `frame.wcet_pgl` 才會生效。
