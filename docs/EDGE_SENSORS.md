# 讀取市售 I2C Sensor（Edge 端 Sensor）：可行性評估與實作方法

建立日期：2026-12-07（同日新增第 10 節；10.11～10.12 轉送硬體與陀螺儀實例；2026-12-08 新增虛擬 I2C 模組 10.2.1、D7 設定頁放硬體設計器 10.3.1、D9 連線失敗彈出視窗 10.6.1、ISA Top 裝置卡片 10.13）・ 狀態：**評估文件，程式尚未修改** ・ 依據：MicroISA v31（`docs/MicroISA_v31_assembly_compiler_handoff.md`，以下寫成「ISA §n」）、`profiles/default.profile`（`planning-default`）、本專案現有的組譯器／模擬器原始碼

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
- [10. 裝置資料來源與即時轉送（交易轉送，W-9）](#10-裝置資料來源與即時轉送交易轉送w-9)
- [11. 參考](#11-參考)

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
| 工具端要補什麼？ | sensor 函式庫（`.inc`／`.achw`）、能模擬「寫入會改變狀態」的裝置模型（**虛擬 I2C 模組**，10.2.1）、依元件規格的組譯器檢查、積木、範例與文件（第 7 節） |
| 現在可以先做的 | 第 7 節的 P1（函式庫、虛擬 I2C 模組、範例），都不需要 RTL 回覆 |
| 能不能用真實 sensor 測試？ | 能：第 10 節「即時轉送」——Peri 的 `EXEC_XFER` 交給轉送板在真實 I2C bus 上執行。轉送板可以是 USB to TTL（COM port）+ MCU，或 CH347／CH341 這類 USB 轉 I2C 晶片（10.11）。使用者 2026-12-07 決定採用，可同時設定多組裝置，尚未實作 |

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
| 模擬器裝置模型 | 介面完整：`I2cDevice`（`read`／`write`）＋ `Extensions::registerDevice`（`core/include/asmcore/sim.h:87`）。內建只有 `scripted`：`reg`（依序回傳值）、`regseq`（循環）、`block`（連續暫存器）、`default`、`nack`、`extra_cycles` | **`scripted` 會忽略所有寫入**（`core/src/sim/builtin.cpp:105`），沒有暫存器指標、沒有「寫設定後讀值改變」、沒有「下命令後過一段時間資料才備妥」、沒有資料產生器（斜坡、雜訊、亂數、從檔案讀）；這些由「虛擬 I2C 模組」補上（10.2.1、W-2）；沒有「從真實 sensor 取資料」的來源（第 10 節） | 🔧 |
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
| W-2 | **虛擬 I2C 模組**（原名 `regmap` 裝置；2026-12-08 使用者命名，U-6） | 新的內建裝置種類（10.2.1）：暫存器檔（寫入會更新）、暫存器指標（addr_len = 0 的讀取從指標接著讀）、自動遞增、唯讀／寫 1 清除的遮罩、寫入效果、「寫某個命令後 N cycles 資料才備妥」、資料產生器（固定值、斜坡、正弦、雜訊、**亂數**、從 CSV 依時間讀）、錯誤注入、元件範本 | `core/src/sim/builtin.cpp`（新增 `makeRegmap`）、`Extensions::defaults()`；`docs/SIM.md` 第 4 節 | 新的單元測試；既有測試結果不變（`scripted` 不動） |
| W-3 | **範例** | 至少三個：TMP102（P-A，最簡單）、SHT31（P-C，命令 + 等待 + 帶 CRC 的 6 bytes）、多顆 sensor 同時讀（兩顆以上、不同 service id 分派） | `sample/18_*`… 與 `sample/README.md`、`check_samples.py` | `check_samples.py` 全部通過；模擬結果與手算一致 |

### P2：P1 完成後

| # | 項目 | 內容 | 預計影響的位置 |
|---|---|---|---|
| W-4 | **依元件規格的組譯器檢查** | 函式庫宣告元件特性（例如「暫存器 0x00 是 16-bit」「這是命令式元件」），組譯器據此警告：對 16-bit 暫存器單 byte 寫入、讀取長度不符、命令被拆成 16A8D | 組譯器的檢查（`core/src/dataflow.cpp` 或新檔）；`docs/ASM_SYNTAX.md` 診斷表 |
| W-5 | **積木** | 「初始化 sensor X」「讀取 sensor X → service」「換算（偏移、比例）」積木，產生 Peri 與 Main 的程式 | `core/src/blocks*.cpp`、IDE 的積木目錄；`docs/BLOCKS.md` |
| W-6 | **硬體設計器範本** | 從函式庫選元件，自動填入 `[device]` 區段 | IDE 硬體設計器；`docs/HARDWARE.md` |
| W-9 | **裝置資料來源與即時轉送**（第 10 節，2026-12-07 使用者決定採用） | 每個裝置選簡易模型／虛擬 I2C 模組／重播／即時轉送（COM port 或 CH347／CH341）；多條連線、多組裝置；錄製與重播。不需要 RTL；細項 W-9a～W-9g 與順序見 10.10 | core（重播裝置）、`.achw`、IDE（Qt serialport、CH34x DLL）、範例韌體 |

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
| D3 | 模擬器的資料來源要支援哪些？ | **已決定（2026-12-08，U-6）**：虛擬 I2C 模組的產生器 = 固定值、斜坡、正弦、雜訊、亂數、從 CSV 依時間讀（10.2.1） |
| D4 | P1 的順序 | 建議 W-2（虛擬 I2C 模組）→ W-1（函式庫）→ W-3（範例），因為範例要靠模型才能驗證 |
| D5 | 第 8 節的問題由誰、何時詢問 RTL？ | — |
| D6~D9 | 即時轉送的硬體、設定頁位置、協定、失敗行為 | **D6 已決定：第一版用 CH341**（2026-12-07，U-5）；**D7 已決定：設定頁放硬體設計器**（2026-12-08，U-7）；**D9 已決定：連線失敗時彈出視窗，由使用者決定是否改用虛擬 I2C 模組**（2026-12-08，U-8）；**D8 延後：等做 MCU 轉送板時再決定**（2026-12-08，U-9）；D10、D11 見 10.14（硬體選項的分析見 10.11） |

---

## 10. 裝置資料來源與即時轉送（交易轉送，W-9）

新增日期：2026-12-07 ・ 狀態：**設計方向已由使用者決定，程式尚未修改**

使用者 2026-12-07 的決定：

| # | 決定 |
|---|---|
| U-1 | 「讀取 sensor X」積木的設定裡要能設定 I2C edge 裝置，並有**自動偵測**按鈕，列出 PC 上的 serial COM port |
| U-2 | 採用 **B 交易轉送**：Peri 每執行一次 `EXEC_XFER`，模擬器把這筆交易經 COM port 交給轉送板，在**真實的 I2C bus** 上對真實的 sensor 執行，再把結果傳回給 Peri |
| U-3 | COM port 的設定放在「**裝置資料來源**」，不放在積木本身；積木的設定視窗保留偵測按鈕當作捷徑 |
| U-4 | 裝置資料來源要能**同時設定多組** edge 裝置 |
| U-5 | D6：第一版轉送硬體用 **CH341**（使用者手邊有 CH341 模組）。CH347、USB to TTL + MCU 等其他連線類型之後再加 |
| U-6 | 2026-12-08：新增資料來源「**虛擬 I2C 模組**」（完全模擬的假資料）。資料來源分成**四種**（選項 a：現有 `scripted` 保留為「簡易模型」，不被取代）；資料產生器固定值、斜坡、正弦、雜訊、CSV 之外，**再加亂數隨機輸出** |
| U-7 | 2026-12-08：D7「裝置資料來源」設定頁放在**硬體設計器**（10.3.1）；積木只放捷徑 |
| U-8 | 2026-12-08：D9 連線失敗時，預設**彈出視窗通知**，**是否改用虛擬 I2C 模組由使用者決定**，不自動切換（10.6.1） |
| U-9 | 2026-12-08：D8（轉送協定格式）**延後到做 MCU 轉送板時再決定**；第一版 CH341 走廠商 DLL，用不到自訂協定 |
| U-10 | 2026-12-08：ISA Top 架構圖要顯示**已掛載**的裝置狀態：只顯示 ② 虛擬 I2C 模組與 ④ 實體硬體（即時轉送）；① 簡易模型、③ 重播**不顯示**；沒有掛載時不顯示（10.13） |
| U-11 | 2026-12-08：裝置卡片要**增加數值資料的顯示**（10.13.3；顯示哪一種數值待 D10） |

### 10.1 目的與定位

- **目的**：在晶片出來之前，用真實的 sensor 驗證 Peri 的讀取程式（初始化、命令、poll、讀取長度）與 Main 的換算程式（位元組順序、有號數、比例）。
- **Peri 的組合語言不用改**：模擬器仍然逐條執行 Peri 程式，只有「裝置怎麼回答」換成真實元件。所以驗證的就是將來在晶片上跑的同一份程式。
- **不是**用來驗證晶片的 I2C controller：轉送板的 I2C 行為（時脈、repeated START、clock stretching）和晶片不同（10.9 R-5）。

### 10.2 四種資料來源（U-6）

每個 I2C 裝置（DeviceMap 的每一項）各自選一種資料來源：

| 來源 | 說明 | 可重現 | 在哪裡能用 | 對應工作項目 |
|---|---|---|---|---|
| ① 簡易模型 | 現有的 `scripted`：依序回傳設定好的值，寫入一律忽略。舊專案與範例照舊使用 | ✅ | IDE、命令列 `asmsim` | 現有 |
| ② 虛擬 I2C 模組 | **完全模擬的假資料**，但行為像一顆真的 sensor：暫存器表、寫入效果、量測時間、資料產生器（含亂數）、錯誤注入、元件範本（10.2.1） | ✅（亂數用固定種子） | IDE、命令列 | W-2 |
| ③ 重播 | 讀「錄製檔」或 CSV，依交易順序回答 | ✅ | IDE、命令列 | W-9a |
| ④ 即時轉送 | 交給轉送板（第一版 CH341），在真實 bus 上執行；**同時錄成 ③** | ❌（每次不同） | 只有 IDE | W-9 |

- ② 和 ④ 對 Peri 來說回答交易的方式一樣，只是資料來源不同。所以同一份 Peri／Main 程式可以**先用虛擬 I2C 模組開發，再切到 CH341 接真的 sensor**，程式不用改。
- 沒有硬體、或要做自動測試時，用 ①～③；要驗證真實元件時用 ④。

#### 10.2.1 虛擬 I2C 模組（U-6，W-2）

新增日期：2026-12-08 ・ 狀態：**設計方向已由使用者決定，程式尚未修改**

**和簡易模型（`scripted`）的差別：**

| 能力 | ① 簡易模型 `scripted` | ② 虛擬 I2C 模組 |
|---|---|---|
| 回傳固定值、依序回傳 | ✅ | ✅ |
| 寫入有效果（例如寫 0x6B = 0 喚醒；寫設定後讀值改變） | ❌ 寫入一律忽略（`core/src/sim/builtin.cpp:105`） | ✅ 暫存器表，寫進去讀得回來；可定義寫入效果 |
| 暫存器指標（寫位址後連續讀、自動遞增） | 只有 `block` | ✅ 像真的晶片 |
| 唯讀、寫 1 清除等遮罩 | ❌ | ✅ |
| 量測時間（下命令後過 N cycle，ready bit 才變 1、資料才更新） | ❌ | ✅ |
| 資料產生器 | ❌ | ✅ 見下表 |
| 錯誤注入 | 只有 `nack` | ✅ NACK、數值卡住、突然跳值、偶發錯誤 |
| 元件範本 | ❌ 要手動填暫存器 | ✅ 選「虛擬 MPU6050」就自帶 WHO_AM_I、暫存器位址、資料格式（範本清單跟 D1 一起決定） |
| 可重現 | ✅ | ✅ |
| 命令列 `asmsim` | ✅ | ✅ |

**資料產生器**（每個資料欄位各選一種；可以疊加，例如「正弦 + 雜訊」）：

| 產生器 | 參數 | 輸出 | 用途 |
|---|---|---|---|
| 固定值 | 值 | 永遠同一個值 | 驗證換算公式 |
| 斜坡 | 起點、終點、時間（cycle）、到終點後停住／重來 | 線性變化 | 溫度慢慢上升、門檻判斷 |
| 正弦 | 中心值、振幅、週期（cycle）、相位 | 週期變化 | 陀螺儀擺動、加速度震動 |
| 雜訊 | 幅度（±N）、分布（均勻／常態）、種子 | 加在其他產生器上的小擾動 | 濾波、平均的程式 |
| **亂數**（U-6 新增） | 最小值、最大值、更新時機（每次讀取／每 N cycle／每次量測）、種子 | 在範圍內**完全隨機**的數值，不依附其他產生器 | 壓力測試、邊界值、確認程式不會因任意值出錯 |
| 從 CSV 讀 | 檔案、時間欄、數值欄、插值方式 | 依模擬時間取值 | 用真實紀錄的曲線 |

- 雜訊和亂數的差別：**雜訊**是加在基準值上的小擾動；**亂數**本身就是輸出值，在 [最小值, 最大值] 內任意跳動。
- **種子**：預設固定值，所以每次模擬結果一樣（倒轉、回歸測試、`check_samples.py` 不受影響）。可以設為「每次不同」，但那次執行就無法重現，畫面要標示。
- 產生器的時間用**模擬 cycle**，不用 PC 時間，所以不受模擬速度影響。
- 產生器輸出的是「物理量的原始值」（例如 16-bit 有號整數），模組依範本的資料格式（位元組序、位元數、有號數）放進暫存器。超出格式範圍的值要截斷並警告。

**支援／限制／影響／可行做法：**

| # | 項目 | 狀況 | 影響 | 可行做法 |
|---|---|---|---|---|
| V-1 | 和真實元件的差異 | ⚠️ | 行為只和範本一樣準；範本沒做到的暫存器或時序，結果和真的 sensor 不同 | 範本依 datasheet 建立並註明涵蓋範圍；最後仍要用 ④ 即時轉送驗證 |
| V-2 | 元件範本 | ⚠️ | 每種 sensor 都要寫一份範本 | 先做機制與通用範本（純暫存器表），型號範本跟 D1 一起決定 |
| V-3 | 寫入效果的描述能力 | ⚠️ | 很複雜的元件行為（例如 BMI270 的設定檔載入、內部狀態機）難以描述 | 只模擬程式會用到的部分；其餘當一般暫存器 |
| V-4 | 亂數與可重現 | ✅ | 不設種子時每次結果不同 | 預設固定種子；種子記在設定裡 |
| V-5 | 與錄製 | ✅ | — | ② 的交易也可以錄成 ③，用來比對修改程式前後的行為 |
| V-6 | 核心不碰平台 API | ✅ | — | 純 C++，放在 core（`builtin.cpp` 或新檔），經 `Extensions` 註冊；IDE 與命令列都能用 |
| V-7 | 舊專案相容 | ✅ | — | `scripted` 不改（U-6 選項 a），既有範例與測試結果不變 |

**設定存放**：和其他來源一樣放在「裝置資料來源」（10.3）；模組的範本、產生器與種子存在專案，命令列從同一份設定讀取。

### 10.3 多組裝置的設定方式（U-4）

設定分成兩層，**連線**和**裝置**分開：

**第一層：連線清單（轉送板）**——一個轉送板 = 一條連線，可以有多條。轉送板可以是 COM port 型（USB to TTL／USB CDC + MCU 或 SC18IM70x），也可以是 CH347／CH341 這類 USB 轉 I2C 晶片（10.11），所以每條連線要記錄「連線類型」。

| 欄位 | 說明 | 存在哪裡 |
|---|---|---|
| 連線名稱 | 邏輯名稱，例如 `bench_a` | 專案（硬體描述 `.achw`） |
| 連線類型 | `serial`（COM port + 10.5 協定，MCU 韌體）、`sc18im`（COM port + SC18IM70x 命令）、`ch347`、`ch341`（廠商 DLL）；決定 PC 端用哪一個「連線驅動」（10.11.3） | 專案 |
| 連接埠 | `serial`／`sc18im`：COM port，例如 `COM5`、`/dev/ttyACM0`；`ch347`／`ch341`：裝置 index 或序號 | **本機使用者設定**（換電腦編號不同，不寫進專案） |
| 鮑率、I2C 速度等參數 | 依連線類型：COM port 型的鮑率；CH341 可選 20／100／400／750 kHz，CH347 目前參考程式用 100／400 kHz | 本機使用者設定 |
| 轉送板資訊 | 交握時回報的韌體版本、bus 數、單次最大長度 | 執行時取得，不儲存 |

**第二層：裝置 → 資料來源**——DeviceMap 的每一項各一列，最多 8 列（`device_map_depth = 8`）。

| 欄位 | 說明 | 存在哪裡 |
|---|---|---|
| 裝置 | DeviceMap 項目與名稱（例如 `1 DEV_TMP102`） | 專案 |
| 來源種類 | 簡易模型／虛擬 I2C 模組／重播／即時轉送 | 專案 |
| 模型、虛擬模組或重播檔 | 來源 ①～③ 的設定（虛擬模組：範本、產生器、種子） | 專案 |
| 連線 | 來源 ④ 走哪一條連線（第一層的名稱） | 專案 |
| 實體位址 | 真實 bus 上的 7-bit 位址；**預設等於 `.devmap` 的位址**，必要時可以不同（例如板上的 ADDR 腳接法不同） | 專案 |
| 錄製 | 是否錄製、錄到哪個檔案 | 專案（路徑）＋本機（是否啟用） |

**多組裝置的規則：**

| # | 規則 | 原因 |
|---|---|---|
| M-1 | 每個裝置**各自**選來源，可以混用（例如 IMU 用即時轉送，溫度用虛擬 I2C 模組） | 只有部分 sensor 有實體板子時也能測 |
| M-2 | **多個裝置可以共用同一條連線**（同一塊轉送板的 I2C bus 上接多顆 sensor） | 和實際的板子一樣：一條 bus 接多顆 |
| M-3 | 也可以有**多條連線**（多塊轉送板），每個裝置指定其中一條 | sensor 分散在不同板子、或位址衝突時分開 |
| M-4 | **同一條連線上的實體位址不可重複**；設定時檢查並報錯 | 真實 bus 上兩顆同位址會互相干擾 |
| M-5 | 同一條連線的交易**依模擬器發出的順序逐筆執行**；不同連線之間也依模擬的順序，不同時送出 | 模擬器只有一條 I2C bus（與 EEPROM 共用，`docs/EEPROM.md` 第 4 節），交易本來就有先後 |
| M-6 | 開始模擬時逐條連線交握；某條連線失敗（交握失敗、逾時、模擬中途斷線）時，**暫停模擬並彈出視窗通知**，由使用者決定是否讓用這條連線的裝置**改用虛擬 I2C 模組**，不自動切換（U-8，10.6.1）。改用後在畫面與 log 清楚標示 | 換電腦或轉送板沒接上時程式仍能跑，但使用者一定知道資料不是真的 |
| M-7 | 錄製檔**一次模擬一個檔案**，裡面依時間順序記錄所有裝置的交易，每筆標示裝置 | 多顆 sensor 的先後關係也要能重現 |

**畫面示意（硬體設計器中的「裝置資料來源」頁，U-7）：**

```text
┌ 連線（轉送板） ───────────────────────────────────────────────┐
│ 名稱      類型     連接埠   狀態                   [偵測] [新增] │
│ bench_a   serial   COM5     已連線 fw 1.0, bus 1                 │
│ bench_b   ch347    #0       已連線 400 kHz                       │
│ bench_c   ch341    #1       已連線 ⚠ 無法偵測 NACK               │
└───────────────────────────────────────────────────────────────┘
┌ 裝置 → 資料來源 ──────────────────────────────────────────────┐
│ 裝置            來源        連線/檔案       實體位址  錄製      │
│ 0 DEV_IMU       即時轉送    bench_a         0x68      ☑        │
│ 1 DEV_TMP102    即時轉送    bench_a         0x48      ☑        │
│ 2 DEV_SHT31     虛擬模組    範本 SHT31：溫度斜坡 20→30、濕度亂數 40～60 │
│ 3 DEV_PRESS     重播        run_1207.rec    —         —        │
└───────────────────────────────────────────────────────────────┘
「讀取 sensor X」積木的設定：選裝置（下拉），旁邊的 [偵測] 開啟上面這一頁並跳到該裝置
```

#### 10.3.1 設定頁放在硬體設計器（D7，U-7）

決定日期：2026-12-08 ・ 狀態：**已決定，程式尚未修改**

**位置**：IDE 現有的硬體設計器（File → Hardware → Open Hardware Designer，`docs/HARDWARE.md`）的元件樹新增一個節點「**裝置資料來源**」，打開後就是上面的兩個表（連線清單、裝置 → 資料來源）。

```text
硬體設計器（頁籤）
├ 板子
├ 常數
├ CSR 暫存器
├ I2C 裝置          ← 已有：名稱、7-bit 位址、DeviceMap 項目、暫存器內容
├ 服務
├ 模擬器環境
├ 裝置資料來源      ← 新增（U-7）
│   ├ 連線清單
│   └ 裝置 → 資料來源（含虛擬 I2C 模組的範本、產生器、種子）
└ Target profile
```

| # | 規則 | 原因 |
|---|---|---|
| H-a | 「裝置 → 資料來源」的每一列**直接引用**「I2C 裝置」節點定義的裝置；新增或刪除裝置時，資料來源表自動跟著增減 | 名稱與位址只定義一次，不會不一致 |
| H-b | 設定存進 `.achw` 的**獨立區段**（區段名稱實作時決定），只影響模擬，**不寫進產生的組譯器定義檔**（`*.gen.inc`）；連接埠（CH341 index、COM port）與「是否錄製」等本機值存本機使用者設定（10.3） | 「板子的事實」和「怎麼模擬」分開；換資料來源不會改變組譯結果 |
| H-c | 沿用設計器的**即時驗證**：M-4 位址重複、連線不存在、虛擬模組參數超出範圍、重播檔找不到等，列在問題清單，雙擊跳到該列 | 不用另做一套檢查 |
| H-d | 沿用「**不用存檔就生效**」：修改立即成為工作區的未存檔緩衝區，下一次模擬就用新設定；存檔才寫入磁碟 | 和設計器其他元件行為一致 |
| H-e | 命令列 `asmhw check` 檢查同樣的規則；`asmsim` 從同一份 `.achw` 讀取資料來源（④ 即時轉送除外，見 R-7） | IDE 與命令列結果一致 |
| H-f | 「讀取 sensor X」積木只放捷徑：[偵測] 開啟硬體設計器並跳到該裝置的資料來源列；積木本身不存任何連線設定（U-3） | 設定只有一個地方 |
| H-g | 專案沒有 `.achw` 時，提示先建立硬體描述（File → Hardware → New Hardware Description… 或 Adopt Existing Definitions…） | 資料來源要依附在裝置定義上 |

**影響**：

- `.achw` 格式多一個區段：`docs/HARDWARE.md` 要補說明；舊的 `.achw` 沒有這個區段時，所有裝置預設用 ① 簡易模型（現有的 `[device]` 內容），行為不變。
- 硬體設計器（`AssemblyCoreIDE/ui/hardware_designer.*`）多一個節點與表單；模擬器開始執行時從工作區取得資料來源設定。
- 對應工作項目：W-9b（設定格式與檢查）、W-9e（設定畫面與偵測）。

### 10.4 自動偵測流程（U-1）

| 步驟 | 動作 | 做法 | 失敗時 |
|---|---|---|---|
| 1 | 列出 COM port 與 USB 轉 I2C 轉接器 | COM port：IDE 層用 Qt `QSerialPortInfo::availablePorts()`（需新增 Qt `serialport` 模組，Windows／Linux／macOS 都支援；可讀到 VID/PID，但看不出 USB to TTL 後面接的是什麼）。CH347／CH341：用各自的 DLL 列舉（10.11.2） | 沒有 port 或轉接器：提示檢查 USB 與驅動程式 |
| 2 | 辨識哪些是轉送板 | `serial`：對每個 port 送交握命令（10.5 的 `?`），在逾時內回覆正確識別字串的才算；`sc18im`：讀晶片內部暫存器辨識；`ch347`／`ch341`：列舉時就知道類型，不用交握 | 不回應：列為「未知裝置」，不使用 |
| 3 | 掃描轉送板上的 I2C 位址 | 送掃描命令（10.5 的 `S`）或用轉接器 API，列出 ACK 的 7-bit 位址。**CH341 不回報 NACK**，不能用 ACK 掃描，要改用讀內容判斷，並提示結果可能不準（R-13） | 沒有任何 ACK：提示檢查 sensor 接線與電源 |
| 4 | 建議對應 | 用掃描到的位址比對專案的 `.devmap`（與函式庫的元件預設位址），預先填好「裝置 → 連線」 | 對不上：保留空白，由使用者選 |
| 5 | 使用者確認 | 使用者確認或修改後儲存（COM port 存本機設定） | — |

**注意**：交握會送資料到每個 COM port。若 PC 上接著其他 serial 設備（例如其他儀器），可能收到看不懂的資料。偵測時只送一個很短、不會造成副作用的查詢命令，並提供「只偵測選定的 port」選項。

### 10.5 轉送協定（草案，待定）

> 以下是**草案**，實作前要再確認；目的是讓 PC 端與轉送板韌體有共同的規格。用文字行格式，方便用 serial 終端機除錯。

| 命令（PC → 轉送板） | 回覆（轉送板 → PC） | 用途 |
|---|---|---|
| `?` | `ACI2C <協定版本> <韌體版本> <bus 數> <單次最大 bytes>` | 交握、辨識 |
| `S <bus>` | `OK <位址> <位址> ...` | 掃描 ACK 的 7-bit 位址 |
| `R <bus> <addr7> <alen> <A...> <len>` | `OK <data...>`／`NACK`／`ERR <code>` | 讀取：送 alen 個位址 bytes，再讀 len bytes |
| `W <bus> <addr7> <alen> <A...> <D>` | `OK`／`NACK`／`ERR <code>` | 單 byte 寫入（8D、8A8D、16A8D） |

- 數值一律十六進位；每行以換行結束。
- **只提供 ISA 允許的交易**：沒有多 byte 寫入命令（NO-1），寫入的資料只有 1 byte。模擬器只會把 Peri 合法的 `EXEC_XFER` 轉送出去，所以轉送板永遠不會收到晶片做不到的交易。
- 讀取時位址與資料之間用 repeated START 還是 STOP，由轉送板決定，**和晶片不一定相同**（第 8 節 Q2）。
- 轉送板韌體：建議先提供 Arduino 類（USB CDC serial）的範例韌體與說明。
- **本協定只用於連線類型 `serial`**（我們自己寫韌體的 MCU）。`sc18im` 使用 SC18IM70x 晶片規定的命令，`ch347`／`ch341` 呼叫廠商 DLL 的 `StreamI2C`；三者由 PC 端各自的連線驅動轉成同一個介面（10.11.3）。

### 10.6 一筆交易的流程

```text
Peri 執行 EXEC_XFER READ dev=DEV_TMP102, addr=0x00, addrlen=1, ptr=0
  1. 模擬器照原本的規則計算這條指令的時間（bus 時序參數、與 EEPROM 共用 bus 的仲裁）——不受 USB 延遲影響
  2. 查 DEV_TMP102 的資料來源 = 即時轉送，連線 bench_a，實體位址 0x48
  3. 送出 "R 0 48 1 00 1"，等待回覆（逾時：見 10.8）
     （連線類型 ch347／ch341 時改呼叫 StreamI2C(寫 90 00, 讀 1)；CH341 不會回 NACK，見 R-13）
  4. 回覆 "OK 1A" → PERI_RX_BUF[0] = 0x1A；回覆 "NACK" → 照現有規則：交易以 NACK 結束、設 peri.error、RX_BUF 不變
  5. 錄製：寫一筆 {模擬 cycle, 裝置, 命令, 回覆, PC 時間}
```

- **模擬時間不受 USB 影響**：指令花多少 cycle 仍由模擬器的時序模型決定；等待 USB 回覆時模擬器暫停，畫面上的時間不前進。
- 寫入（`W`）也真的寫到 sensor，所以初始化、量測命令的效果是真的。

#### 10.6.1 連線失敗時的處理（D9，U-8）

決定日期：2026-12-08 ・ 狀態：**已決定，程式尚未修改**

**什麼算連線失敗**：開始模擬時交握失敗或找不到轉接器（例如 CH341 沒插上、index 不存在）；模擬中途交易逾時（10.8，預設 100 ms）或 USB 傳輸錯誤（CH341 的 `StreamI2C` 回 FALSE）。I2C 的 NACK **不算**連線失敗，照 10.6 第 4 步的 NACK 規則處理（CH341 本來就不回報 NACK，R-13）。

**流程**：

```text
連線 bench_a 失敗
  1. 模擬暫停在出錯的那條 EXEC_XFER 之前（這筆交易還沒有結果，不寫入 RX_BUF）
  2. 彈出視窗：
     ┌ 連線失敗 ───────────────────────────────────────────────┐
     │ 連線 bench_a（ch341 #0）：找不到轉接器／逾時／USB 錯誤    │
     │ 受影響的裝置：DEV_IMU (0x68)、DEV_TMP102 (0x48)         │
     │                                                         │
     │ 要讓這些裝置改用虛擬 I2C 模組繼續模擬嗎？                │
     │                     [改用虛擬 I2C 模組]  [停止模擬]       │
     └─────────────────────────────────────────────────────────┘
  3a. 改用虛擬 I2C 模組：受影響的裝置在這次模擬中改用 ② 回答，從暫停的那筆交易接著執行；
      裝置資料來源表、模擬畫面與 log 標示「⚠ 已改用虛擬 I2C 模組（bench_a 連線失敗）」
  3b. 停止模擬：結束這次模擬，錄製檔保留到失敗前的最後一筆
```

| # | 規則 |
|---|---|
| F-1 | **不自動切換**：一定先彈出視窗，由使用者決定（U-8） |
| F-2 | 一次失敗只問一次：同一條連線的所有受影響裝置一起列出、一起切換；不同連線各自詢問 |
| F-3 | 切換只在**這次模擬**有效，不改寫專案設定；下一次模擬仍先嘗試即時轉送 |
| F-4 | 裝置沒有設定虛擬 I2C 模組時：改用該裝置的通用虛擬模組（只有暫存器表，讀到 0x00 或 `[device]` 的預設值），視窗中註明「此裝置沒有虛擬模組設定」 |
| F-5 | 切換後的資料也照常錄製，錄製檔每筆標示資料來自 ② 還是 ④，重播時能分辨 |
| F-6 | 命令列 `asmsim` 不做即時轉送（R-7），所以不會出現這個視窗 |
| F-7 | 模擬中途失敗時，已經寫到真實 sensor 的設定不會搬到虛擬模組；虛擬模組從自己的初始狀態開始，視窗與 log 註明這點 |

### 10.7 錄製與重播

| 項目 | 說明 |
|---|---|
| 為什麼一定要錄 | 即時轉送每次結果不同；模擬器的**倒轉**（rewind）、回歸測試、`check_samples.py` 都依賴可重現 |
| 錄什麼 | 每筆交易：模擬 cycle、裝置、讀／寫、位址、長度或資料、回覆（含 NACK）、PC 時間 |
| 怎麼重播 | 來源 ③ 依交易順序回答。重播時程式送出的交易若和錄製時不同（例如改了程式），依設定：報錯停止，或改用虛擬 I2C 模組／簡易模型回答並警告 |
| 倒轉 | 即時轉送中倒轉後再往前跑：**改用錄製的資料**回答已經發生過的交易，不再對真實 sensor 重送（避免重複寫入） |
| 命令列 | `asmsim` 不連 COM port，只支援重播（適合自動測試） |

### 10.8 時間與速度

| 問題 | 說明 | 做法 |
|---|---|---|
| 模擬比晶片慢很多 | 預設 `sim.speed = 1000`（每秒 1000 個 ISA cycle），晶片是 27 MHz，**慢 27,000 倍**；一個 frame（450,000 cycles）在畫面上約 7.5 分鐘 | 即時轉送不假裝時間一致：每筆交易拿到的是 sensor「當下」的值。要看時間關係請用重播 |
| 每筆交易要等 USB | 約 1～數 ms（依轉送板） | 全速執行（`sim.speed = 0`）時，速度上限由 USB 決定 |
| poll 迴圈很慢 | 模擬中 poll 可能轉幾百次，每次一筆 USB 來回 | 程式在 poll 之間加計時器等待（第 2 節 S4）；計時器等待不需要 USB |
| 逾時 | 轉送板沒回應 | 預設 100 ms 逾時（可調）；逾時視為該連線斷線（10.9 R-4） |

### 10.9 支援／限制／影響／可行做法

| # | 項目 | 狀況 | 影響 | 可行做法 |
|---|---|---|---|---|
| R-1 | 多組 edge 裝置 | ✅（10.3） | 最多 8 個（DeviceMap 上限） | 超過 8 個本來就無法在晶片上使用 |
| R-2 | 混用來源 | ✅ M-1 | — | — |
| R-3 | 結果不可重現 | ⚠️ | 倒轉、回歸測試 | 錄製＋重播（10.7） |
| R-4 | 轉送板斷線、拔掉 | ⚠️ | 模擬中途資料中斷 | 暫停模擬並彈出視窗，由使用者決定改用虛擬 I2C 模組或停止模擬（U-8，10.6.1） |
| R-5 | 轉送板的 I2C 行為和晶片不同 | ⚠️ | 「轉送板上能跑」≠「晶片上能跑」（repeated START、clock stretching、時脈） | 文件與畫面註明；晶片行為仍以第 8 節 Q2～Q4 為準 |
| R-6 | 很多 USB 轉 I2C 板不是 COM port | ⚠️ | CH341、CH347、FT260、MCP2221、CP2112 走 HID 或廠商 DLL | CH347／CH341 已列為連線類型（10.11.2）；FT260、MCP2221、CP2112 之後再評估，可參考 E2pRom_Generator 已有的 adapter（Windows 專用、未上實機） |
| R-7 | 只有 IDE 能用 | ⚠️ | 命令列不能連實體 sensor | 命令列用重播 |
| R-8 | 核心不碰平台 API | ✅ | — | COM port 程式放 IDE 層（Qt），用 `Extensions::registerDevice` 註冊成裝置；core 只多一個「重播」裝置（純 C++，讀檔由呼叫端提供內容） |
| R-9 | 對真實 sensor 寫入 | ⚠️ | 程式錯誤可能把 sensor 設成奇怪的模式 | 一般 sensor 重新上電即恢復；文件提醒不要接會被寫壞的元件（例如 EEPROM）在轉送板上 |
| R-10 | COM 偵測會碰到其他 serial 設備 | ⚠️ | 送出交握命令 | 只送短查詢；提供「只偵測選定的 port」 |
| R-11 | 換電腦 | ✅ | COM 編號不同 | COM port 存本機設定；專案只存連線名稱；找不到時 M-6 |
| R-12 | 只有 USB to TTL 讀不到 I2C | ❌ | USB to TTL 只有 UART 的 TX/RX，沒有 SDA/SCL、START、ACK；直接接 sensor 不會有回應 | 中間加 I2C master：MCU 韌體或 SC18IM70x（10.11.1） |
| R-13 | CH341 不回報 NACK | ⚠️ | 實測（AutoDetectDevice `src/adapters/CH341/CH341Adapter.cpp:83-95`）：`CH341StreamI2C` 對每個位址都回成功，只反映 USB 傳輸失敗。不存在的裝置會「成功」讀到 0xFF；ACK 掃描會變成全部都有裝置；Peri 的 NACK 路徑模擬不到 | 掃描改用讀內容判斷（`presentByContent`）；畫面標示「此連線無法偵測 NACK」；接線後先讀 WHO_AM_I 之類的識別暫存器（10.12）。CH347 能不能回報 NACK 還沒驗證（DLL 有 `CH347StreamI2C_RetACK`，參考程式沒用） |
| R-14 | clock stretching | ⚠️ | CH341 一般認為不支援；CH347 待確認。用 stretching 的 sensor（例如 BNO055、HTU21D hold 模式）可能讀錯 | 選不需要 stretching 的 sensor 或模式；需要時改用 MCU 型轉送板 |
| R-15 | 電壓準位 | ⚠️ | 很多 CH341A 模組的 I/O 預設 5 V；USB to TTL 模組常有 5 V／3.3 V 跳線；USB 轉 RS-232（DB9）是 ±12 V，會燒壞元件 | I2C 側一律 3.3 V（或依 sensor 規格），必要時加準位轉換；只用 TTL 準位模組 |
| R-16 | 廠商 DLL 與平台 | ⚠️ | CH347／CH341 要安裝沁恆驅動與 `CH347DLLA64.DLL`／`CH341DLLA64.DLL`，參考程式只有 Windows；Linux 要另外用 libusb 或第三方 kernel driver | 第一版只在 Windows 支援 CH34x；IDE 的安裝說明列出驅動與 DLL；Linux 先用 `serial` 型 |
| R-17 | UART 輸出型 sensor 模組（例如 WitMotion JY61、JY901） | ❌ 交易轉送 | 模組上的 MCU 主動推送換算好的封包，不接受暫存器讀取，資料格式也和產品板上的 I2C 晶片不同 | 不列入即時轉送；要用的話只能解封包後當成虛擬 I2C 模組的 CSV 資料（10.2.1） |

### 10.10 工作分解（W-9，尚未實作）

| # | 項目 | 層 | 預計影響的位置 | 驗證方式 |
|---|---|---|---|---|
| W-9a | 錄製檔格式與「重播」裝置 | core（純 C++） | `core/src/sim/builtin.cpp` 或新檔；`docs/SIM.md` | 單元測試：錄好的檔案重播結果一致 |
| W-9b | 裝置資料來源設定（連線清單、裝置 → 來源、本機設定） | 服務層＋`.achw` 格式 | `.achw` 新的獨立區段（不寫進 `*.gen.inc`，10.3.1 H-b）；`docs/HARDWARE.md` | `asmhw check` 驗證 M-4 等規則 |
| W-9c | 轉送協定與範例韌體 | 文件＋韌體 | `docs/` 新增協定說明；範例韌體資料夾 | 用 serial 終端機手動測試 |
| W-9d | COM port 連線驅動（`serial`，之後 `sc18im`；即時轉送 + 同時錄製） | IDE 層（Qt serialport） | `AssemblyCoreIDE/`；`.pro`／`CMakeLists.txt` 加 serialport 模組 | 接一塊轉送板 + 一顆 sensor 實測 |
| W-9e | 自動偵測與設定畫面 | IDE 層 | 硬體設計器的「裝置資料來源」節點（U-7，10.3.1）；「讀取 sensor X」積木的捷徑按鈕（W-5） | 手動操作 |
| W-9f | 倒轉時改用錄製資料 | IDE＋模擬器 | 模擬器的倒轉流程 | 即時轉送中倒轉，確認不重送 |
| W-9g | CH341 連線驅動（`StreamI2C`；標示無法偵測 NACK；掃描用讀內容判斷）；CH347 之後用同一個介面加入 | IDE 層（第一版 Windows） | `AssemblyCoreIDE/`；參考 AutoDetectDevice `src/adapters/CH341`（含 `DeviceIndexRegistry`）、`CH347` | 接使用者的 CH341 模組 + sensor（例如 MPU6050）實測 `sample/02_imu_gyro`（10.12）；確認 NACK 標示與 clock stretching 行為 |
| W-9h | ISA Top 裝置卡片（U-10、U-11）：已掛載的 ②／④ 裝置各一張卡片，顯示來源與狀態、最近交易、數值資料；交易時該卡片閃爍 | IDE 層＋模擬器 | `AssemblyCoreIDE/services/isa_layout.*`（新增裝置卡片區）、`ui/isa_top_view.*`、`SimSession`（逐裝置交易統計）；`AssemblyCoreIDE/docs/`、本文件 10.13 | UI 測試：沒掛載時畫面不變；掛 ②／④ 時卡片數量、內容、閃爍正確；倒轉時卡片值跟著回到該時間點 |

建議順序（D6 已決定用 CH341，U-5）：W-9a → W-9b → W-9g（CH341）→ W-9e → W-9f → W-9h（ISA Top 裝置卡片；只需要 ② 時可以在 W-2 完成後提前做）；W-9c、W-9d（MCU／COM port）之後需要時再做。所有連線驅動實作同一個介面（10.11.3），所以 W-9a、W-9b、W-9e、W-9f 不受 D6 影響，可以先做。W-9a、W-9b 和 W-2（虛擬 I2C 模組）可以一起規劃，因為四種來源共用「裝置資料來源」的設定。

### 10.11 轉送硬體選項（D6 的分析）

新增日期：2026-12-07 ・ 依據：元件規格與本機已有的 adapter 程式碼；**以下組合都還沒有用 AssemblyCore 實機測過**

PC 本身沒有 I2C bus，所以 PC 和 sensor 之間一定要有一個 **I2C master**：它負責送 SCL、START／STOP、位址、讀 ACK。轉送板的選擇會決定 PC 端看到什麼介面、用什麼協定、怎麼偵測，以及要寫哪些程式。

| # | 接法 | PC 看到 | 能做交易轉送 B？ | 要寫韌體？ | 說明 |
|---|---|---|---|---|---|
| H-1 | 只有 USB to TTL（CH340、CP2102、FT232、PL2303） | COM port | ❌ | — | 只有 UART 的 TX/RX，不會 I2C（R-12） |
| H-2 | USB to TTL + MCU（Arduino Pro Mini、STM32、ESP32…） | COM port | ✅ | 要 | MCU 用 UART 收 10.5 的命令，在 I2C 上執行。Arduino Nano／Uno 板上本來就有一顆 USB to TTL，所以「Arduino 直接插 USB」也是這一種 |
| H-3 | USB to TTL + SC18IM704／SC18IM700（UART 轉 I2C master 晶片） | COM port | ✅ | 不用 | 使用晶片規定的命令（S＝START、P＝STOP，接位址、長度、資料），可做「寫位址 → repeated START → 讀 N byte」。SC18IM700 預設 9600 baud，要先調高；3.3 V 選 SC18IM704 |
| H-4 | USB to TTL 直接接 UART 輸出型 sensor 模組（WitMotion JY61、JY901…） | COM port | ❌ | — | 模組自己推送換算好的封包，不接受暫存器讀取（R-17） |
| H-5 | CH347（USB 2.0 高速轉 I2C／SPI／UART） | 廠商介面（`CH347DLL`），不是 I2C 的 COM port | ✅ | 不用 | 見 10.11.2 |
| H-6 | CH341（USB 全速轉 I2C／SPI／UART） | I2C 模式下是廠商介面（`CH341DLL`） | ⚠️ | 不用 | 可以讀寫，但**不回報 NACK**（R-13） |

#### 10.11.1 USB to TTL（H-2、H-3）要注意的地方

| 項目 | 說明 | 處理方式 |
|---|---|---|
| UART 和 I2C 不同 | UART：TX/RX 各自單向、沒有時脈、push-pull、只傳 byte；I2C：SDA 雙向 + SCL 時脈、open-drain、要上拉電阻、有 START／位址／ACK／repeated START／STOP | TX/RX 不能直接接 SDA/SCL，中間一定要有 MCU 或 SC18IM70x |
| 電壓準位 | 模組常有 5 V／3.3 V 跳線；多數 sensor 是 3.3 V | TTL 準位和 MCU／橋接晶片一致，sensor 側 3.3 V，必要時加準位轉換（R-15） |
| 不能接 RS-232 | USB 轉 RS-232（DB9）是 ±12 V | 只用 TTL 準位模組 |
| 接線 | TX↔RX 交叉、GND 共地；I2C 側要有上拉電阻（很多 sensor 模組已內建） | 寫進接線說明 |
| 速度 | 115200 baud 約 11.5 KB/s；讀 6 byte 用 10.5 協定一來一回約 35 byte，約 3 ms | 模擬等待時時間凍結（10.6），只影響畫面更新速度 |
| USB 延遲 | FTDI 預設 latency timer 16 ms，每筆交易可能多 16 ms；CH340、CP2102 約 1～2 ms | FTDI 在驅動把 latency 改成 1 ms；100 ms 逾時（10.8）仍夠 |
| DTR 重置 | Arduino 開 COM port 時 DTR 會讓板子重置，要等 1～2 秒 | 分開的 USB to TTL 不接 DTR；有接時交握前先等待 |
| 自動偵測 | `QSerialPortInfo` 可讀 VID/PID（例如 CH340 1A86:7523、CP2102 10C4:EA60、FT232 0403:6001、PL2303 067B:2303），但看不出後面接的是什麼 | 仍要交握：H-2 用 `?`，H-3 讀晶片內部暫存器 |
| 驅動 | CH340、PL2303 在部分 Windows 要另外裝驅動；CP2102、FT232 多數內建 | 寫進安裝說明 |

#### 10.11.2 CH347／CH341（H-5、H-6）

**接法**：`PC ─USB─ [CH347／CH341] ─SDA/SCL─ sensor×N`，中間不用 MCU、不用韌體。

**和 COM port 的關係**：

- **CH341**：工作模式由腳位或模組跳線決定。串口模式會出現 COM port，但只有 UART（等於 H-1）。I2C／SPI 模式（VID/PID 1A86:5512）不是 COM port，要用 `CH341DLLA64.DLL`。**要讀 I2C 必須設在 I2C 模式。**
- **CH347**：支援 I2C 的工作模式下，通常同時出現一個 COM port（UART）和一個廠商介面（I2C／SPI，用 `CH347DLLA64.DLL`）；有的模式是免驅動的 HID 介面。**那個 COM port 只能走 UART，不能讀 I2C。** 各型號（CH347T／CH347F）與模式的組合，實作前要照 datasheet 確認。
- 所以這兩種的連線類型是 `ch347`／`ch341`，偵測用各自的 DLL 列舉，不經過 `QSerialPortInfo`（10.4）。

**交易對應**：DLL 的 `StreamI2C(寫 N byte, 讀 M byte)` 一次完成「START → 寫位址與暫存器位址 → repeated START → 讀 M byte → STOP」，剛好對應 `EXEC_XFER`：

| `EXEC_XFER` | `StreamI2C` |
|---|---|
| OneByte READ（alen = 0～2） | 寫 `[addr7<<1, 暫存器位址 0～2 byte]`，讀 1 byte |
| OneByte WRITE | 寫 `[addr7<<1, 暫存器位址 0～2 byte, 資料 1 byte]`，讀 0 |
| MultiByte READ（1～32 byte） | 寫 `[addr7<<1, inline 位址 bytes]`，讀 N byte |

**本機已有的參考程式**（還沒移植到 AssemblyCore）：

- `D:\swork\AutoDetectDevice\AutoDetectDevice\src\adapters\CH341\`、`CH347\`：Enumerator、Adapter、Api（`LoadLibraryW` 動態載入 DLL）。`DeviceIndexRegistry` 處理過「列舉時 Open／Close 打斷使用中的 CH341 handle」的問題。
- `D:\swork\E2pRom_Generator\E2pRom_Compiler\Core\Hardware\CH341Adapter.*`、`CH347Adapter.*`：同一套 adapter 的移植版。
- 速度：CH341 程式支援 20／100／400／750 kHz；CH347 程式目前只用 100／400 kHz。

**限制**：

| 項目 | CH341 | CH347 | 對 AssemblyCore 的影響 |
|---|---|---|---|
| NACK 回報 | **不回報**（R-13，已實測） | 參考程式直接相信回傳值，**未驗證**；DLL 有 `CH347StreamI2C_RetACK` | CH341 讀不存在的裝置會得到 0xFF 並顯示成功；ACK 掃描失效；Peri 的 NACK 路徑模擬不到 |
| repeated START | `StreamI2C` 的寫後讀自動做 | 同左 | 符合 OneByte 與 MultiByte 的讀取 |
| clock stretching | 一般認為不支援 | 待確認 | R-14 |
| 單筆長度 | 夠用 | 夠用 | ISA 最多 32 byte |
| 電壓 | 很多 CH341A 模組 I/O 預設 5 V | 模組多為 3.3 V | R-15 |
| 速度、延遲 | USB 全速，每筆約 1～2 ms | USB 2.0 高速，更快 | 模擬等待時時間凍結，不影響結果 |
| 驅動、平台 | 沁恆驅動 + DLL；參考程式只有 Windows | 同左 | R-16 |
| 多塊 | 用 index 區分 | 同左 | 對應 M-3 多條連線 |

#### 10.11.3 對第 10 節設計的影響

| 項目 | 原設計 | 調整 |
|---|---|---|
| 連線清單（10.3） | 一條連線 = 一個 COM port | 加「連線類型」欄：`serial`、`sc18im`、`ch347`、`ch341` |
| PC 端程式 | 一個 COM port 裝置 | 一個「**連線驅動**」介面：`open`、`close`、`scan`、`xfer(addr7, 寫入 bytes, 讀取長度) → 資料／NACK／錯誤`、`capabilities()`（能不能回報 NACK、支援的速度）。每種類型一個實作，模擬器端只看到這個介面 |
| 協定（10.5） | 所有轉送板共用 | 只給 `serial` 用；`sc18im` 用晶片命令，`ch347`／`ch341` 用 DLL |
| 自動偵測（10.4） | 只列 COM port | COM port 與 CH34x 一起列；依類型決定交握方式 |
| 畫面 | — | 連線能力不足時（例如 CH341 沒有 NACK）在連線列與模擬 log 標示 |

#### 10.11.4 建議

- **使用者決定（2026-12-07，U-5）：第一版用 CH341**（手邊有模組）。下面是決定前的比較建議，保留作參考；CH341 的限制處理方式見下一點與 10.11.5。
- **CH347 優先**：不用韌體、速度快、已有參考程式。上線前先在硬體上驗證 NACK 回報與 clock stretching。
- **CH341 可以用，但要標示限制**：掃描改用讀內容判斷，畫面提示「此連線無法偵測 NACK」。
- **USB to TTL + MCU 當備選**：需要行為完全照 ISA（NACK、可控的 repeated START、stretching）時使用；10.5 的協定就是為它設計的。
- **SC18IM704** 是「要 COM port 但不想寫韌體」時的選擇。
- **不採用** UART 輸出型 sensor 模組做交易轉送。

#### 10.11.5 採用 CH341 後要先確認的事項（U-5）

| # | 項目 | 做法 |
|---|---|---|
| C-1 | 模組工作模式 | 模組跳線設在 I2C／SPI 模式（裝置管理員出現 1A86:5512，而不是 COM port） |
| C-2 | I/O 電壓 | 跳線切到 3.3 V（很多 CH341A 模組預設 5 V），或確認 sensor 模組能承受 5 V（R-15）。使用者的模組 I/O 可切換 3.3 V／5 V（2026-12-07）：接 3.3 V sensor 時切到 3.3 V |
| C-3 | 驅動與 DLL | 安裝沁恆驅動，`CH341DLLA64.DLL` 放在 IDE 找得到的位置（R-16） |
| C-4 | 接線確認 | 先讀 sensor 的識別暫存器（例如 MPU6050 的 WHO_AM_I 0x75 → 0x68）；因為 CH341 不回報 NACK，讀到 0xFF 要當成「可能沒接上」（R-13） |
| C-5 | 不能模擬的部分 | Peri 的 NACK 路徑與 ACK 掃描結果不可信；要測 NACK 請改用虛擬 I2C 模組（錯誤注入）、簡易模型或重播來源 |
| C-6 | clock stretching | 第一批 sensor 選不需要 stretching 的（例如 MPU6050），避開 BNO055 等（R-14） |

### 10.12 實例：用 CH347／CH341 讀陀螺儀

新增日期：2026-12-07 ・ **依元件規格與現有程式分析，尚未實機測試**

陀螺儀 sensor 大多是一般的 I2C 暫存器式裝置，`StreamI2C` 能做的「寫暫存器」「寫位址後讀 N byte」就夠用。

**MPU6050（`sample/02_imu_gyro` 用的元件，7-bit 位址 0x68）的對應：**

| 步驟 | Peri 指令 | I2C 交易 | `StreamI2C` |
|---|---|---|---|
| 喚醒 | OneByte WRITE | 0x68 ← 寫暫存器 0x6B（PWR_MGMT_1）= 0x00 | 寫 `D0 6B 00`，讀 0 |
| 查詢資料是否就緒 | OneByte READ + Poll | 0x68：寫 0x3A（INT_STATUS），repeated START，讀 1 byte | 寫 `D0 3A`，讀 1 |
| 讀陀螺儀 X/Y/Z | MultiByte READ 6 byte | 0x68：寫 0x43，repeated START，讀 6 byte | 寫 `D0 43`，讀 6 |

- 6 byte 在同一筆交易讀完，高低 byte 來自同一次取樣。
- MPU6050 不用 clock stretching，400 kHz 可用。
- Peri 用 poll，不需要接 INT 腳（INT 本來就不支援，NO-5）。

**常見陀螺儀相容性：**

| Sensor | 可以嗎 | 注意事項 |
|---|---|---|
| MPU6050／MPU6500／MPU9250 | ✅ | 最單純，建議第一個驗證；WHO_AM_I（0x75）MPU6050 回 0x68 |
| ICM-20602／ICM-42688 | ✅（I2C 模式） | 也支援 SPI，模組要接成 I2C |
| LSM6DS3／LSM6DSO（ST） | ✅ | 連續讀需要位址自動遞增（通常預設已開） |
| L3GD20（ST） | ✅ | 連續讀時暫存器位址 bit7 要設 1（讀 0x28 要送 0xA8） |
| BMI160 | ✅ | — |
| BMI270 | ⚠️ | 開機要寫入約 8 KB 設定檔；轉送板沒問題，但 Peri 每次只能寫 1 byte，晶片端難以實作（NO-1） |
| BNO055（內建融合運算） | ⚠️ | 會用 clock stretching：CH341 有風險，CH347 待確認（R-14） |
| 只有 SPI 的陀螺儀 | ❌ | Peri 只支援 I2C（NO-3），與轉送板無關 |

**注意事項：**

1. **CH341 不會回報 NACK**：位址設錯或 sensor 沒接好時會讀到 0xFF 而不是錯誤，換算後陀螺儀顯示 -1 之類的固定值，看起來像「有資料」。第一次接線先讀 WHO_AM_I 確認（R-13）。
2. **電壓**：GY-521（MPU6050）模組有穩壓器，VCC 可接 3.3 V 或 5 V；但 CH341A 模組的 I/O 最好用跳線切到 3.3 V（R-15）。
3. **速度**：陀螺儀每秒可取樣上千次，CH341 每筆交易約 1～2 ms，模擬又比晶片慢 27,000 倍（10.8）。每次讀到的是 sensor「當下」的值，不是連續的每一筆取樣；可以驗證讀取流程與 Main 換算，不能驗證高速取樣的時序。
4. **位址衝突**：同一條連線接兩顆 MPU6050 時，要把其中一顆的 AD0 拉高改成 0x69（M-4）。

### 10.13 ISA Top 顯示已掛載的裝置（U-10、U-11，W-9h）

新增日期：2026-12-08 ・ 狀態：**方向已由使用者決定，細節待 D10、D11，程式尚未修改**

#### 10.13.1 現況（已查過程式碼）

- ISA Top 架構圖由 `AssemblyCoreIDE/services/isa_layout.cpp` 內建的佈局文字決定（方塊、列、連線、每種指令點亮哪些線）；`ui/isa_top_view.cpp` 只負責照資料畫，`IsaTopView::setLayout()` 可以在執行時換佈局。
- 右下角有一個**固定的**「I2C device / EEPROM」方塊（`dev`），只顯示 `bus = I2C` 與 cycle，**看不出掛了哪些裝置**。
- `EXEC_XFER` 執行時 `w_i2cm_dev` 線與 `dev` 方塊一起閃，看不出打到哪一個裝置。
- 畫布固定 1200×740，`dev` 方塊在右下角，下方沒有空間。

#### 10.13.2 什麼叫「已掛載」、顯示哪些

開始模擬時依「裝置資料來源」（硬體設計器，10.3.1）決定：

| 裝置的資料來源 | 顯示 | 卡片標示 |
|---|---|---|
| ① 簡易模型（`scripted`） | ❌（U-10） | — |
| ② 虛擬 I2C 模組 | ✅ | 🟦 虛擬（範本名稱） |
| ③ 重播 | ❌（U-10） | — |
| ④ 即時轉送，連線成功 | ✅ | 🟩 CH341 #n |
| ④ 連線失敗、使用者選擇改用虛擬模組（10.6.1） | ✅ | 🟨 已改用虛擬 |
| ④ 連線失敗、使用者選擇停止模擬 | — | 模擬已停止 |
| 沒有設定 | ❌ | — |

**沒有任何 ②／④ 裝置時完全不顯示卡片區**，畫面和現在一樣。

#### 10.13.3 卡片內容

```text
            ┌ I2C device / EEPROM ┐
 i2cm_top ──┤ bus I2C   cycle ... │
            └──────────┬──────────┘
        ┌──────────────┴──────────────┐
 ┌ DEV_IMU 0x68 ─────── 🟩 CH341 #0 ┐ ┌ DEV_SHT31 0x44 ───── 🟦 虛擬 SHT31 ┐
 │ last  R 0x43 ×6  01 F3 FF 9C 00 1E│ │ last  R ×6  66 4C .. .. .. ..      │
 │ gyro X    499  →  +3.81 °/s       │ │ 溫度   25.31 ℃   （產生器：斜坡）  │
 │ gyro Y   -100  →  -0.76 °/s       │ │ 濕度   47.20 %RH （產生器：亂數）  │
 │ gyro Z     30  →  +0.23 °/s       │ │ xfer 12   NACK 0                   │
 │ xfer 128   NACK –                 │ └────────────────────────────────────┘
 └───────────────────────────────────┘
```

| 項目 | 內容 |
|---|---|
| 標題 | 裝置名稱、7-bit 位址、來源與狀態（🟦／🟩／🟨） |
| 最近一筆交易 | 讀或寫、暫存器位址、長度、原始 byte |
| **數值資料（U-11）** | 依「資料欄位定義」把原始 byte 解成數值：原始整數 → 物理量與單位。顯示哪一種數值待 D10 |
| 統計 | 交易次數、NACK 次數（CH341 顯示「–」，因為不回報 NACK，R-13） |

**資料欄位定義**（解數值用）：

| 欄位 | 範例（MPU6050 gyro X） |
|---|---|
| 名稱 | gyro X |
| 暫存器、byte 數 | 0x43，2 byte |
| 位元組序、有號／無號 | big-endian、有號 |
| 換算與單位 | ÷131 → °/s（±250 dps 設定時） |

- ② 虛擬 I2C 模組：元件範本本來就有這份定義（10.2.1），直接用。
- ④ 實體 sensor：用同一個元件範本的欄位定義解讀讀回的 byte；範本清單跟 D1 一起決定，之前可以在硬體設計器手動填。
- 沒有欄位定義的裝置：只顯示原始 byte。
- 卡片上的物理量是 **PC 端顯示用的換算（浮點數）**，不是 Main 程式算出的結果；Main 只有 16-bit 整數 ALU，結果可能略有誤差。要同時看 Main 的結果，見 D10 選項 (b)(c)。

#### 10.13.4 行為

| # | 規則 |
|---|---|
| T-1 | Peri 執行 `EXEC_XFER` 時，依 `dev_sel` 查 DeviceMap，**只有被讀寫的那張卡片閃爍**（和現有的 `w_i2cm_dev` 線一起） |
| T-2 | 點卡片：開啟硬體設計器並跳到該裝置的資料來源列；右鍵：虛擬模組的產生器設定 |
| T-3 | 倒轉時卡片顯示該時間點的值（統計值跟模擬快照一起存） |
| T-4 | 連線狀態改變（例如 10.6.1 改用虛擬模組）時，卡片標示立即更新 |
| T-5 | 最多 8 張（DeviceMap 上限）；畫布依掛載數量往下或往右延伸 |

#### 10.13.5 支援／限制／影響／可行做法

| # | 項目 | 狀況 | 影響 | 可行做法 |
|---|---|---|---|---|
| I-1 | 佈局是資料驅動 | ✅ | 不用重寫繪圖程式 | 佈局格式新增「裝置卡片區」定義（例如 `devslot X Y W H`），卡片在開始模擬時依掛載狀態產生 |
| I-2 | 使用者自訂佈局（設定 `isatop.layout`） | ⚠️ | 舊的自訂佈局檔沒有卡片區 | 沒有 `devslot` 時不顯示卡片，不報錯；文件說明如何加上 |
| I-3 | 畫布空間 | ⚠️ | 目前 1200×740，右下角沒有空間 | 依掛載數量延伸畫布；「全部顯示」縮放照常可用 |
| I-4 | 逐裝置的交易統計 | 🔧 | `SimSession` 目前沒有 | 模擬器在每筆 I2C 交易記下裝置、讀寫、位址、資料、NACK；跟快照一起存以支援倒轉 |
| I-5 | 數值換算 | ⚠️ | 需要資料欄位定義 | 來自元件範本或硬體設計器；沒有時只顯示原始 byte |
| I-6 | 命令列 | ✅ | `asmsim` 沒有圖形介面，不受影響 | — |

### 10.14 要請使用者決定（W-9）

| # | 決定 | 選項／建議 |
|---|---|---|
| D6 | 轉送板用什麼硬體？ | **已決定（2026-12-07，U-5）：第一版用 CH341**，限制處理見 10.11.5。決定前的建議（依 10.11 更新，原建議 Arduino 類 USB CDC）：**CH347 優先**（不用韌體、已有參考程式；先驗證 NACK 與 clock stretching）；**CH341 可用但標示限制**（R-13、R-14、R-15）；**USB to TTL + MCU 為備選**（行為可完全照 ISA）；SC18IM70x 為不想寫韌體的 COM port 方案。可以多種並存（連線類型） |
| D7 | 「裝置資料來源」設定頁放在哪裡？ | **已決定（2026-12-08，U-7）：硬體設計器**（10.3.1）；積木只放捷徑 |
| D8 | 協定草案（10.5）是否採用？文字格式或二進位？ | **延後（2026-12-08，U-9）：等做 MCU 轉送板時再決定**。PC 端用「連線驅動介面 + 各類型實作」（10.11.3）；10.5 的協定只給 `serial`（MCU）型用，屆時建議文字格式（好除錯） |
| D10 | ISA Top 卡片的數值顯示哪一種？（10.13.3） | (a) sensor 讀到的數值（依欄位定義解成物理量）；(b) Main 換算後的結果；(c) 兩者並列。**建議 (c)**；(b) 需要另外設定 Main 把結果放在哪裡。未決定前先以 (a) 規劃 |
| D11 | 虛擬 I2C 模組的卡片要不要顯示產生器的「真值」？（10.13.3） | 例如「產生器 25.31，Peri 讀到 25.30」，可以看出解析度與換算誤差；建議顯示，可收合 |
| D9 | 連線失敗時的預設行為 | **已決定（2026-12-08，U-8）：彈出視窗通知，是否改用虛擬 I2C 模組由使用者決定**（10.6.1、M-6） |

---

## 11. 參考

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
| `D:\swork\AutoDetectDevice\AutoDetectDevice\src\adapters\CH341\`、`CH347\` | CH341／CH347 的列舉、adapter、DLL 載入；`CH341Adapter.cpp:83-95` 記錄 CH341 不回報 NACK 的實測 |
| `D:\swork\E2pRom_Generator\E2pRom_Compiler\Core\Hardware\CH341Adapter.*`、`CH347Adapter.*` | 同一套 adapter 的移植版（另有 FTDI、FT4222、MCP2221、CP2112，均未上實機） |
