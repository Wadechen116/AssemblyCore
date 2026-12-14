# 18_tmp102_temperature

**TMP102 溫度 sensor**，`docs/EDGE_SENSORS.md` 的樣式 P-A：sensor 自己連續量測，Peri 定期讀資料暫存器、發佈，Main 換算後寫進 CSR。

- 硬體都在 `board.achw`：裝置 `tmp102` 是**虛擬 I2C 模組**（`kind = virtual`），用 **sensor 定義** `TMP102`（從 `lib/sensors/TMP102.achw` 匯入）。
- 裝置把定義的產生器（20 → 30 °C 斜坡加雜訊）換成 `gen temp = fixed value=25`：**裝置自己的鍵優先於定義**，數值固定才能手算比對。
- 程式用的 `DEV_TMP102`、`TMP102_TEMP`（溫度暫存器 0x00）、`SID_TEMP_RAW`、`TEMP_Q4_L` 都是產生的定義檔 `board.gen.inc` 給的。

## 手算

| 步驟 | 值 |
|---|---|
| 溫度 25 °C 進暫存器（s16be，倍率 0.00390625） | 25 ÷ 0.00390625 = 6400 = `0x1900`，線上先送高位元組：`19 00` |
| Main 交換位元組 | `0x1900` |
| `ALU SHR 4 signed`（12 bit 值左對齊，取出它） | `0x0190` = 400 |
| 寫進 `TEMP_Q4_L`／`_H`（0x130／0x131） | `0x90`、`0x01`；400 × 0.0625 = **25.0 °C** |

情境檔 `tmp102.scn` 逐項檢查這幾個值，也檢查第二筆讀值與 `slot.overrun == 0`（Peri 每讀一次休息一個計時器週期，約 4.85 ms）。

## 試試看

1. 設計器（File → Hardware）點 **I2C devices → tmp102**：「Sensor definition」是 TMP102；暫存器表只有一列 `gen temp = fixed value=25`。
2. 把它改成 `fixed value=-10` → 暫存器 −10 ÷ 0.00390625 = −2560（`0xF600`），`SHR 4 signed` 後 −160（`0xFF60`，−160 × 0.0625 = −10 °C），負號保留；重跑情境，溫度的檢查會失敗並顯示新的值。
3. 刪掉那一列 → 用定義的斜坡加雜訊；用 Debug 看 `csr[0x130]` 慢慢變大。
4. **Sensor definitions → TMP102** 看欄位表：暫存器 0x00、格式 s16be、倍率 0.00390625、單位 degC。

```
asmc board.gen.inc tmp102.asm -o out/tmp102
asmsim board.gen.inc tmp102.asm --env board.gen.env.cfg --scenario tmp102.scn
```
