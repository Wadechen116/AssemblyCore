# 讀取市售 I2C Sensor（Edge 端 Sensor）：可行性評估與實作方法

建立日期：2026-12-07 ・ 狀態：**評估文件，程式尚未修改** ・ 依據：MicroISA v31（`docs/MicroISA_v31_assembly_compiler_handoff.md`，以下寫成「ISA §n」）、`profiles/default.profile`（`planning-default`）、本專案現有的組譯器／模擬器原始碼

> **一句話**：讀取溫度、陀螺儀等市售 I2C sensor **在目前的架構下就能做**：由 Peri 程式用 `EXEC_XFER` 讀，再用 `EXEC_PUB` 交給 Main 換算。這條路徑已經有可執行的範例（`sample/02_imu_gyro`）。
> 但 ISA 有幾項**硬限制**，會讓部分 sensor 或部分用法做不到（第 3、5 節）。工具端也還缺 sensor 函式庫、比較像真實元件的模擬模型，以及依元件規格做的檢查（第 6、7 節）。
> 本文件只做評估與規劃，**任何程式修改都要先列出範圍、經使用者確認後才動工**。

---

## 目錄

- [0. 結論總表](#0-結論總表)
- [1. 讀 EEPROM 與讀 Sensor 是兩條不同的路](#1-讀-eeprom-與讀-sensor-是兩條不同的路)
- [2. 讀一顆 Sensor 的完整流程（逐步說明）](#2-讀一顆-sensor-的完整流程逐步說明)
- [3. ISA 能力對照：支援／有限制／不支援](#3-isa-能力對照支援有限制不支援)
- [4. 常見 Sensor 存取模式與代表元件](#4-常見-sensor-存取模式與代表元件)
- [5. 資源預算：一個程式能放多少 Sensor](#5-資源預算一個程式能放多少-sensor)
- [6. 工具鏈現況：已經有的與缺少的](#6-工具鏈現況已經有的與缺少的)
- [7. 建議的工作項目（尚未實作）](#7-建議的工作項目尚未實作)
- [8. 要請 RTL／規格負責人確認的問題](#8-要請-rtl規格負責人確認的問題)
- [9. 要請使用者決定的事項](#9-要請使用者決定的事項)
- [10. 參考](#10-參考)

標記說明：

| 標記 | 意思 |
|---|---|
| ✅ 支援 | 現在的 ISA 與工具就能做 |
| ⚠️ 有限制 | 能做，但有上限、要繞道，或要付出明顯的時間／資源代價 |
| ❌ 不支援 | 依 ISA v31 做不到；只有 RTL 改規格才能做 |
| 🔧 工具缺口 | ISA 允許，但本專案的工具（組譯器、模擬器、IDE）還沒提供 |
| ❓ 待確認 | 規格交給 profile 或沒寫清楚，要問 RTL |

---

## 0. 結論總表

| 問題 | 答案 |
|---|---|
| 目前的架構能不能讀市售 I2C sensor？ | **能**。Peri 的 `EXEC_XFER` + DeviceMap 就是為外部 I2C 裝置設計的（ISA §4.7~4.9）；`sample/02_imu_gyro` 已經示範讀 MPU 系列陀螺儀 |
| 需要改 ISA 嗎？ | 大多數 sensor **不用**。只有要「一次寫多個 byte」「寫入位址大於 0x3FF 的暫存器」「SPI」「10-bit I2C 位址」「sensor 中斷腳」時才需要 RTL 改規格（第 3.3 節） |
| 主要的限制在哪裡？ | ① 寫入一次只能 1 個資料 byte；② Peri 沒有 ALU／MOV、不能數迴圈次數；③ Main 的 ALU 是 16-bit、沒有除法與浮點數；④ 每次讀取最多 32 bytes；⑤ 最多 8 個裝置；⑥ Peri 計時器一次最長約 4.85 ms（第 3 節） |
| 工具端要補什麼？ | sensor 函式庫（`.inc`／`.achw`）、能模擬「寫入會改變狀態」的裝置模型、依元件規格的組譯器檢查、積木、範例與文件（第 7 節） |
| 現在可以先做的 | 第 7 節的 P1（函式庫、模擬裝置模型、範例），都不需要 RTL 回覆 |

---

## 1. 讀 EEPROM 與讀 Sensor 是兩條不同的路

| | 讀 EEPROM（程式本身） | 讀 Sensor（程式的資料） |
|---|---|---|
| 誰發起 | 硬體 decoder／開機載入（boot load），使用者程式**看不到**這些讀取 | **Peri 程式**用 `EXEC_XFER` 主動讀 |
| 讀什麼 | opcode、描述表、常數池、DeviceMap（`docs/EEPROM.md`） | sensor 的暫存器或命令回覆 |
| 讀到哪裡 | instruction SRAM（v31）或直接給 decoder（模擬器的 `fetch.source = eeprom`） | `PERI_RX_BUF[0..31]` |
| 格式由誰定義 | ROM Structure（E2pRom_Generator 的 JX0340 layout）與 `.eeprom.json` | `.devmap`（實體位址）＋ XFER 描述子（暫存器位址、長度）＋ `.service`（交給 Main 的資料格式） |
| 之後怎麼用 | decoder 組成指令執行 | `EXEC_PUB` 複製到 `PERI_RESULT_SLOT`，Main 用 `MOV` 取出計算 |

**影響**：兩者可能在**同一條 I2C bus** 上（模擬器預設 EEPROM 在 0x50，與 Peri 的 `EXEC_XFER` 共用 bus，先到先用，同一個 cycle 時 Main 優先，見 `docs/EEPROM.md` 第 4 節）。sensor 讀取越多，取指令就越慢，反之亦然（第 3.2 節 L-10）。

---

## 2. 讀一顆 Sensor 的完整流程（逐步說明）

以下每一步都列出：**做法**、**支援狀況**、**限制**、**影響**、**可行做法**。步驟順序也是建議的程式結構。

```text
 Peri                                                Main
 ─────────────────────────────────────────────       ─────────────────────────────────────────
 S1 宣告裝置（.devmap / .service）                    （共用同一份 .inc）
 S2 初始化：逐一寫設定暫存器（EXEC_XFER WRITE）
 S3 觸發量測（寫命令／寫模式暫存器）
 S4 等待：計時器 + poll ready bit
 S5 讀取資料（EXEC_XFER READ，1~32 bytes）
 S6 發佈（EXEC_PUB service=SID）           ───►      S7 等結果、判斷是哪個 service
                                                       S8 取出資料、換位元組順序、有號數
                                                       S9 換算（移位、乘法、加減、比較）
                                                       S10 輸出（EXEC_CSR WRITE_SP 寫 CSR）
 S11 錯誤處理（NACK、逾時）  ───(error/done)───►      S11 Main 檢查 PERI_ERROR / PERI_NO_ERROR
```

### S1. 宣告裝置與資料契約

- **做法**：在共用的 `.inc` 裡寫
  ```asm
  .devmap 1, I2C, 0x48, DEV_TMP102          ; DeviceMap 第 1 項：I2C 7-bit 位址 0x48
  .service SID_TEMP_RAW = 2, len=2, big     ; 交給 Main 的資料：2 bytes，高位元組先
  ```
- **支援**：✅ `.devmap i, I2C, addr7 [, name]`（i = 0..7）、`.service NAME = n, len=N, big|little`（`docs/ASM_SYNTAX.md` 第 3、12 節）。
- **限制**：
  - DeviceMap 最多 **8 個裝置**（`device_map_depth = 8`；描述子的 `dev_sel` 只有 3 bits，ISA §4.7）。
  - 只有 **7-bit** I2C 位址；bus 類型目前只有 I2C（ISA §4.9）。
  - service id 只有 **1..15**（4 bits，ISA §4.10）。
- **影響**：同一個程式最多接 8 顆 sensor；兩顆同型號 sensor 要用不同的硬體位址腳（例如 TMP102 的 ADD0），否則位址衝突。
- **可行做法**：位址固定、數量少於 8 的應用沒有問題；超過 8 顆要用 I2C mux（例如 TCA9548A，本身也占一個 DeviceMap 項目，切換通道是一次單 byte 寫入）或拆成多個程式。

### S2. 初始化（寫設定暫存器）

- **做法**：每個要設定的暫存器寫一次：
  ```asm
  EXEC_XFER WRITE dev=DEV_IMU, addr=0x6B, addrlen=1, data=0x00   ; PWR_MGMT_1：喚醒（8A8D）
  ```
- **支援**：✅ 單 byte 寫入，三種格式（ISA §4.7）：
  | addrlen | 線上送出 | 用途 |
  |---:|---|---|
  | 0 | `D` | 沒有暫存器位址的命令 sensor |
  | 1 | `A, D`（8A8D） | 大多數 sensor |
  | 2 | `A_hi, A_lo, D`（16A8D） | 16-bit 暫存器位址，但 **A ≤ 0x3FF** |
- **限制**：
  - ❌ **一次只能寫 1 個資料 byte**：ISA 明定 MultiByte WRITE 非法、沒有 TX buffer（ISA §4.8、文件開頭「不可自行實作」清單）。
  - ❌ **16A8D 的位址只有 10 bits**（0x0000~0x03FF）：`xfer_addr10` 欄位寬度（ISA §4.7）。
  - ⚠️ 每個不同的「(裝置, 位址長度, 位址)」組合占一個 **XFER 單 byte 描述子**（最多 32 個，`peri_xfer1_depth`，單 byte 讀取也共用這張表）；資料 byte 放在指令裡，**同一個暫存器寫不同值會共用描述子**。
  - ⚠️ Peri 程式碼最多 **256 bytes**（`max_code_bytes`），每次寫入占 2 bytes 程式碼。
- **影響**：
  - 設定暫存器是 **16-bit 的 sensor**（例如 INA219、ADS1115、HDC1080 的設定暫存器要求一次寫 2 bytes）**無法正確設定**。
  - 暫存器位址空間大於 0x3FF 的元件（例如部分 ToF、影像 sensor）**寫不到高位址的暫存器**。
  - 初始化表很長的元件（幾十個暫存器）會耗盡描述子或程式碼空間。
- **可行做法**：
  - 選用「設定暫存器是 8-bit」的元件（多數溫度、IMU、加速度計屬於這類）。
  - 16-bit 設定暫存器的元件：先查 datasheet 是否接受**分兩次寫高／低 byte**（大多數**不接受**，會把第二次當成新的指標）；若不接受，只能使用上電預設值，或等 RTL 支援多 byte 寫入（第 8 節 Q1）。
  - 初始化很長：只寫必要的暫存器；或由外部 MCU／主機在上電時先設定好，Peri 只負責讀。

### S3. 觸發量測

- **做法**：
  - 連續量測模式的 sensor（IMU、多數溫度 sensor）：S2 設定好之後就會自己更新，**不需要每次觸發**。
  - 單次量測（one-shot）或命令式 sensor：每次讀之前寫一次命令，例如 SHT31 的 `0x24 0x00` 寫成 `EXEC_XFER WRITE dev=DEV_SHT31, addr=0x24, addrlen=1, data=0x00`（ISA §4.7 明確允許這種寫法）。
- **支援**：✅ 只要命令是 1~3 bytes 且能拆成「A 位址 + 1 個 D」：2-byte 命令 = 8A8D；3-byte 命令 = 16A8D（但前兩 bytes 組成的 A 必須 ≤ 0x3FF）。
- **限制**：❌ 4 bytes 以上的命令、或 3-byte 命令的前兩 bytes 大於 0x03FF，送不出去。
- **影響**：個別元件的特殊命令（例如帶參數的命令）可能無法使用。
- **可行做法**：查 datasheet，挑用 2-byte 命令就能完成的模式。**ISA 規定不可因為看到 16-bit 命令就自動選 16A8D**（那會變成 3 個資料 bytes），組譯器端應提供元件層級的寫法（第 7 節 W-3）。

### S4. 等待資料備妥（計時器與 poll）

- **做法**（`sample/02_imu_gyro` 的寫法）：
  ```asm
  EXEC_CSR WRITE8 POLL_MASK, 0x01                 ; ready 是狀態暫存器 bit 0
  EXEC_CSR WRITE8 PERI_TPER, 0xFF                 ; 逾時計時器
  EXEC_CSR WRITE8 PERI_TPER_H, 0x7F
  EXEC_CSR SET8 PERI_CTRL, PERI_TIMER_START
  poll_loop:
      EXEC_CSR SET8 POLL_CTRL, POLL_CLEAR_W1P
      EXEC_CSR SET8 POLL_CTRL, POLL_ARM_W1P       ; 下一次成功讀入 RX_BUF[0] 時判斷 ready
      EXEC_XFER READ dev=DEV_IMU, addr=0x3A, addrlen=1, ptr=0
      BR.IF_READY      read_data
      BR.IF_TIMER_DONE timeout
      JMP poll_loop
  ```
- **支援**：✅ poll ready bit、逾時、固定延遲（計時器到期旗標，ISA §6；`docs/TIMERS.md`）。
- **限制**：
  - ⚠️ poll 的判斷**固定**是 `(PERI_RX_BUF[0] & POLL_MASK) != 0`（ISA §6），只能看「遮罩內有沒有任何一個 bit 是 1」。不能判斷「等於某個值」、不能判斷多個 bit 同時成立，也不能看 RX_BUF[0] 以外的 byte。
  - ⚠️ `BR.IF_NOT_READY` 可以等「忙碌 bit 變成 0」（例如 BMP280 status 的 measuring bit）。
  - ⚠️ **Peri 計時器一次最長約 4.85 ms**：週期暫存器目前是 2 bytes（規劃值），時脈 13.5 MHz（`clock.timer_hz`），65535 ÷ 13.5 MHz ≈ 4.85 ms。
  - ⚠️ **Peri 不能數迴圈次數**（沒有 ALU、沒有 MOV、沒有 scratchpad，ISA 開頭「不可自行實作」清單）。要等更久只能把「重新啟動計時器 + 等待」**展開寫 N 次**，每次占程式碼；或交給 Main 計時。
  - ❌ **沒有 sensor 中斷腳（DRDY／INT）的條件**：Peri 的分支條件只有 ALWAYS、READY、NOT_READY、TIMEOUT、ERROR、NO_ERROR、TIMER_DONE、TIMER_NOT_DONE、ERET（ISA §4.11）。只能用 I2C 讀狀態暫存器 poll。
- **影響**：
  - 量測時間長的 sensor（例如 SHT31 高重複性約 15 ms、部分氣壓 sensor 數十 ms）要展開 4 次以上的計時器等待，或改用低精度、較快的模式。
  - poll 會一直占用 I2C bus（與 EEPROM 取指令共用時影響更大，L-10）。
- **可行做法**：
  - 優先用「連續量測模式 + 固定週期讀取」，不 poll ready：每個 frame（例如 60 fps ≈ 16.7 ms）讀一次，量測早已完成。
  - 必須 poll 時，在每次 poll 之間加一段計時器等待，降低 bus 占用。
  - 等待時間大於 4.85 ms：展開多段計時器；或確認 RTL 的計時器寬度、預除器是否可調（第 8 節 Q6）。

### S5. 讀取資料

- **做法**：
  ```asm
  EXEC_XFER READ dev=DEV_IMU, len=6, ptr=0, ext=[0x43]        ; 從暫存器 0x43 起連續讀 6 bytes（多 byte 讀取）
  EXEC_XFER READ dev=DEV_TMP102, addr=0x00, addrlen=1, ptr=6  ; 單 byte 讀取
  EXEC_XFER READ dev=DEV_SHT31, len=6, ptr=8, ext=[]          ; 沒有暫存器位址，直接讀 6 bytes（命令式 sensor）
  ```
- **支援**：
  - ✅ 多 byte 讀取 1~32 bytes，位址 0~2 bytes 放在指令後面（`ext`），**每個位址 byte 都是完整的 8 bits**，所以 16-bit 暫存器位址的**讀取**沒有 0x3FF 的限制（ISA §4.8）。
  - ✅ 資料依 bus 上的順序寫入 `PERI_RX_BUF[ptr..ptr+len-1]`。
- **限制**：
  - ⚠️ 每次最多 **32 bytes**，且 `ptr + len ≤ 32`（RX buffer 只有 32 bytes）。
  - ⚠️ 寫位址和讀資料之間是 **repeated START 還是 STOP + START**，規格寫「需要 XFER/I²C controller profile 的明確 contract」（ISA §4.7）。❓ 第 8 節 Q2。
  - ⚠️ **clock stretching**（sensor 拉住 SCL）：模擬器有參數 `i2c.stretch`，但硬體 I2C controller 是否支援要確認。❓ 第 8 節 Q3。
  - ❌ 讀取長度**不能由資料決定**（例如先讀 FIFO 計數再讀那麼多 bytes）：Peri 不能計算。
  - ❌ 不支援 SMBus PEC、10-bit 位址。
- **影響**：
  - FIFO 讀取（例如 IMU 的 FIFO 一次幾百 bytes）只能固定長度、分段讀。
  - 若硬體在位址與讀取之間送 STOP，少數要求 repeated START 的 sensor 會回錯的資料。
- **可行做法**：
  - 不使用 FIFO，直接讀資料暫存器（最新值）。
  - 需要大量資料時，拆成多次 32 bytes 的讀取，每次接一個 `EXEC_PUB`。
  - 會 clock stretching 的元件改用 no-hold 模式（例如 HTU21D 的 no-hold master 命令 + 計時器等待）。

### S6. 發佈給 Main

- **做法**：`EXEC_PUB service=SID_IMU_GYRO_RAW, src=0, len=6`，再 `EXEC_CSR SET8 PERI_CTRL, PERI_DONE`。
- **支援**：✅ 複製 `PERI_RX_BUF[src..src+len-1]` 到 `PERI_RESULT_SLOT`，帶 service id（ISA §4.10）。組譯器檢查 W508（發佈尚未讀入的 byte）、W517（長度與 `.service` 宣告不符）。
- **限制**：
  - ⚠️ 每次最多 32 bytes；service id 1..15。
  - ⚠️ ResultSlot 只有**一筆**，規則是 **Keep Old, Drop New**（ISA 開頭對照表）：Main 還沒取走上一筆時，新的一筆會被丟掉。
- **影響**：多顆 sensor 共用同一個 ResultSlot；Main 處理太慢會掉資料，而且**丟掉的是新的那筆**。
- **可行做法**：
  - 每顆 sensor 用不同的 service id，Main 依 id 分派（`sample/02_imu_gyro` 的 `dispatch`）。
  - 把同一時刻要用的資料一次讀完、一次發佈（例如 6 bytes 的 XYZ），而不是分三次發佈。
  - 估算 Main 的處理時間（組譯器的 WCET 報告），確認在下一筆發佈之前取走。

### S7. Main 等待結果並判斷 service

- **做法**：`BR.COND PERI_RESULT_VALID, dispatch`，再用 ALU 比對 `PERI_RESULT_META[0..1]`（service id）與常數。
- **支援**：✅（`sample/02_imu_gyro`）。
- **限制**：⚠️ BR 本身不能比較 service id，要經過 MOV → ALU CMP → BR（ISA §7.3.2），每個 service 多花幾條指令。
- **可行做法**：service 少時逐一比較；service 多時用 cascade（`sample/04_alu_cascade`）。

### S8. 取出資料、換位元組順序、有號數

- **做法**：`MOV PERI_RESULT_SLOT[0..5] -> MAIN_SCRATCHPAD[0..5]`，再用 MOV 交換高低位元組。ALU 的運算元是 16-bit、**little-endian**（byte 0 = 低位元組）；多數 sensor 在 bus 上先送高位元組（big-endian），所以要交換。
- **支援**：✅ `.service ..., big` 讓組譯器知道線上的順序；W514 會在「高位元組在前的 2-byte 值沒有交換就進 ALU」時警告（`docs/ASM_SYNTAX.md` 第 12 節）。ALU 有 signed／unsigned 模式（MicroISA §6）。
- **限制**：⚠️ 每個 16-bit 值的交換要 2 條 MOV；ALU 運算元只能從 scratchpad 經 MOV 進來（`docs/ASM_SYNTAX.md` 第 4 節的資料流）。
- **可行做法**：只換算真正要用的軸／欄位。

### S9. 換算

- **支援**：✅ ALU 有 ADD、SUB、MUL（16×16 → 32-bit）、INC、DEC、CMP（EQ／NE／LT／GE）、AND／OR／XOR／NOT、SHL／SHR 1~8 bits（含算術右移）（MicroISA §6.3~6.8）。
- **限制**：
  - ❌ **沒有除法、沒有浮點數**（ISA 開頭「不可自行實作」清單）。
  - ⚠️ 運算元是 **16-bit**；ADD／SUB 結果 17-bit，MUL 結果 32-bit，但下一次運算又只能取 16-bit 運算元。
  - ⚠️ 移位一次最多 8 bits。
  - ⚠️ Main 程式碼最多 256 bytes，ALU 描述子最多 64 個，MOV 描述子最多 64 個。
- **影響**：
  | 換算類型 | 可行性 | 說明 |
  |---|---|---|
  | 去掉低位元（例如 TMP102 12-bit 左對齊：右移 4） | ✅ | 一次 SHR |
  | 減偏移（bias）、加補償值 | ✅ | `sample/02_imu_gyro` |
  | 乘上比例係數（定點數，例如 ×0.0625 = ×1 再右移 4） | ✅ | 乘法 + 移位，係數要事先換成定點數 |
  | 門檻比較、上下限 | ✅ | CMP + BR |
  | 除以變數 | ❌ | 改成「乘以事先算好的倒數（定點數）」；除數不是常數就做不到 |
  | 32-bit／64-bit 補償公式（例如 Bosch BMP280／BME280 的官方補償） | ❌（實務上） | 要用多段 16-bit 運算模擬 32/64-bit，程式碼與描述子很快用完 |
  | CRC-8 檢查（例如 SHT3x 每 2 bytes 帶 1 byte CRC） | ⚠️ 很貴 | 每個 bit 要移位 + XOR + 判斷，一個 byte 數十條指令；通常不檢查或交給外部 |
  | 平方根、三角函數（例如由加速度算角度） | ❌（實務上） | 查表也受常數池 256 bytes 限制 |
- **可行做法**：
  - 晶片內只做「線性換算 + 門檻判斷」，複雜的換算把**原始值**寫到 CSR 交給外部 MCU／主機。
  - 係數事先用工具算成定點數，放進常數池。

### S10. 輸出

- **做法**：`EXEC_CSR WRITE_SP GYRO_X_CORR_L, len=2, ptr=10`（把 scratchpad 的結果寫進 CSR）。
- **支援**：✅（`sample/02_imu_gyro`）。也可以用 CMP + BR 決定要不要寫某個控制 CSR（例如溫度過高時改設定）。
- **限制**：⚠️ 影響影像的 CSR 通常要在 VBlank 安全時段寫（`event_safe`、frame timing，`sample/14_main_peri_sim` 的分析）。
- **可行做法**：計算可以先做，寫入集中在安全時段。

### S11. 錯誤處理

- **做法**：裝置不回 ACK 時，交易以 NACK 結束、設 `peri.error`、`PERI_RX_BUF` 不變（`docs/SIM.md` 第 4 節）；Peri 用 `BR.IF_ERROR`，Main 用 `PERI_ERROR`／`PERI_NO_ERROR`（Main 的 `PERI_NO_ERROR = done && !error`，Peri 的 `IF_NO_ERROR` 不看 done，ISA §4.11）。
- **支援**：✅ NACK、逾時（S4）、Peri 回報錯誤給 Main。
- **限制**：
  - ⚠️ NACK 之後 RX_BUF 保留**舊資料**，若不檢查錯誤就發佈，Main 會拿到舊值。
  - ⚠️ 沒有 bus 卡死（SDA 被拉住）時的復原指令；是否由 I2C controller 自動處理要確認。❓ 第 8 節 Q4。
- **可行做法**：每次讀取後檢查 `BR.IF_ERROR`，錯誤時走錯誤路徑（`PERI_ERROR_SET` + `PERI_DONE`），不發佈。

---

## 3. ISA 能力對照：支援／有限制／不支援

### 3.1 ✅ 支援（現在就能做）

| # | 能力 | 依據 |
|---|---|---|
| OK-1 | 7-bit I2C 位址、最多 8 個裝置 | ISA §4.9、`device_map_depth = 8` |
| OK-2 | 單 byte 寫入：8D、8A8D、16A8D（A ≤ 0x3FF） | ISA §4.7 |
| OK-3 | 單 byte 讀取（位址 0~2 bytes，A ≤ 0x3FF） | ISA §4.7 |
| OK-4 | 多 byte 讀取 1~32 bytes，位址 0~2 個完整 bytes | ISA §4.8 |
| OK-5 | 沒有暫存器位址的讀取（命令式 sensor） | ISA §4.8（addr_len = 0） |
| OK-6 | poll ready bit（遮罩內任一 bit 為 1）／忙碌 bit（IF_NOT_READY） | ISA §6、§4.11 |
| OK-7 | 硬體計時器：固定延遲、逾時 | ISA §6、`docs/TIMERS.md` |
| OK-8 | NACK／錯誤回報給 Main | ISA §4.11、`docs/SIM.md` 第 4 節 |
| OK-9 | 交給 Main：service id + 1~32 bytes | ISA §4.10 |
| OK-10 | Main 換算：位元組順序、有號數、加減乘、移位、比較、邏輯運算 | MicroISA §6 |
| OK-11 | 結果寫 CSR、依條件改設定 | `EXEC_CSR`、`WRITE_SP` |

### 3.2 ⚠️ 有限制（能做，但要注意）

| # | 限制 | 數值／依據 | 影響 | 可行做法 |
|---|---|---|---|---|
| L-1 | 裝置數 | 8（`dev_sel` 3 bits） | 超過 8 顆接不上 | I2C mux（占 1 項）或拆程式 |
| L-2 | 每次讀取長度 | 1~32 bytes，`ptr + len ≤ 32` | FIFO 大量資料要分段 | 讀最新值暫存器；分段讀＋分段發佈 |
| L-3 | service id | 1..15 | 不同資料格式最多 15 種 | 同型 sensor 共用 service，資料內帶通道編號 |
| L-4 | poll 判斷方式固定 | `(RX_BUF[0] & MASK) != 0` | 不能比對特定值或多 bit 組合 | 用 IF_NOT_READY；或把狀態交給 Main 判斷 |
| L-5 | Peri 計時器一次最長約 4.85 ms | 週期 2 bytes（規劃值）× 13.5 MHz | 量測時間長的 sensor 要展開多段等待 | 連續量測模式＋每 frame 讀；或確認計時器寬度（Q6） |
| L-6 | Peri 不能計算、不能數次數 | 沒有 MOV／ALU／scratchpad | 不能依資料決定讀取長度、迴圈次數 | 固定長度、固定次數；需要計算的交給 Main |
| L-7 | Main ALU 16-bit、無除法、無浮點數 | MicroISA §6 | 複雜補償公式、CRC、三角函數不實際 | 只做線性換算；原始值交給外部 |
| L-8 | 程式碼、描述子、常數池上限 | 程式碼各 256 bytes；XFER 單 byte／多 byte 各 32 個描述子；PUB 64；常數池 256 bytes | 多顆 sensor + 長初始化會用完 | 見第 5 節預算；只寫必要的暫存器 |
| L-9 | ResultSlot 一筆、Keep Old, Drop New | ISA 開頭對照表 | Main 太慢會掉**新**資料 | 一次發佈一組完整資料；確認 Main 的 WCET |
| L-10 | 與 EEPROM 取指令共用 I2C bus | `docs/EEPROM.md` 第 4 節；先到先用 | sensor 讀取越多，取指令越慢（反之亦然），影響 VBlank 時段內能不能做完 | v31 的開機一次載入 SRAM（`fetch.source = frontend`）；提高 I2C 時脈；降低 poll 頻率 |
| L-11 | 單 byte 讀寫的位址 ≤ 0x3FF | `xfer_addr10` | 高位址暫存器只能用多 byte 讀取讀 | 讀取改用多 byte 格式（len = 1） |
| L-12 | 命令最多 3 bytes 且前兩 bytes ≤ 0x3FF | ISA §4.7 | 長命令送不出 | 選用短命令的模式 |

### 3.3 ❌ 不支援（依 ISA v31 做不到，要 RTL 改規格）

| # | 不支援的能力 | 依據 | 受影響的元件／用法（例） | 若要支援，RTL 需要什麼 |
|---|---|---|---|---|
| NO-1 | **一次寫多個 bytes**（MultiByte WRITE） | ISA §4.8「MultiByte WRITE illegal（無 PERI_TX_BUF）」 | 16-bit 設定暫存器（INA219、ADS1115、HDC1080 等）；一次寫入多個連續暫存器 | Peri TX buffer + MultiByte WRITE 描述子 |
| NO-2 | **寫入位址 > 0x3FF 的暫存器** | `xfer_addr10` 只有 10 bits | 16-bit 位址空間大的元件（部分 ToF、影像 sensor） | 加寬位址欄位，或讓寫入也能用 inline 位址 bytes |
| NO-3 | **SPI sensor** | ISA §4.9「SPI 等其他 bus 要 feature profile」 | SPI 介面的 IMU、ADC | SPI controller + bus_type 定義 |
| NO-4 | **10-bit I2C slave 位址** | DeviceMap 只有 7-bit | 極少數元件 | DeviceMap 格式擴充 |
| NO-5 | **sensor 中斷腳（DRDY／INT）** | Peri 分支條件沒有外部腳 | 要即時反應的應用（例如動作偵測喚醒） | 外部腳的分支條件或事件來源（v31 的事件來源由 profile 定義，`event_count = 8`） |
| NO-6 | **依資料決定讀取長度** | Peri 不能計算 | FIFO 讀取 | Peri 運算能力（ISA 明定不提供） |
| NO-7 | **除法、浮點數** | ISA 開頭清單 | 複雜換算 | ISA 明定不提供 |
| NO-8 | **SMBus PEC** | 沒有相關欄位 | 少數 SMBus 元件 | I2C controller 擴充 |

---

## 4. 常見 Sensor 存取模式與代表元件

> 表中的暫存器位址與時間是常見值，**實作前一律以該元件的 datasheet 為準**。

| 模式 | 說明 | 代表元件（例） | 支援 | 要注意的地方 |
|---|---|---|---|---|
| P-A：8-bit 暫存器、連續量測 | 設定一次，之後定期讀資料暫存器 | TMP102、LM75（溫度）；MPU6050、LIS3DH、BMI160（IMU／加速度計） | ✅ | 高位元組先送，Main 要換順序；TMP102 的 12-bit 值要右移 4 |
| P-B：8-bit 暫存器、單次量測 + ready bit | 寫觸發 → poll 狀態 → 讀 | 部分氣壓、光感 sensor | ✅ / ⚠️ | 量測時間 > 4.85 ms 要展開計時器（L-5）；poll 判斷方式固定（L-4） |
| P-C：命令式（沒有暫存器） | 寫 2-byte 命令 → 等 → 直接讀 | SHT31／SHT3x（溫濕度） | ✅ / ⚠️ | 命令用 8A8D；高重複性約 15 ms；資料帶 CRC-8（L-7） |
| P-D：16-bit 設定暫存器 | 設定時一次寫 2 bytes | INA219（電流）、ADS1115（ADC）、HDC1080 | ❌ 設定 / ✅ 讀 | 寫入做不到（NO-1）；只能用上電預設值 |
| P-E：16-bit 暫存器位址空間 | 位址 2 bytes，範圍超過 0x3FF | 部分 ToF、影像 sensor | ⚠️ 讀 / ❌ 寫高位址 | 讀改用多 byte 格式（L-11）；寫高位址做不到（NO-2） |
| P-F：需要官方補償演算法 | 原始值要經過 32/64-bit 公式 | BMP280、BME280 | ⚠️ 讀 / ❌ 補償 | 晶片內只讀原始值，補償交給外部（L-7） |
| P-G：FIFO 大量讀取 | 先讀計數再讀資料 | IMU 的 FIFO 模式 | ❌ 動態長度 / ⚠️ 固定長度 | 改讀最新值暫存器（NO-6、L-2） |
| P-H：靠中斷腳通知 | DRDY／INT 腳 | 多數 IMU 的中斷功能 | ❌ | 改用 poll 或固定週期讀（NO-5） |
| P-I：SPI 介面 | — | SPI 版本的 IMU、ADC | ❌ | 改選 I2C 版本（NO-3） |
| P-J：clock stretching | sensor 拉住 SCL | HTU21D（hold 模式）、部分 SMBus 元件 | ❓ | 改用 no-hold 模式；硬體是否支援要問（Q3） |

---

## 5. 資源預算：一個程式能放多少 Sensor

以 `planning-default` profile 估算（數值會隨 RTL 的實際 profile 改變）：

| 資源 | 上限 | 每顆 sensor 大約用多少 | 說明 |
|---|---|---|---|
| DeviceMap | 8 項 | 1 項 | 硬上限 |
| Peri 程式碼 | 256 bytes | 初始化每個暫存器 2 bytes；觸發 2 bytes；poll 迴圈約 10~12 bytes；讀取 2~3 bytes；發佈＋完成 3 bytes | 4 顆 sensor、各 5 個初始化暫存器、有 poll：約 4 ×（10 + 2 + 12 + 3 + 3）≈ 120 bytes |
| XFER 單 byte描述子 | 32 個 | 每個不同的（裝置, 暫存器）1 個 | 初始化暫存器多時最先用完 |
| XFER 多 byte 描述子 | 32 個 | 每種讀取方式 1 個 | |
| PUB 描述子 | 64 個 | 每種發佈 1 個 | |
| Peri CSR 描述子 | 32 個 | poll、計時器、完成等共用 | 多數可以共用 |
| Main 程式碼 | 256 bytes | 分派約 8 bytes／service；換算每個 16-bit 值約 6~10 bytes | 換算越多越快用完 |
| 常數池 | 256 bytes | 係數、偏移 | |
| service id | 15 個 | 1 個 | |

**影響**：實務上，「4~6 顆、各讀一組資料、只做線性換算」可以放進一個程式；「8 顆都要長初始化與 poll」會先撞到 Peri 程式碼或 XFER 描述子的上限。組譯器在超過上限時會直接報錯（不會產生錯的 image），所以超出時一定會被發現。

---

## 6. 工具鏈現況：已經有的與缺少的

| 項目 | 現況 | 缺口 | 標記 |
|---|---|---|---|
| 組譯器語法 | `.devmap`、`.service`、`EXEC_XFER READ/WRITE`、`EXEC_PUB` 都有（`docs/ASM_SYNTAX.md`） | 沒有「元件」的概念：暫存器名稱、位址寬度、哪些暫存器是 16-bit 都要使用者自己寫 `.equ` | 🔧 |
| 組譯器檢查 | E206（XFER／PUB 規則）、W508（發佈未讀入的 byte）、W514／W517（服務契約與位元組序）、W515／W516（計時器、poll 流程） | 沒有依元件規格的檢查，例如「對 16-bit 設定暫存器用單 byte 寫入」「讀取長度和元件的資料長度不符」「命令 sensor 被自動拆成 16A8D」 | 🔧 |
| 模擬器裝置模型 | 介面完整：`I2cDevice`（`read`／`write`）＋ `Extensions::registerDevice`（`core/include/asmcore/sim.h:87`）。內建只有 `scripted`：`reg`（依序回傳值）、`regseq`（循環）、`block`（連續暫存器）、`default`、`nack`、`extra_cycles` | **`scripted` 會忽略所有寫入**（`core/src/sim/builtin.cpp:105`），沒有暫存器指標、沒有「寫設定後讀值改變」、沒有「下命令後過一段時間資料才備妥」、沒有資料產生器（斜坡、雜訊、從檔案讀） | 🔧 |
| 模擬器 bus 時序 | `i2ch.overhead`、`i2c.ack_delay`、`i2c.stretch`、`i2c.turnaround`（`docs/SIM_PARAMS.md`「I2C path」）、與 EEPROM 共用 bus 的仲裁 | 參數值都是規劃值，要用 FPGA 量測 | ❓ |
| 硬體設計器（`.achw`） | `[device]` 區段：位址、DeviceMap 項目、名稱、`reg`／`block`（`docs/HARDWARE.md`） | 沒有元件範本，每顆 sensor 都要手動輸入 | 🔧 |
| 積木編輯器 | Hardware 抽屜有 Devices、Services | 沒有「讀取 sensor X」這種高階積木 | 🔧 |
| 範例 | `sample/02_imu_gyro`（MPU 系列陀螺儀：poll + 6 bytes + 減 bias） | 沒有溫度、命令式（SHT31）、多顆 sensor 同時讀的範例 | 🔧 |
| 文件 | 本文件 | sensor 函式庫使用說明（做了之後補） | 🔧 |

---

## 7. 建議的工作項目（尚未實作）

> **以下都還沒做。** 依使用者規則，每一項動工前都要先列出確切的修改範圍（檔案、函式、文件），經確認後才開始。

### P1：不需要 RTL 回覆就能做

| # | 項目 | 內容 | 預計影響的位置 | 驗證方式 |
|---|---|---|---|---|
| W-1 | **sensor 函式庫** | 每顆元件一個 `.inc`：暫存器名稱（`.equ`）、建議的 `.devmap` 寫法、`.service` 定義（長度、位元組序）、datasheet 出處、該元件撞到的限制（引用第 3 節編號）。另附一份 `.achw` 片段，讓硬體設計器可以匯入 | 新資料夾（例如 `lib/sensors/`）；`docs/` 新增使用說明 | 每個 `.inc` 能被組譯；`asmhw check` 通過 |
| W-2 | **模擬器 `regmap` 裝置** | 新的內建裝置種類：暫存器檔（寫入會更新）、暫存器指標（addr_len = 0 的讀取從指標接著讀）、自動遞增、唯讀／寫 1 清除的遮罩、「寫某個命令後 N cycles 資料才備妥」、資料來源（固定值、斜坡、雜訊、從 CSV 依時間讀） | `core/src/sim/builtin.cpp`（新增 `makeRegmap`）、`Extensions::defaults()`；`docs/SIM.md` 第 4 節 | 新的單元測試；既有測試結果不變（`scripted` 不動） |
| W-3 | **範例** | 至少三個：TMP102（P-A，最簡單）、SHT31（P-C，命令 + 等待 + 帶 CRC 的 6 bytes）、多顆 sensor 同時讀（兩顆以上、不同 service id 分派） | `sample/18_*`… 與 `sample/README.md`、`check_samples.py` | `check_samples.py` 全部通過；模擬結果與手算一致 |

### P2：P1 完成後

| # | 項目 | 內容 | 預計影響的位置 |
|---|---|---|---|
| W-4 | **依元件規格的組譯器檢查** | 函式庫宣告元件特性（例如「暫存器 0x00 是 16-bit」「這是命令式元件」），組譯器據此警告：對 16-bit 暫存器單 byte 寫入、讀取長度不符、命令被拆成 16A8D | 組譯器的檢查（`core/src/dataflow.cpp` 或新檔）；`docs/ASM_SYNTAX.md` 診斷表 |
| W-5 | **積木** | 「初始化 sensor X」「讀取 sensor X → service」「換算（偏移、比例）」積木，產生 Peri 與 Main 的程式 | `core/src/blocks*.cpp`、IDE 的積木目錄；`docs/BLOCKS.md` |
| W-6 | **硬體設計器範本** | 從函式庫選元件，自動填入 `[device]` 區段 | IDE 硬體設計器；`docs/HARDWARE.md` |

### P3：要 RTL 回覆之後

| # | 項目 | 前提 |
|---|---|---|
| W-7 | 依 RTL 的 I2C controller 規格更新模擬器（repeated START、clock stretching、bus 卡死處理） | 第 8 節 Q2~Q4 |
| W-8 | 若 RTL 新增多 byte 寫入、寬位址、SPI、中斷腳：組譯器編碼、反組譯器、模擬器、文件全部跟著改（`core/src/codec.h` 是唯一定義編碼的地方，見 `docs/EXTENDING.md`） | 第 8 節 Q1、Q5 |

---

## 8. 要請 RTL／規格負責人確認的問題

| # | 問題 | 為什麼要問 | 影響 |
|---|---|---|---|
| Q1 | 是否會支援**多 byte 寫入**（Peri TX buffer）與**寬於 10 bits 的寫入位址**？ | ISA v31 明定不支援（NO-1、NO-2） | 16-bit 設定暫存器的元件能不能用 |
| Q2 | 讀取時，位址與資料之間是 **repeated START** 還是 **STOP + START**？ | ISA §4.7「READ framing 需要 controller profile contract」 | 部分元件只接受 repeated START |
| Q3 | I2C controller 是否支援 **clock stretching**？最長等多久？ | 模擬器有 `i2c.stretch` 參數，但硬體行為未知 | hold 模式元件、SMBus 元件 |
| Q4 | **NACK、仲裁失敗、bus 卡死**時硬體怎麼處理？是否會自動送 9 個 clock 解鎖？ | ISA 只定義 `peri_error` | 錯誤恢復的程式寫法 |
| Q5 | 是否會提供 **sensor 中斷腳**作為 Peri 的分支條件或事件來源？ | Peri 分支條件沒有外部腳（NO-5） | 能否不 poll |
| Q6 | Peri 計時器週期暫存器的**實際寬度**、是否有**可調的預除器**？ | 目前 2 bytes 是規劃值，最長約 4.85 ms（L-5） | 長量測時間的元件 |
| Q7 | I2C 的**時脈**（100 kHz／400 kHz／1 MHz）與 EEPROM 共用 bus 時的實際仲裁方式？ | 影響 L-10 的時間預算 | 一個 frame 內能讀幾顆 sensor |
| Q8 | `planning-default` 的描述表深度（XFER 32 個等）是否就是 RTL 的實際值？ | 第 5 節的預算依據 | 能放幾顆 sensor |

---

## 9. 要請使用者決定的事項

| # | 決定 | 選項 |
|---|---|---|
| D1 | 第一批要支援哪幾顆 sensor？ | 型號決定會不會撞到 NO-1／NO-2；建議先做 TMP102、MPU6050、SHT31（涵蓋 P-A、P-C 與既有範例） |
| D2 | 函式庫放在哪裡、檔名規則？ | 例如 `lib/sensors/<型號>.inc`；或放在 `sample/common/` |
| D3 | 模擬器的資料來源要支援哪些？ | 固定值、斜坡、雜訊、從 CSV 依時間讀（W-2） |
| D4 | P1 的順序 | 建議 W-2（模擬模型）→ W-1（函式庫）→ W-3（範例），因為範例要靠模型才能驗證 |
| D5 | 第 8 節的問題由誰、何時詢問 RTL？ | — |

---

## 10. 參考

| 文件／程式 | 內容 |
|---|---|
| `docs/MicroISA_v31_assembly_compiler_handoff.md` §4.7~4.11、§6 | XFER／DeviceMap／PUB／Peri BR 的位元欄位與規則、poll 與計時器 |
| `docs/ASM_SYNTAX.md` | `.devmap`、`.service`、`EXEC_XFER`、`EXEC_PUB` 語法；診斷代碼 E206、W508、W514~W517 |
| `docs/SIM.md` 第 4 節 | 模擬器的 I2C 裝置（`scripted`） |
| `docs/SIM_PARAMS.md`「I2C path」 | bus 時序參數 |
| `docs/TIMERS.md` | 兩顆計時器的定義、時脈 13.5 MHz |
| `docs/EEPROM.md` 第 4 節 | EEPROM 與 Peri 共用 I2C bus |
| `docs/HARDWARE.md` | `.achw` 的 `[device]` 區段 |
| `profiles/default.profile` | 描述表深度、程式碼上限、DeviceMap 項目數 |
| `core/include/asmcore/sim.h:87` | `I2cDevice` 介面、`Extensions::registerDevice` |
| `core/src/sim/builtin.cpp` | `scripted` 裝置（寫入被忽略：第 105 行） |
| `sample/02_imu_gyro` | 現有的 sensor 讀取範例 |
