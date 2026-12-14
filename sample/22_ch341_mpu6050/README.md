# 22_ch341_mpu6050

**用 CH341 讀真實的 MPU6050**（`docs/EDGE_SENSORS.md` 10.12、W-9g）。在 IDE 裡按 F5，Peri 對 `DEV_MPU6050` 的每一筆 `EXEC_XFER` 都會經過 CH341 送到真實的 sensor；ISA Top 的卡片變成**綠色**，標籤顯示 `CH341 #0`，數值是 sensor 實際回來的位元組換算的結果。

沒有接 CH341 時也能跑：`asmsim`、`check_samples.py` 沒有即時連線，由裝置的虛擬 I2C 模組回答（同一份程式、同一份情境檔）。

## 設定在哪裡

`board.achw`（硬體設計器 → 「裝置資料來源」）：

```ini
[connection bench]          ; 一塊轉接器
type = ch341
speed = 400                 ; kHz：20 / 100 / 400 / 750

[datasource]
mpu6050 = live bench        ; 裝置 mpu6050 走 bench；實體位址不同時加 addr=0x69
```

用哪一顆 CH341（index 0～3）是**本機設定**，不寫進專案：在「裝置資料來源」頁的「轉接器 index（本機）」欄設定，預設 0。產生的 `board.gen.inc`／`board.gen.env.cfg` 不含這兩個區段。

## 程式做什麼

和範例 02 不同，Peri 先做真實 MPU6050 需要的設定：

| 步驟 | 暫存器 | 為什麼 |
|---|---|---|
| 喚醒 | PWR_MGMT_1（0x6B）= 0x00 | 上電時是睡眠（0x40），陀螺儀讀到 0 |
| 開資料就緒 | INT_ENABLE（0x38）= 0x01 | 不開的話 INT_STATUS（0x3A）bit 0 不會亮，Peri 會一直輪詢到逾時 |
| 讀 WHO_AM_I | 0x75 | MPU6050 回 0x68；發佈 service 1，Main 寫進 CSR `IMU_WHO_AM_I`（0x110） |

之後每一輪：輪詢 0x3A bit 0（有逾時），讀 0x43 起 6 byte（X、Y、Z，高位元組在前），發佈 service 2；Main 轉成低位元組在前，寫進 `GYRO_X/Y/Z_RAW`（0x120～0x125）。換算：131 counts = 1 dps。

## 實機檢查清單（`docs/EDGE_SENSORS.md` 10.11.5 C-1～C-6）

| # | 項目 | 做法 |
|---|---|---|
| C-1 | 模組工作模式 | 跳線設在 I2C／SPI 模式：裝置管理員看到 **1A86:5512**（不是 COM port） |
| C-2 | I/O 電壓 | 跳線切到 **3.3 V**（GY-521 模組本身 VCC 可接 3.3 V 或 5 V） |
| C-3 | 驅動與 DLL | 安裝沁恆 CH341PAR 驅動；`CH341DLLA64.DLL` 要在系統路徑或 IDE 旁邊（找不到時開始模擬會彈出視窗說明） |
| C-4 | 接線確認 | SDA、SCL、3.3 V、GND；在「裝置資料來源」頁按 **[測試連線]**：讀 WHO_AM_I，應顯示 `0x68 (the expected identity: OK)`。讀到 0xFF 表示多半沒有接好（CH341 不回報 NACK） |
| C-5 | 不能模擬的部分 | CH341 收不到 NACK：卡片的 NACK 顯示「-」，Peri 的 NACK 路徑測不到；要測請改用虛擬模組的錯誤注入 |
| C-6 | clock stretching | MPU6050 不用，400 kHz 可用 |

實機上看什麼：

1. 按 F5：卡片綠色、標籤 `CH341 #0`；記憶體頁 CSR 0x110 = 0x68。
2. 轉動 sensor：卡片上 gyro_x／y／z 跟著變；靜止時接近 0（每顆 sensor 有一點偏移）。
3. 拔掉 CH341：模擬停下，彈出「連線失敗」視窗。選「改用虛擬 I2C 模組」→ 卡片變琥珀色、標籤 `virtual (CH341 #0 failed)`，程式接著跑；選「停止模擬」→ 結束這次模擬。
4. 有即時連線時按「重新開始」或在時間軸倒轉，不會詢問：已發生過的交易由這次除錯的錄製回答，不再送給真實 sensor，輸出面板寫一行說明（W-9f，2026-12-10 起；之前會先問「會重新讀寫真實 sensor」，見 docs/EDGE_SENSORS.md 10.16）。

## 情境檢查（沒有 CH341 時）

`ch341_mpu6050.scn`：先發佈 WHO_AM_I = 0x68，再發佈陀螺儀兩次；X、Y 在虛擬模組產生器的範圍內；Main 寫進 `IMU_WHO_AM_I`；沒有掉資料、沒有逾時。模擬速度和範例 21 一樣是每秒 100,000 週期（`ch341_mpu6050.simparams`）。
