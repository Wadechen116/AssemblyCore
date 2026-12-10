# 25_replay_mpu6050

**用錄製檔回答 MPU6050 的交易**（`docs/SIM.md` 4e、`docs/EDGE_SENSORS.md` 10.16、W-9a）。程式和範例 22 相同；差別是 `board.achw` 讓裝置 `mpu6050` 改由錄製檔 `mpu6050_bench.rec` 回答：

```ini
[datasource]
mpu6050 = replay mpu6050_bench.rec        ; 對不上時要改用虛擬模組，就加 on_mismatch=virtual
```

Peri 對 `DEV_MPU6050` 的每一筆 `EXEC_XFER`，都由錄製檔裡**下一筆**交易回答（讀到的位元組、ACK／NACK）。程式送出的交易和錄製的下一筆不同（暫存器、長度、讀寫、寫入的值），或錄製已經用完時，預設**停止並報錯**（停止原因「replay mismatch」，訊息會列出錄製的那一筆和程式送出的那一筆）。

## 在哪裡用

| 地方 | 怎麼用 |
|---|---|
| IDE | 開啟專案按 F5。ISA Top 的卡片是**紫色**，標籤 `replay mpu6050_bench.rec`，數值是錄製的位元組換算的結果。硬體設計器 →「裝置資料來源」可以改來源、選錄製檔、選「對不上時」的處理方式 |
| asmsim | `asmsim board.gen.inc replay_mpu6050.asm --env board.gen.env.cfg --scenario replay_mpu6050.scn --replay mpu6050=mpu6050_bench.rec`；對不上時結束碼 3 |
| check_samples.py | 讀 `board.achw` 的 `[datasource]`，自動加上 `--replay`（和 IDE 一樣） |

## 錄製檔從哪裡來

- **IDE 的即時轉送**（範例 22，接 CH341）：每次模擬停下時，真實 sensor 回答過的交易會寫到輸出資料夾的 `<專案名>_<日期時間>.rec`。硬體設計器的「錄製」勾選可以關掉，這是本機設定。
- **asmsim `--record 檔案.rec`**：錄下所有 I2C 裝置的交易，模擬的裝置也可以。

本範例的 `mpu6050_bench.rec` **不是實機資料**：它是用 `asmsim --record` 從範例 22 的虛擬 I2C 模組錄下的，兩次陀螺儀讀值再手動改成固定值，好讓情境檔能確認數值確實來自錄製檔（虛擬模組的數值是正弦波加雜訊，每次不同）。檔頭的 `#! note` 也有寫明。

| 讀值 | X | Y | Z |
|---|---|---|---|
| 第 1 次 | 525（4.0 dps） | -130（-0.99 dps） | 65（0.50 dps） |
| 第 2 次 | 570（4.35 dps） | -176（-1.34 dps） | -32（-0.24 dps） |

## 試試看對不上的情況

把 `replay_mpu6050.asm` 裡讀陀螺儀的長度從 6 改成 4，或刪掉錄製檔最後一行再執行：模擬會在那筆交易停下，輸出面板（或 asmsim）會說明錄製的是哪一筆、程式送的是哪一筆。改成 `on_mismatch=virtual` 再試一次，會看到從那一筆起改由虛擬模組回答，並有一行說明。

## 檔案

| 檔案 | 內容 |
|---|---|
| `board.achw` | 硬體描述（同範例 22，沒有 `[connection]`，`[datasource]` 改成 replay） |
| `board.gen.inc`、`board.gen.env.cfg` | 由 `asmhw gen board.achw` 產生 |
| `replay_mpu6050.asm` | 程式（同範例 22） |
| `replay_mpu6050.scn` | 情境檔：檢查服務順序、WHO_AM_I，以及兩次陀螺儀的數值就是錄製的數值 |
| `mpu6050_bench.rec` | 錄製檔（格式見 `docs/SIM.md` 4e） |
| `replay_mpu6050.simparams` | 模擬速度（同範例 22） |
