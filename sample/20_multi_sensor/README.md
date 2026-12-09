# 20_multi_sensor

**同一條 I2C bus 上三顆 sensor**：MPU6050（陀螺儀）、TMP102（溫度）、HDC1080（溫濕度）。Peri 依序讀，每顆用自己的 service id 發佈；Main 依 id **分派**到三個處理流程（`docs/EDGE_SENSORS.md` S6）。

| sensor | 樣式 | service | 長度 | Peri 怎麼讀 | Main 寫進 |
|---|---|---|---|---|---|
| MPU6050 | P-A，有 ready bit | `SID_GYRO_RAW` = 1 | 6 | poll 0x3A bit 0（有逾時）→ 讀 0x43 起 6 bytes | `GYRO_X_RAW` 0x120 |
| TMP102 | P-A | `SID_TEMP_RAW` = 2 | 2 | 讀 0x00 兩個 bytes | `TEMP_Q4` 0x130（右移 4） |
| HDC1080 | P-C | `SID_HUM_RAW` = 3 | 4 | 寫指標 0x00 → 等 4 段計時器 → 讀 4 bytes | `HDC_TEMP_RAW` 0x140、`HDC_HUM_RAW` 0x142 |

三個裝置都是虛擬 I2C 模組，sensor 定義從 `lib/sensors` 匯入；數值在裝置上固定（陀螺儀 X 10 dps、Y −5 dps、Z 0，溫度 25 °C，濕度 50 %RH）。

## 結果槽只有一筆

ISA 的結果槽是「**留舊的、丟新的**」（Keep Old, Drop New）：Main 還沒取走上一筆時，新的一筆被丟掉，`slot.overrun` 變 1。Peri 又看不到 Main 取走了沒有。所以 Peri **每發佈一筆就休息一個計時器週期**（0xFFFF tick ≈ 4.85 ms），比 Main 分派加處理需要的時間長得多。

情境檔確認：連續跑完一輪後 `slot.overrun == 0`。另外驗證過：模擬 800 萬週期（好幾輪）也是 0；拿掉陀螺儀之後的休息（`JMP gyro_rest` 改成 `JMP temp_start`），約 268000 週期時 TMP102 的結果就被丟掉（`slot.overrun == 1`）。

## 手算

| 值 | 換算 | 結果 |
|---|---|---|
| 陀螺儀 X 10 dps | round(10 ÷ 0.00763) = 1311 | `0x051F`；線上 `05 1F`，CSR 0x120 = `1F`、0x121 = `05` |
| TMP102 25 °C | 25 ÷ 0.00390625 = `0x1900`，>> 4 | 400 = `0x0190`；CSR 0x130 = `90`、0x131 = `01` |
| HDC1080 25 °C | round(65 ÷ 165 × 65536) | 25817 = `0x64D9` |
| HDC1080 50 %RH | 50 ÷ 100 × 65536 | 32768 = `0x8000` |

## 試試看

1. 照上面拿掉一段休息，跑情境：`slot.overrun == 0` 失敗。
2. 設計器把服務 `SID_TEMP_RAW` 的 Payload bytes 改成 4 → **W517**（Peri 發佈 2 bytes 與契約不符）。
3. 刪掉 Main 的 `handle_hum` 分派那三行（`MOV CONST(SID_HUM_RAW)…` 到 `BR.COND …, handle_hum`）→ **W510**：Peri 發佈了 service 3，但 Main 從不依它分派。
4. Debug（F5）時監看 `slot.service_id`，看 1、2、3 輪流出現。

## 在 ISA Top 看三張裝置卡片

打開「模擬器」頁面的 ISA Top，架構圖下方會有三張藍色卡片：mpu6050（0x68）、tmp102（0x48）、hdc1080（0x40），每顆虛擬裝置一張（`docs/EDGE_SENSORS.md` 10.13）。還沒 Debug 時就看得到卡片，數值是「-」；按 F5 後才有數值。卡片用一條連線接到 i2cm_top。

* 每張卡片顯示 sensor 定義與類型（例如「MPU6050 (陀螺儀)」）、最近一筆交易（例如 `R 0x43 x6 : 05 1F FD 71 00 00`，和上面手算的 `05 1F` 相同）、各欄位**現在這一刻**的產生值與單位（gyro_x 10.00 dps、temp 25.00 …）、XFER 次數（`EXEC_XFER` 對它讀寫了幾次）和 NACK 次數。
* Peri 讀寫哪一顆，從 i2cm_top 到那張卡片的連線就亮一下（青色流動虛線），卡片外框也閃，可以看到三顆輪流被讀。NACK 時是紅色：在硬體設計器的 tmp102 裝置加一行 `fault nack_every = 3`（每 3 次交易 NACK 一次），重新 Debug 就看得到；試完記得刪掉。
* 在硬體設計器新增一個 virtual 裝置，卡片馬上多一張；刪除就消失。Debug 中改的話，標題旁會提示重新開始 Debug。
* HDC1080 是寫入觸發量測（`measure = on_write`）：第一次量測完成前，hum、temp 顯示「- (not measured yet)」。
* 用時間軸倒回到某個週期，卡片也回到那時候：XFER 次數、最近一筆、數值都跟著回去。例如倒回到 1000 週期，三張都是「尚無 XFER」。
* 點卡片會開啟硬體設計器並選到那個裝置，可以直接改產生器，例如把 `gen gyro_x` 改成 `sine center=0 amp=50 period=2000000`，重新 Debug 後看數值變化。
