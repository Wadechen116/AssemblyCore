# 第 5 章 虛擬 I2C Edge 裝置

沒有硬體也能把 Peri 讀 sensor 的程式寫完、跑完、驗證完：模擬器裡的 **I2C 裝置**會在 Peri 執行 `EXEC_XFER` 時回答，就像一顆接在 bus 上的真 sensor。本章從零說明怎麼建立一個虛擬裝置、它的檔案格式每一個鍵、怎麼讓程式看到它、怎麼改它回傳的值、怎麼注入錯誤，最後用一個完整的例子把整件事做一遍。

> 本章所有命令列輸出都是實際執行的結果。命令假設工具已經在 PATH 上（`asmhw …`、`asmc …`、`asmsim …`，設定方法見第 10 章 10.0）。本章的完成品放在 `guide/example_ch5/`（Windows：`<發佈資料夾>\guide\example_ch5`；Rocky Linux 的 RPM：`/usr/lib64/assemblycore-ide/guide/example_ch5`），但**你需要建立或修改的每一個檔案，本文都列出全文**，沒有 `guide/` 也能照做。

---

## 5.1 先弄懂三件事

### 5.1.1 裝置住在「環境檔」裡，程式透過 DeviceMap 找到它

```
你的程式 (.asm)                     組譯器                     模擬器
EXEC_XFER READ dev=DEV_TEMP ...  ──► .devmap 0, I2C, 0x48, DEV_TEMP ──► DeviceMap 項目 0 = I2C 位址 0x48
                                                                        │
環境檔 (.cfg)  [device temp] addr = 0x48 kind = virtual ...  ◄──────────┘ 這個位址上的裝置回答
```

- **程式**只寫 DeviceMap 名稱（`dev=DEV_TEMP`）。
- **組譯器**用 `.devmap 項目, I2C, 位址, 名稱` 把名稱對到 DeviceMap 的某一項（0～7）與 7 位元 I2C 位址，寫進映像檔。
- **模擬器**依位址在環境檔的 `[device 名稱]` 裡找裝置。**位址上沒有裝置就回 NACK**（`peri.error` 變 1，`PERI_RX_BUF` 不變）。

這兩半（`.devmap` 與 `[device]`）必須一致。最簡單的做法是**不要手寫它們**，而是寫一份**硬體描述（`.achw`）**，由它產生兩個檔：

```
board.achw ──asmhw gen 或 硬體設計器──►  board.gen.inc      （組譯器定義：.devmap、.service、.equ）
                                    └►  board.gen.env.cfg  （模擬器環境：[device]…）
```

### 5.1.2 兩種內建裝置模型

模擬器內建兩種裝置模型 `scripted` 與 `virtual`，**只有這兩種**：

| 種類 | 一句話 | 什麼時候用 |
|---|---|---|
| `scripted`（預設） | 一張「讀某暫存器就回這些值」的表。**寫入沒有效果**。 | 只想讓程式讀到固定或依序變化的幾個 byte |
| `virtual`（虛擬 I2C 模組） | 行為像一顆真的 sensor：寫入有效、有暫存器指標、數值由**產生器**隨模擬時間產生、可模擬量測時間與 ready 位元、可注入錯誤 | 想要「會動」的數值、要測初始化寫入、要測錯誤處理 |

兩種可以混用在同一個環境檔。

### 5.1.3 沒有內建的 sensor 清單

模擬器不認得「TMP102」或「MPU6050」這些型號。你要告訴它：數值放在哪個暫存器、用什麼格式編碼、換算倍率是多少。這叫 **sensor 定義**（`[sensor 名稱]`）。安裝資料夾的 `lib/sensors/`（Windows：`<發佈資料夾>\lib\sensors\`；Rocky Linux 的 RPM：`/usr/lib64/assemblycore-ide/lib/sensors/`）裡有三份**範例**定義可以直接匯入（TMP102 的定義全文在 5.5.4）：

| 檔案 | 類型 | 預設位址 | 欄位（暫存器、格式、倍率） | 預設產生器 | 量測 |
|---|---|---|---|---|---|
| `TMP102.achw` | 溫度 degC | 0x48 | `temp` = 0x00 s16be ×0.00390625 | 20→30 度斜坡（27,000,000 週期）＋雜訊 0.05 | 每 6,750,000 週期一次 |
| `HDC1080.achw` | 濕度 %RH | 0x40，識別 0xFE=0x54 | `temp` = 0x00 u16be ×0.0025177… −40 degC；`hum` = 0x02 u16be ×0.00152587… | 正弦＋雜訊 | 寫 0x00 後 405,000 週期才有新值 |
| `MPU6050.achw` | 陀螺儀 dps | 0x68，識別 0x75=0x68 | `gyro_x/y/z` = 0x43/0x45/0x47 s16be ×0.00763 | 正弦＋雜訊 | 每 27,000 週期，ready 在 0x3A 位元 0；0x6B 初值 0x40 |

（以上照抄 `lib/sensors/*.achw` 的內容。）

---

## 5.2 建立虛擬裝置的三種方法

| 方法 | 在哪裡 | 產出 |
|---|---|---|
| A. IDE 的**硬體設計器** | 檔案 → 硬體(&H) → 新增硬體描述(&N)... | `.achw` ＋ 兩個產生檔，並自動接到專案 |
| B. 手寫 `.achw`，用 `asmhw gen` 產生 | 任何文字編輯器 ＋ 命令列 | 同上（專案要自己設定） |
| C. 直接手寫環境檔 `[device]` 與 `.devmap` | 文字編輯器 | 不經過描述；兩邊要自己保持一致 |

建議用 A 或 B；C 只適合很小的測試。下面先用 A 一步一步做（5.3），再用 B 做出**同一份**檔案（5.4），然後才講完整格式（5.5）。

---

## 5.3 方法 A：在 IDE 的硬體設計器裡從零建立

目標：一顆位址 0x48 的虛擬溫度 sensor `temp`，暫存器 0x00～0x01 放一個 16 位元、高位元組先的數值，每一步 0.0625 degC，固定回 25 degC；外加一個 2 位元組的服務 `SID_TEMP`，讓 Peri 把讀到的值交給 Main。

### 準備

建立一個空資料夾（例如 `D:\work\vtemp`），在裡面用文字編輯器存一個檔案 `vtemp.acproj`，內容就是下面這 5 行（也可以直接複製 `guide/example_ch5/start/` 整個資料夾，裡面只有這個檔）：

```
# AssemblyCoreIDE project: empty starting point for the chapter 5 walkthrough (copy this folder first)
name = vtemp
call_model = inline
dataflow = warn
output_dir = out
```

這個專案還沒有任何原始碼、環境檔或硬體描述；下面的步驟會一個一個加進去。

### 步驟

1. **開專案**：檔案 → 開啟專案(&P)… → 選你的 `vtemp.acproj`。
   *看到*：視窗標題 `vtemp - AssemblyCoreIDE`。此時「檔案 → 硬體 → 開啟硬體設計器」是灰的（專案還沒有硬體描述）。

2. **新增硬體描述**：檔案 → 硬體(&H) → 新增硬體描述(&N)... → 存檔對話框（標題「新增硬體描述」，類型「硬體描述 (*.achw)」）打 `board`，存在專案資料夾。副檔名 `.achw` 會自動補上。
   *看到*：
   - 輸出面板一行「已建立硬體描述 …/board.achw」。
   - 新分頁開啟**硬體設計器**：左邊元件樹（第一列「板子: board」，下面有「常數」「CSR 暫存器」「I2C 裝置」「Sensor 定義」「服務」「模擬器環境」「裝置資料來源」「目標 profile」「組譯器行 (0)」），右邊是表單，下方是「問題」清單與兩個預覽頁（「產生的定義檔（.inc）」「產生的環境檔」）。
   - 磁碟上**立刻**多了三個檔：`board.achw`、`board.gen.inc`、`board.gen.env.cfg`。
   - 專案檔自動加了三行：`source = board.gen.inc`（排在 sources 第一個）、`environment = board.gen.env.cfg`、`hardware = board.achw`。
   *為什麼*：產生的定義檔要排在你的程式前面，程式才看得到 `DEV_TEMP` 這些名稱；環境檔設成專案的環境，除錯時模擬器才會建立裝置。

3. **新增 I2C 裝置**：按設計器左上的「新增」→「I2C 裝置」。
   *看到*：樹的「I2C 裝置」下多一個 `new_device`，右邊表單：
   | 欄位 | 預設值 |
   |---|---|
   | 名稱 | `new_device` |
   | DeviceMap 名稱（EXEC_XFER dev=...） | `DEV_NEW_DEVICE` |
   | I2C 位址（7 位元） | `0x50`（已被占用時往上找下一個空位址） |
   | DeviceMap | 「DeviceMap 項目 0」（第一個空的項目） |
   | 種類 | `scripted` |
   | 模擬這個裝置 | 勾選 |

4. **填裝置的基本資料**：
   - 名稱：改成 `temp`。
   - DeviceMap 名稱：改成 `DEV_TEMP`。（改名稱**不會**自動改這一欄，要自己改。）
   - I2C 位址：改成 `0x48`。
   - 種類：選 `virtual`。
   *看到*：表單下方的說明換成「虛擬 I2C 模組…」那一段（init／field／gen／measure／fault…），暫存器表的「類型」下拉也換成虛擬模組的類型：`init readonly w1c default autoinc field gen seed measure fault extra_cycles`。

5. **告訴它數值在哪裡、怎麼編碼**：按表格下方的「新增一列」。
   *看到*：多一列「init｜0x00｜0x00」（virtual 裝置新列的預設）。
   - 把這一列的「類型」改成 `field`；「暫存器／名稱」欄填 `value`；「數值」欄填 `0x00 s16be scale=0.0625 unit=degC`。
   *意思*：欄位 `value` 從暫存器 0x00 開始，16 位元有號、高位元組先；暫存器值 ＝ round(數值 ÷ 0.0625)。

6. **給它一個值**：再按「新增一列」，類型改成 `gen`，「暫存器／名稱」填 `value`，「數值」填 `fixed value=25`。
   *意思*：欄位 `value` 一直是 25（degC）。暫存器會是 25 ÷ 0.0625 ＝ 400 ＝ `0x0190`，所以讀 0x00 得 `0x01`、讀 0x01 得 `0x90`。
   *看到*：裝置表單與暫存器表如下圖。

   ![硬體設計器：temp 裝置的表單與暫存器表（virtual、field、gen 兩列）](figures/ch5_designer_virtual_device.png)

7. **新增服務**：「新增」→「服務」。
   *看到*：「服務」下多一個 `NEW_SERVICE`，服務 id（1..15）＝ 1（第一個沒用過的），資料位元組數「未宣告」，線上位元組序「未宣告」。
   - 名稱改 `SID_TEMP`；資料位元組數 `2`；線上位元組序選「big - 高位元組先（感測器送出的順序）」。

8. **看問題清單與預覽**：
   *看到*：下方摘要「沒有問題」。（設計器每次修改都會檢查，還會把產生的檔案真的交給組譯器與模擬器跑一次。）
   「產生的定義檔（.inc）」預覽（也就是 `board.gen.inc` 的全文）：
   ```
   ; Generated by the AssemblyCore Hardware Designer from board.achw -- do not edit; change the description and generate again.
   ; Hardware: board

   .service SID_TEMP = 1, len=2, big

   ; DeviceMap: the physical endpoints EXEC_XFER dev=... selects
   .devmap 0, I2C, 0x48, DEV_TEMP
   ```
   「產生的環境檔」預覽（`board.gen.env.cfg` 的全文）：
   ```
   ; Generated by the AssemblyCore Hardware Designer from board.achw -- do not edit; change the description and generate again.

   [device temp]
   addr = 0x48
   kind = virtual
   field value = 0x00 s16be scale=0.0625 unit=degC
   gen value = fixed value=25
   ```

9. **存檔**：檔案 → 全部儲存(&A)（Ctrl+Shift+S）。
   *結果*：`board.achw` 的內容和 5.4 (1) 列出的描述檔完全相同（設計器寫檔時不保留你自己加的註解）；兩個產生檔也更新成上面的預覽內容。
   *注意*：不存檔也會生效——修改會立刻放進工作區，下一次建置／除錯就用新的；存檔才寫進磁碟。

10. **寫讀取它的程式**：在專案樹的根節點（`vtemp`）按右鍵 →「新增原始碼檔案...」→ 打 `read_temp`（自動補 `.asm`）。
    *看到*：輸出面板「已把 read_temp.asm 加進專案」，新的空白檔案在編輯器開啟。貼上下面的全文（和 `guide/example_ch5/vtemp/read_temp.asm` 相同），Ctrl+S：

    <!-- check: save session=c5 cd=vtemp file=read_temp.asm -->
    ```asm
    ; Chapter 5 worked example: Peri reads the virtual sensor "temp" (I2C 0x48), Main keeps the value.
    .main
    start:
        BR.COND PERI_RESULT_VALID, take        ; wait until Peri has published a result
        JMP start
    take:
        MOV PERI_RESULT_SLOT[0..1] -> MAIN_SCRATCHPAD[0..1]   ; the 2 bytes as they came on the bus (high byte first)
    done:
        BR.COND ALWAYS, done                   ; a branch to itself: Main stops here

    .peri
        EXEC_XFER READ dev=DEV_TEMP, len=2, ptr=0, ext=[0x00]   ; read registers 0x00..0x01 of the sensor
        EXEC_PUB service=SID_TEMP, src=0, len=2                       ; hand the 2 bytes to Main
    stop:
        BR.ALWAYS stop                         ; Peri stops here
    ```
    - `EXEC_XFER READ dev=DEV_TEMP, len=2, ptr=0, ext=[0x00]`：對 DEV_TEMP（0x48）送暫存器位址 0x00，讀 2 個 byte，放進 `PERI_RX_BUF[0..1]`。
    - `EXEC_PUB service=SID_TEMP, src=0, len=2`：把這 2 個 byte 當成服務 1 的結果交給 Main。
    - Main 等 `PERI_RESULT_VALID`，把結果搬到 `MAIN_SCRATCHPAD[0..1]`。
    - 兩邊最後都「跳到自己」停住，只是寫法不同：Main 的分支是 `BR.COND 條件, 目標`（條件 `ALWAYS` ＝一定成立），Peri 的分支把條件寫在指令名稱裡：`BR.條件 目標`，所以是 `BR.ALWAYS stop`。Peri 沒有 `BR.COND` 這個寫法，Main 也沒有 `BR.ALWAYS`。

11. **加情境腳本（自動檢查）**：根節點右鍵 →「新增情境...」→ `read_temp`（自動補 `.scn`），貼上下面的全文，Ctrl+S：
    <!-- check: save session=c5 file=read_temp.scn -->
    ```
    ; scenario for the chapter 5 example: run until both sides stop, then check what Main got
    run idle max 1000000
    expect slot.service_id == 1 :: the result is SID_TEMP
    expect scratch[0] == 0x01 && scratch[1] == 0x90 :: 25 degC / 0.0625 = 400 = 0x0190, high byte first
    expect peri.error == 0 :: the sensor answered (ACK)
    ```

12. **建置**：F7。
    *看到*：輸出面板「建置成功：0 個錯誤、0 個警告」。

13. **除錯執行**：工具列「速度：」選「每秒 100000 週期」（這個程式約 75,000 週期就結束；預設每秒 1000 週期要等一分多鐘），按 F5。
    *看到*：不到一秒兩邊都停下（模擬器停在「idle」）。

14. **看 Main 讀到的值**：檢視 → 記憶體，打開「記憶體」面板，區域保持 `scratch`。
    *看到*：第一列（位移 `00`）是 `01 90 00 00 00 00 00 00`。`01 90` 就是 25 degC：0x0190 ＝ 400，400 × 0.0625 ＝ 25.0。

15. **看裝置卡片**：按 Ctrl+Shift+M（除錯 → 模擬器）打開「模擬器」分頁。
    *看到*：ISA Top 架構圖下方有一張 `temp` 裝置卡片，由上而下是：`temp  0x48  [虛擬]`、「沒有 sensor 定義」、最近一筆交易 `R 0x00 x2 : 01 90`（從暫存器 0x00 讀 2 個 byte）、欄位的值 `value 25.00 degC`、統計「XFER 1 次   NACK 0」（卡片的每一列見 7.14）。

    ![ISA Top 下方的 temp 裝置卡片：XFER 1 次、NACK 0](figures/ch5_isatop_device_card.png)

16. **跑情境腳本**：IDE 目前**沒有執行情境腳本的按鈕**（專案樹只列出它）。用命令列，在專案資料夾執行（工具要在 PATH 上，見 10.0）：
    `asmsim board.gen.inc read_temp.asm --env board.gen.env.cfg --scenario read_temp.scn`
    *看到*：三行 `ok` 與最後一行 `scenario: PASS (3 checks, 0 failures)`（完整輸出見 5.4 (5)）。
    最後按 Shift+F5 停止除錯。

這時你的資料夾裡有 `vtemp.acproj`、`board.achw`、`board.gen.inc`、`board.gen.env.cfg`、`read_temp.asm`、`read_temp.scn` 與建置輸出 `out/`（和 `guide/example_ch5/vtemp/` 相同）。做完以後的專案檔全文：

```
# AssemblyCoreIDE project
name = vtemp
source = board.gen.inc
source = read_temp.asm
environment = board.gen.env.cfg
hardware = board.achw
scenario = read_temp.scn
call_model = inline
dataflow = warn
output_dir = out
```

---

## 5.4 方法 B：手寫 `.achw`，用命令列產生、跑、驗證

不用 IDE 也能做出和 5.3 完全相同的檔案。準備一個資料夾，放三個檔：5.3 步驟 10 的 `read_temp.asm`、步驟 11 的 `read_temp.scn`（照抄上面的全文），以及下面的描述檔 `board.achw`。直接用 5.3 做好的資料夾也可以（裡面已經有這三個檔）。以下命令都在這個資料夾裡執行。

**(1) 描述檔** `board.achw`（全文）：

<!-- check: save session=c5 file=board.achw -->
```ini
; AssemblyCore hardware description. Edited with the Hardware Designer (or by hand); `asmhw` generates the .inc and the environment file from it.

[hardware]
name = board

[device temp]
addr = 0x48
index = 0
symbol = DEV_TEMP
kind = virtual
field value = 0x00 s16be scale=0.0625 unit=degC
gen value = fixed value=25

[service SID_TEMP]
id = 1
len = 2
wire = big
```

**(2) 檢查並產生**

<!-- check: run session=c5 rc=0 -->
```
$ asmhw check board.achw
board.achw: ok
$ asmhw gen board.achw
wrote board.gen.inc and board.gen.env.cfg
```
`asmhw check` 除了檢查描述本身，還會把產生的檔案交給真正的組譯器與模擬器跑一次。結束碼：0 正常、1 描述有錯、2 用法／讀寫錯誤。產生的 `board.gen.inc` 與 `board.gen.env.cfg` 和 5.3 步驟 8 的兩個預覽一字不差。

**(3) 組譯**（產生的 `.inc` 要放在程式**前面**；`out` 資料夾不存在時 `asmc` 會自己建立）

<!-- check: run session=c5 rc=0 -->
```
$ asmc board.gen.inc read_temp.asm -o out/read_temp
Main: code 4 bytes, image 14 bytes -> out/read_temp.main.bin
Peri: code 4 bytes, image 11 bytes -> out/read_temp.peri.bin
```

**(4) 執行，看程式讀到什麼**

<!-- check: run session=c5 excerpt rc=0 -->
```
$ asmsim board.gen.inc read_temp.asm --env board.gen.env.cfg --dump --record run.rec
stopped: idle at cycle 74777 - both domains halted or faulted
main.state: halted  instructions=7
main.scratch:  01 90 00 00 00 00 00 00 00 00 00 00 00 00 00 00
peri.state: halted  instructions=3
slot: valid=0 busy=0 overrun=0 service_id=1
slot.payload:  01 90 00 00 00 00 00 00 00 00 00 00 00 00 00 00
...
```
（節錄。）`main.scratch` 的前兩個 byte `01 90` 就是 25 degC：0x0190 ＝ 400，400 × 0.0625 ＝ 25.0。

錄製檔 `run.rec` 記下了 bus 上那一筆交易（`#` 開頭的標頭省略；格式見 5.9）：
<!-- check: run session=c5 file=run.rec ignore="^#" -->
```
26748 temp R 0x00/1 2 ack 01 90 src=sim
```

**(5) 用情境腳本自動檢查**

<!-- check: run session=c5 rc=0 -->
```
$ asmsim board.gen.inc read_temp.asm --env board.gen.env.cfg --scenario read_temp.scn
     stop: idle at cycle 74777 (both domains halted or faulted)
ok   line 3: the result is SID_TEMP
ok   line 4: 25 degC / 0.0625 = 400 = 0x0190, high byte first
ok   line 5: the sensor answered (ACK)
scenario: PASS (3 checks, 0 failures)
```
結束碼 0。

**(6) 改裝置的值，證明程式真的看到變化**

用文字編輯器把 `board.achw` 的 `gen value = fixed value=25` 改成 `gen value = fixed value=-10`，重新產生、再跑：

<!-- check: edit session=c5 file=board.achw replace="gen value = fixed value=25" with="gen value = fixed value=-10" -->
<!-- check: run session=c5 rc=0 -->
```
$ asmhw gen board.achw
wrote board.gen.inc and board.gen.env.cfg
$ asmsim board.gen.inc read_temp.asm --env board.gen.env.cfg --scenario read_temp.scn
     stop: idle at cycle 74777 (both domains halted or faulted)
ok   line 3: the result is SID_TEMP
FAIL line 4: 25 degC / 0.0625 = 400 = 0x0190, high byte first   [scratch[0] == 0x01 && scratch[1] == 0x90 is false]
ok   line 5: the sensor answered (ACK)
scenario: FAIL (3 checks, 1 failures)
$ asmsim board.gen.inc read_temp.asm --env board.gen.env.cfg --dump
...
main.scratch:  FF 60 00 00 00 00 00 00 00 00 00 00 00 00 00 00
...
```
−10 ÷ 0.0625 ＝ −160 ＝ 16 位元的 `0xFF60`，程式讀到的正是 `FF 60`；情境腳本的檢查因此失敗（結束碼 1）。**做完記得改回 `fixed value=25` 再 `asmhw gen board.achw` 一次**，後面的步驟用的是 25 的版本。

在 IDE 裡做同一件事：在設計器裡點那一列 `gen` 的「數值」改成 `fixed value=-10`，F7、F5。記憶體面板的 `scratch` 第一列變成 `FF 60 …`。若 ISA Top 上出現「（硬體已變更：重新開始 Debug 才會套用）」，表示要先停止（Shift+F5）再開始。

**(7) 位址對不上會怎樣**

把 `board.gen.env.cfg` 複製一份叫 `env_wrong_addr.cfg`，只把 `addr = 0x48` 改成 `addr = 0x49`（程式的 DeviceMap 仍是 0x48）。改好後的全文：

<!-- check: save session=c5 file=env_wrong_addr.cfg -->
```ini
; Generated by the AssemblyCore Hardware Designer from board.achw -- do not edit; change the description and generate again.

[device temp]
addr = 0x49
kind = virtual
field value = 0x00 s16be scale=0.0625 unit=degC
gen value = fixed value=25
```

用它代替產生的環境檔執行：
<!-- check: edit session=c5 file=board.achw replace="gen value = fixed value=-10" with="gen value = fixed value=25" -->
<!-- check: run session=c5 before="asmhw gen board.achw" excerpt rc=0 -->
```
$ asmsim board.gen.inc read_temp.asm --env env_wrong_addr.cfg --dump --record wrong_addr.rec
stopped: idle at cycle 74777 - both domains halted or faulted
main.scratch:  00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
slot: valid=0 busy=0 overrun=0 service_id=1
signal peri.error: 1
```
（節錄。）0x48 上沒有裝置 → NACK → `peri.error = 1`，讀到的 buffer 是空的，錄製檔 `wrong_addr.rec` 裡除了 `#` 開頭的標頭**沒有任何交易**（沒有裝置回答就不會被錄）。這是「程式看不到裝置」時最典型的樣子。

---

## 5.5 完整檔案格式

### 5.5.1 硬體描述（`.achw`）裡的 `[device 名稱]`

`[區段 名稱]` 加 `key = value`，`;` 起頭是註解。區段名稱就是環境檔裡的裝置名稱。

| 鍵 | 值 | 預設 | 意思 |
|---|---|---|---|
| `addr` | 0x00～0x7F | （必填；程式內部預設 0x68） | 7 位元 I2C 位址，同一份描述裡不可重複 |
| `index` | 0～7 | 省略＝不在 DeviceMap（會警告） | DeviceMap 項目，不可重複 |
| `symbol` | 識別字 | `DEV_<名稱大寫>` | 程式裡 `EXEC_XFER dev=` 用的名稱 |
| `kind` | `scripted`／`virtual` | `scripted` | 裝置模型 |
| `simulated` | `true`／`false` | `true` | `false`：只產生 `.devmap`，環境檔不產生 `[device]`，模擬器對它回 NACK |
| `sensor` | sensor 定義名稱 | 無 | 用一份 `[sensor]` 定義（5.5.4） |
| `description` | 文字 | 無 | 說明，會帶進產生檔的註解 |
| 其他鍵 | 見 5.5.2／5.5.3 | | 原樣寫進環境檔的 `[device]` |

### 5.5.2 `kind = scripted` 的鍵

```ini
[device imu]
addr = 0x68
reg 0x3A = 0x00, 0x00, 0x01        ; 讀 0x3A 依序回 0x00、0x00、0x01，之後一直是最後一個（模擬 ready 位元）
regseq 0x3B = 1, 2, 3              ; 依序回 1、2、3，然後**循環**
block 0x43 = 0x0A 0x00 0x14 0x00   ; 從 0x43 起連續暫存器的固定值
default = 0x00                     ; 沒列出的暫存器
nack = true                        ; 整個裝置不回 ACK
write_nack = true                  ; 只有寫入不回 ACK
extra_cycles = 100                 ; 每筆交易多花的週期（裝置端延遲）
```

- 值是 0～255；`nack`、`write_nack` 只能 `true`／`false`。
- 每次交易讀到某個暫存器，它的計數器加一（多 byte 讀取每個位址各加一），所以 `reg` 的序列是「第幾次讀這個暫存器」。
- **寫入沒有效果**。

### 5.5.3 `kind = virtual`（虛擬 I2C 模組）的鍵

一份**加了註解的完整範例**（每一行都是合法的鍵；實際用時挑你需要的）：

```ini
[device imu]
kind = virtual
addr = 0x68
default = 0x00                       ; 沒有描述的暫存器讀到的值（預設 0）
init 0x75 = 0x68                     ; 暫存器初值；多個 byte = 從 0x75 起的連續暫存器
readonly 0x75 = 0xFF                 ; 這些位元寫入無效（遮罩）
w1c 0x3A = 0x01                      ; 這些位元寫 1 清除、寫 0 不變（遮罩）
autoinc = true                       ; 多 byte 讀寫時暫存器指標逐 byte 加一（預設 true）；false = 全部讀同一個暫存器
field gyro_x = 0x43 s16be scale=0.00763 offset=0 unit=dps   ; 數值在哪、怎麼編碼
gen gyro_x = sine center=0 amp=500 period=270000 + noise amp=5   ; 數值怎麼隨時間變（多個項目用 " + " 相加）
gen temp = ramp from=20 to=30 time=2700000 hold
gen hum = random min=40 max=60 every=read
gen press = table 0:1000, 27000:1002, 54000:1001
seed = 1                             ; 雜訊與亂數的種子（預設 1），同一個種子每次結果一樣
measure = continuous period=27000 ready=0x3A:0     ; 每 27000 週期取一次樣；有新樣本時 0x3A 的位元 0 = 1，讀一次後清 0
; measure = on_write 0x2C delay=405000 ready=0x00:7 ; 另一種：寫 0x2C 才開始量測，405000 週期後才有新值
fault nack_every = 0                 ; 每第 N 筆交易回 NACK（0 = 不注入）
fault stuck = gyro_x after=1000000   ; 週期 1,000,000 之後數值卡住不動
fault jump = temp at=500000 value=85 for=27000     ; 週期 500,000 起 27,000 週期內數值變成 85（for 省略 = 一直）
extra_cycles = 0                     ; 每筆交易的裝置端延遲（週期）
```

**key 會轉成小寫，所以欄位名稱一律用小寫。**

| key | 意思 |
|---|---|
| `init A = b0 b1 ...` | 暫存器 A 起的初值 |
| `default = v` | 其他暫存器的值（預設 0） |
| `readonly A = mask` | 這些位元寫入無效 |
| `w1c A = mask` | 這些位元寫 1 清除、寫 0 不變；同一個暫存器的其他位元照常寫入 |
| `autoinc = true｜false` | 預設 true |
| `field 名稱 = A 格式 [scale=] [offset=] [unit=]` | 格式：`u8 s8 u16be s16be u16le s16le u24be s24be u24le s24le u32be s32be u32le s32le`（u＝無號、s＝有號、be＝高位元組先、le＝低位元組先）。**暫存器原始值 ＝ round((數值 − offset) ÷ scale)**，超出格式範圍時截斷。scale 預設 1、offset 預設 0 |
| `gen 名稱 = 項目 [+ 項目 ...]` | 欄位的產生器（下表），多個項目相加；` + ` 前後要有空白 |
| `seed = n` | 預設 1 |
| `measure = continuous [period=N] [ready=A:位元]` | 每 N 週期取一次樣（省略 period＝每個週期） |
| `measure = on_write A [delay=N] [ready=A:位元]` | 寫到暫存器 A 才開始量測，N 週期後才有新值；新值出來前讀到上一次的值；第一次量測完成前讀到暫存器本來的內容 |
| `fault nack_every = N` | 每第 N 筆交易不回 ACK |
| `fault stuck = 欄位 after=T` | 週期 T 之後數值停在週期 T 的值 |
| `fault jump = 欄位 at=T value=V [for=D]` | 週期 T 起（D 個週期）數值變成 V |
| `extra_cycles = n` | 每筆交易的裝置端延遲 |

**產生器**（時間一律是**模擬週期**，不是電腦時間）：

| 產生器 | 參數 | 值 |
|---|---|---|
| `fixed` | `value=` | 固定值 |
| `ramp` | `from= to= time=` ＋ `hold`（預設）或 `repeat` | 線性變化，到終點後停住或重來 |
| `sine` | `amp= period=` ［`center=` `phase=`］ | center + amp × sin(2π (t + phase) ÷ period) |
| `noise` | `amp=` ［`dist=uniform｜normal`］ | 每個樣本一個擾動：均勻 ±amp，或常態（標準差 amp） |
| `random` | `min= max=` ［`every=sample｜read｜N`］ | min～max 的亂數；`sample`（預設）每個樣本換一次、`read` 每讀一次換、`N` 每 N 週期換 |
| `table` | `t:v, t:v, ...` ［最後加 `step`］ | 依週期內插（`step` 則保持到下一點）；第一點之前用第一個值，最後一點之後用最後一個值 |

其他重點：

- **可重現**：斜坡、正弦、表格只看取樣時間；雜訊、亂數由「種子＋樣本編號」算出；所以同一個程式每次跑結果都一樣，倒轉後重跑也一樣。
- **沒有暫存器位址的寫入**把那個 byte 當成暫存器指標；之後沒有位址的讀取從指標接著讀。
- 從 CSV 檔讀數值**還沒做**，請用 `table`。
- 產生器可能超出欄位格式時，`asmhw check`／設計器會警告（數值會被截斷）。
- 週期與實際時間的換算取決於模擬器的時脈參數 `clock.cpu_hz`（預設 27 MHz：27,000,000 週期＝1 秒），見第 7 章 7.7。

### 5.5.4 Sensor 定義（`[sensor 名稱]`）與 `sensor =`

一份定義可以給好幾個裝置用：

| 鍵 | 意思 |
|---|---|
| `type` | 類型（自由文字，必填；設計器有常用清單：陀螺儀、加速度計、溫度、濕度、氣壓、光照、距離、磁力計） |
| `unit` | 輸出單位（不可有空白）；欄位沒寫 `unit=` 時用它 |
| `addr` | 預設 7 位元位址：設計器裡裝置選這份定義時帶入 |
| `id = 暫存器:值` | 識別暫存器（WHO_AM_I）與讀到的值 |
| `field`、`gen` | 同 5.5.3 |
| `measure`、`init A`、`readonly A`、`w1c A`、`default`、`autoinc`、`seed` | 虛擬模組的其他預設值 |
| `description` | 說明 |

裝置寫 `sensor = 名稱` 時：

- `kind = virtual`：產生環境檔時把定義的鍵展開進 `[device]`（識別暫存器變成 `init`）；**裝置自己寫的同名鍵優先**。
- 每個選了定義的裝置，在產生的 `.inc` 得到暫存器名稱 `.equ 裝置_欄位 = 暫存器`（大寫），程式可以寫 `ext=[TEMP_TEMP]` 而不是 `ext=[0x00]`。
- `kind = scripted`：不展開，定義只用於暫存器名稱。

實際例子：一個資料夾 `sensor_def`（完成品在 `guide/example_ch5/sensor_def/`），描述檔裡放一份 TMP102 的定義（和 `lib/sensors/TMP102.achw` 的內容相同），裝置用它，但自己的 `gen temp = fixed value=25` 蓋掉定義的斜坡。`board.achw` 全文：

<!-- check: save session=c5 cd=sensor_def file=board.achw -->
```ini
[hardware]
name = board

[device temp]
addr = 0x48
index = 0
symbol = DEV_TEMP
kind = virtual
sensor = TMP102
gen temp = fixed value=25

[service SID_TEMP]
id = 1
len = 2
wire = big

[sensor TMP102]
description = TI TMP102 temperature sensor: 12-bit value left-justified in 16 bits, 0.0625 degC per step, 4 conversions per second. The virtual module addresses bytes, so the temperature takes 0x00..0x01 and the configuration register is not modelled
type = 溫度
unit = degC
addr = 0x48
field temp = 0x00 s16be scale=0.00390625
gen temp = ramp from=20 to=30 time=27000000 hold + noise amp=0.05
measure = continuous period=6750000
```

另外兩個檔：`read_temp.asm` 和 5.3 步驟 10 的全文一樣，只有 Peri 那一行的 `ext=[0x00]` 改成 `ext=[TEMP_TEMP]`（用定義產生的暫存器名稱）：

```asm
    EXEC_XFER READ dev=DEV_TEMP, len=2, ptr=0, ext=[TEMP_TEMP]   ; read registers 0x00..0x01 of the sensor
```

`read_temp.scn`（全文；第 4 行改成檢查 25 ÷ 0.00390625 ＝ 6400 ＝ `0x1900`）：

<!-- check: save session=c5 file=read_temp.scn -->
```
; scenario for the chapter 5 example: run until both sides stop, then check what Main got
run idle max 1000000
expect slot.service_id == 1 :: the result is SID_TEMP
expect scratch[0] == 0x19 && scratch[1] == 0x00 :: 25 degC / 0.00390625 = 6400 = 0x1900
expect peri.error == 0 :: the sensor answered (ACK)
```

在 `sensor_def` 資料夾執行（產生的檔案註解行省略）：
<!-- check: edit session=c5 file=read_temp.asm from=../vtemp/read_temp.asm replace="ext=[0x00]" with="ext=[TEMP_TEMP]" -->
<!-- check: run session=c5 rc=0 -->
```
$ asmhw check board.achw
board.achw: ok
$ asmhw gen board.achw
wrote board.gen.inc and board.gen.env.cfg
```
`board.gen.inc`：
<!-- check: run session=c5 file=board.gen.inc ignore="^(;|\s*$)" -->
```
.service SID_TEMP = 1, len=2, big
.devmap 0, I2C, 0x48, DEV_TEMP
.equ TEMP_TEMP = 0x00    ; temp: TMP102
```
`board.gen.env.cfg`（`gen` 是裝置自己的，其他從定義展開）：
<!-- check: run session=c5 file=board.gen.env.cfg ignore="^(;|\s*$)" -->
```
[device temp]
addr = 0x48
kind = virtual
measure = continuous period=6750000
field temp = 0x00 s16be scale=0.00390625 unit=degC
gen temp = fixed value=25
```
執行情境腳本：
<!-- check: run session=c5 rc=0 -->
```
$ asmsim board.gen.inc read_temp.asm --env board.gen.env.cfg --scenario read_temp.scn
     stop: idle at cycle 74777 (both domains halted or faulted)
ok   line 3: the result is SID_TEMP
ok   line 4: 25 degC / 0.00390625 = 6400 = 0x1900
ok   line 5: the sensor answered (ACK)
scenario: PASS (3 checks, 0 failures)
```

**在設計器裡用定義**：「新增」→「從檔案匯入 Sensor 定義...」選 `lib\sensors\TMP102.achw`（或任何含 `[sensor]` 區段的 `.achw`，例如上面這個 `board.achw`；同名的定義會先問再取代）；然後在裝置表單的「Sensor 定義」下拉選 `TMP102`，位址欄自動帶入定義的 `0x48`。自己做定義：「新增」→「Sensor 定義」，預設名稱 `NEW_SENSOR`、類型「溫度」、一個欄位 `value`（`u16be`）；Sensor 定義頁可以匯出到 `lib/sensors`（寫出 `<名稱>.achw` 與 `<名稱>.inc`）。

### 5.5.5 方法 C：不經過描述，直接手寫

環境檔的 `[device]` 區段和 5.5.2／5.5.3 一樣；程式這一邊自己寫：

```asm
.devmap 0, I2C, 0x48, DEV_TEMP       ; DeviceMap 項目 0 = I2C 0x48
.service SID_TEMP = 1, len=2, big
```
兩邊位址不一致時，模擬器就是回 NACK（5.4 (7)）。已經有這種手寫檔案的專案，可以用「檔案 → 硬體 → 接手既有的定義(&A)...」或 `asmhw import --inc defs.inc --env env.cfg -o board.achw` 轉成描述。

---

## 5.6 能不能自己做一種新的裝置模型？

分兩種情況：

- **新的 sensor（暫存器表不同）**：**不用寫程式**。`virtual` 本身就是通用的暫存器表裝置：用 `field`／`gen`／`init`／`readonly`／`w1c`／`measure` 描述任何「暫存器裡放數值」的 sensor，存成 `[sensor]` 定義重複使用（5.5.4）。
- **新的行為**（例如資料帶 CRC、需要特殊協定）：不能只靠設定檔，要修改並重新建置模擬器的 C++ 原始碼（開發用，需要原始碼與建置環境）。開發者的說明在 `docs/EXTENDING.md`「模擬器」表的「新的 I2C 裝置行為」一列。新加的種類會出現在設計器的「種類」下拉清單，但暫存器表的「類型」只提供 `scripted` 與 `virtual` 兩組。
- 例子：`sample/19_hdc1080_humidity` 的說明提到原本規劃用 SHT31，但 SHT31 的資料帶 CRC，虛擬模組做不到，所以改用 HDC1080。
- SPI 等非 I2C 的 bus **尚未實作**。

---

## 5.7 讓數值動起來

5.3、5.4 的裝置一直回同一個值。本節與 5.8 換一個比較完整、會反覆讀 sensor 的程式來試各種產生器與錯誤：範例 `sample/18_tmp102_temperature`（TMP102 溫度 sensor；Peri 大約每 270,000 週期讀一次溫度並發佈，Main 換算後寫進 CSR）。

### 5.7.1 準備：複製範例 18，認識三個檔

把範例 18 整個資料夾複製成你自己的資料夾 `models`，之後都在 `models` 裡操作（範例的位置與「先複製再用」的原因見 10.0.2）。Rocky Linux：

<!-- check: run session=c5m copy=sample/18_tmp102_temperature cd=sample/18_tmp102_temperature skiplines=2 -->
```
$ cp -r /usr/lib64/assemblycore-ide/sample/18_tmp102_temperature models
$ cd models
$ ls
18_tmp102_temperature.acproj
README.md
board.achw
board.gen.env.cfg
board.gen.inc
tmp102.asm
tmp102.scn
```

Windows（cmd）：`xcopy /E /I <發佈資料夾>\sample\18_tmp102_temperature models`，再 `cd models`。

本節用到其中三個檔。它們都是範例原本就有的，下面列出全文，讓你知道每一個名稱從哪裡來（不用改）：

**`tmp102.asm`**（程式）：

<!-- check: run session=c5m file=tmp102.asm -->
```asm
; 18_tmp102_temperature - pattern P-A (docs/EDGE_SENSORS.md 4): a sensor that measures continuously; Peri reads its data register now and then.
; The TMP102 is a virtual I2C module made from the sensor definition in board.achw (copied from lib/sensors/TMP102.achw); the device
; replaces the definition's generator with a fixed 25 degC, so the result can be checked by hand:
;   register = 25 / 0.00390625 = 6400 = 0x1900 (12-bit value left-justified, high byte first)  ->  >> 4 = 400 = 0x0190  (400 x 0.0625 = 25.0 degC)
; Every name below (DEV_TMP102, TMP102_TEMP, SID_TEMP_RAW, TEMP_Q4_L, PERI_CTRL ...) comes from board.achw.

.main
start:
    BR.COND PERI_RESULT_VALID, dispatch
    JMP     start

dispatch:                                   ; which service? (BR does not compare ids: ALU does)
    MOV PERI_RESULT_META[0..1] -> ALU_OPA
    MOV CONST(SID_TEMP_RAW) -> MAIN_SCRATCHPAD[20..21]
    MOV MAIN_SCRATCHPAD[20..21] -> ALU_OPB
    ALU CMP.EQ unsigned
    BR.COND ALU_CMP_TRUE, handle_temp
    JMP     unknown_service

handle_temp:
    MOV PERI_RESULT_SLOT[0..1]  -> MAIN_SCRATCHPAD[0..1]      ; consume: temp_hi temp_lo (the order on the bus)
    MOV MAIN_SCRATCHPAD[1..1]   -> MAIN_SCRATCHPAD[8..8]      ; high byte first on the bus, ALU operands are little-endian:
    MOV MAIN_SCRATCHPAD[0..0]   -> MAIN_SCRATCHPAD[9..9]      ; swap into scratch[8..9]
    MOV MAIN_SCRATCHPAD[8..9]   -> ALU_OPA                    ; 0x1900
    ALU SHR 4 signed                                          ; the 12-bit value: 0x0190 = 400 steps of 0.0625 degC (signed: below 0 degC stays negative)
    MOV ALU_OUT[0..1]           -> MAIN_SCRATCHPAD[10..11]
    EXEC_CSR WRITE_SP TEMP_Q4_L, len=2, ptr=10                ; TEMP_Q4_L = 0x90, TEMP_Q4_H = 0x01
    JMP     start

unknown_service:                            ; the unknown-id path must be explicit (spec 12.7)
    MOV PERI_RESULT_SLOT[0..0] -> MAIN_SCRATCHPAD[12..12]     ; consume and drop
    JMP     start

.peri
service_start:
    EXEC_CSR SET8 PERI_CTRL, PERI_RESET                       ; clear the latches of the previous service
    EXEC_XFER READ dev=DEV_TMP102, len=2, ptr=0, ext=[TMP102_TEMP]   ; the temperature register, 2 bytes
    EXEC_PUB service=SID_TEMP_RAW, src=0, len=2
    EXEC_CSR SET8 PERI_CTRL, PERI_DONE
    EXEC_CSR WRITE8 PERI_TPER, 0xFF                           ; then rest about 4.85 ms (0xFFFF ticks of 13.5 MHz) before the next reading
    EXEC_CSR WRITE8 PERI_TPER_H, 0xFF
    EXEC_CSR SET8 PERI_CTRL, PERI_TIMER_START
rest:
    BR.IF_TIMER_NOT_DONE rest
    JMP service_start
```

**`board.gen.inc`**（組譯器定義，由範例的 `board.achw` 產生：CSR 位址、服務、DeviceMap、暫存器名稱）：

<!-- check: run session=c5m file=board.gen.inc -->
```
; Generated by the AssemblyCore Hardware Designer from board.achw -- do not edit; change the description and generate again.
; Hardware: tmp102_board

.equ POLL_CLEAR_W1P = 0x01
.equ POLL_ARM_W1P = 0x02
.equ PERI_DONE = 0x01
.equ PERI_ERROR_SET = 0x02
.equ PERI_TIMER_START = 0x08
.equ PERI_RESET = 0x04    ; clear poll / error / done latches at the start of a service (spec 13.2)

.csr POLL_MASK = 0x300
.csr POLL_CTRL = 0x301
.csr PERI_CTRL = 0x302
.csr PERI_TPER = 0x310    ; timer period, 2 bytes (low, high)
.csr PERI_TPER_H = 0x311
.csr TEMP_Q4_L = 0x130    ; temperature in 0.0625 degC steps (low byte)
.csr TEMP_Q4_H = 0x131

; which CSR bits start / clear the timer and arm / clear the poll evaluator (lets the assembler check the flows)
.csrbit POLL_CTRL[0] = poll_clear
.csrbit POLL_CTRL[1] = poll_arm
.csrbit PERI_CTRL[3] = timer_start

.service SID_TEMP_RAW = 1, len=2, big    ; TMP102 temperature register: hi lo (12-bit value left-justified)

; DeviceMap: the physical endpoints EXEC_XFER dev=... selects
.devmap 0, I2C, 0x48, DEV_TMP102    ; virtual I2C module made from the sensor definition TMP102

; sensor registers: DEVICE_FIELD = register (from the [sensor] definitions)
.equ TMP102_TEMP = 0x00    ; tmp102: TMP102
```

**`board.gen.env.cfg`**（模擬器環境檔，同樣由 `board.achw` 產生）。本節的每一個 `env_*.cfg` 都**從這個檔複製出來**：

<!-- check: run session=c5m file=board.gen.env.cfg -->
```ini
; Generated by the AssemblyCore Hardware Designer from board.achw -- do not edit; change the description and generate again.

[sim]
tie_order = main peri

[csr POLL_MASK]
addr = 0x300
kind = value
bind = poll_mask

[csr POLL_CTRL]
addr = 0x301
kind = action
bit0 = poll_clear
bit1 = poll_arm

[csr PERI_CTRL]
addr = 0x302
kind = action
bit0 = done_set
bit1 = error_set
bit2 = service_reset
bit3 = timer_start

[csr PERI_TPER]
addr = 0x310
kind = value
bind = timer_period
bytes = 2

[csr TEMP_Q4_L]
addr = 0x130
kind = ram

[csr TEMP_Q4_H]
addr = 0x131
kind = ram

[device tmp102]
addr = 0x48
kind = virtual
measure = continuous period=6750000
field temp = 0x00 s16be scale=0.00390625 unit=degC
gen temp = fixed value=25
```

它有三部分：

| 區段 | 作用 |
|---|---|
| `[sim]` 的 `tie_order = main peri` | 同一個週期兩邊都能動時 Main 先（見 7.1.1） |
| 五個 `[csr …]` 區段 | 程式寫的 CSR 在模擬器裡做什麼：`PERI_TPER` 設定 Peri 計時器的週期、`PERI_CTRL` 的位元 3 啟動計時器、`POLL_*` 是輪詢、`TEMP_Q4_L/H` 是 Main 寫結果的一般記憶體 |
| 最後的 `[device tmp102]` | 虛擬 sensor 本身 |

**本節只改最後的 `[device tmp102]` 區段，前面的 `[sim]` 與五個 `[csr]` 區段一定要原樣留著。** 如果你自己從頭打一個只有 `[device]` 的環境檔，Peri 寫 `PERI_TPER`／`PERI_CTRL` 只會寫進一般記憶體、計時器不會啟動，Peri 就一直停在 `rest` 迴圈：1,200,000 週期內只讀一次 sensor（下面的 5 筆交易變成 1 筆），5.8.1 的 `--until "peri.error"` 也永遠停不下來。

先用沒改過的環境檔跑一次當作對照：每筆讀到的都是 `19 00`（25 度）：

<!-- check: run session=c5m rc=0 -->
```
$ asmsim board.gen.inc tmp102.asm --env board.gen.env.cfg --cycles 1200000 --record fixed.rec
stopped: cycle limit at cycle 1200000
$ cat fixed.rec
# AssemblyCore recording (docs/SIM.md 4e): the transactions the I2C devices answered, in order.
# <cycle> <device> R|W <reg>/<addrLen> <len> ack|nack [bytes ...] [src=<what answered>]
#! version = 1
#! by = asmsim
#! program = tmp102.asm
#! device = tmp102 addr=0x48 kind=virtual
40729 tmp102 R 0x00/1 2 ack 19 00 src=sim
310630 tmp102 R 0x00/1 2 ack 19 00 src=sim
580531 tmp102 R 0x00/1 2 ack 19 00 src=sim
850432 tmp102 R 0x00/1 2 ack 19 00 src=sim
1120333 tmp102 R 0x00/1 2 ack 19 00 src=sim
```
`#` 開頭的是標頭（5.9）；之後每一行是一筆交易：週期、裝置、讀（R）暫存器 0x00、2 個 byte、ACK、讀到的 byte。`0x1900` ＝ 6400，6400 × 0.00390625 ＝ 25 度。以下的錄製檔都省略標頭。

### 5.7.2 一段時間後換值（`table`）

把 `board.gen.env.cfg` 複製成 `env_table.cfg`（Linux `cp board.gen.env.cfg env_table.cfg`，Windows `copy board.gen.env.cfg env_table.cfg`），用文字編輯器把檔案最後的 `[device tmp102]` 區段改成下面這樣——改了兩行：取樣週期改成 27000、產生器改成「週期 500,000 起變成 30 度」；其他區段不動：

<!-- check: edit session=c5m file=env_table.cfg from=board.gen.env.cfg replace="measure = continuous period=6750000" with="measure = continuous period=27000" -->
<!-- check: edit session=c5m file=env_table.cfg replace="gen temp = fixed value=25" with="gen temp = table 0:25, 500000:30 step" -->
<!-- check: run session=c5m file=env_table.cfg excerpt -->
```ini
[device tmp102]
addr = 0x48
kind = virtual
measure = continuous period=27000
field temp = 0x00 s16be scale=0.00390625 unit=degC
gen temp = table 0:25, 500000:30 step
```

執行（只換 `--env` 與 `--record` 的檔名）：

<!-- check: run session=c5m ignore="^#" rc=0 -->
```
$ asmsim board.gen.inc tmp102.asm --env env_table.cfg --cycles 1200000 --record table.rec
stopped: cycle limit at cycle 1200000
$ cat table.rec        （# 開頭的標頭省略）
40729 tmp102 R 0x00/1 2 ack 19 00 src=sim
310630 tmp102 R 0x00/1 2 ack 19 00 src=sim
580531 tmp102 R 0x00/1 2 ack 1E 00 src=sim
850432 tmp102 R 0x00/1 2 ack 1E 00 src=sim
1120333 tmp102 R 0x00/1 2 ack 1E 00 src=sim
```
`0x1900` ＝ 25 度，`0x1E00` ＝ 7680 × 0.00390625 ＝ 30 度：週期 500,000 之後的讀取看到新值。

**為什麼要改 `measure`**：原本的 `period=6750000` 表示每 675 萬週期才取一次樣，模擬 120 萬週期內數值根本不會更新，產生器怎麼變都讀到 `19 00`。

### 5.7.3 連續變化（`sine`）

再複製一份 `env_sine.cfg`，最後的 `[device tmp102]` 區段改成（取樣週期 27000、正弦產生器、加一行 `seed`）：

<!-- check: edit session=c5m file=env_sine.cfg from=board.gen.env.cfg replace="measure = continuous period=6750000" with="measure = continuous period=27000" -->
<!-- check: edit session=c5m file=env_sine.cfg replace="gen temp = fixed value=25" with="gen temp = sine center=25 amp=5 period=1350000" -->
<!-- check: edit session=c5m file=env_sine.cfg insert-after=44 text="seed = 7" -->
<!-- check: run session=c5m file=env_sine.cfg excerpt -->
```ini
[device tmp102]
addr = 0x48
kind = virtual
measure = continuous period=27000
field temp = 0x00 s16be scale=0.00390625 unit=degC
gen temp = sine center=25 amp=5 period=1350000
seed = 7
```

執行：

<!-- check: run session=c5m ignore="^#" rc=0 -->
```
$ asmsim board.gen.inc tmp102.asm --env env_sine.cfg --cycles 1200000 --record sine.rec
stopped: cycle limit at cycle 1200000
$ cat sine.rec        （# 開頭的標頭省略）
40729 tmp102 R 0x00/1 2 ack 19 A0 src=sim
310630 tmp102 R 0x00/1 2 ack 1D E9 src=sim
580531 tmp102 R 0x00/1 2 ack 1B 69 src=sim
850432 tmp102 R 0x00/1 2 ack 15 94 src=sim
1120333 tmp102 R 0x00/1 2 ack 14 7A src=sim
```
換算：25.63、29.91、27.41、21.58、20.48 度，在 20～30 之間擺動。

### 5.7.4 改用 scripted 模型

`env_scripted.cfg` 把同一個裝置換成 scripted：讀 0x00 依序循環回 `0x19, 0x1A`，0x01 固定 `0x00`。複製 `board.gen.env.cfg`，把最後的 `[device tmp102]` 區段**整段**換成：

<!-- check: edit session=c5m file=env_scripted.cfg from=board.gen.env.cfg line=41 text="kind = scripted" -->
<!-- check: edit session=c5m file=env_scripted.cfg line=42 text="regseq 0x00 = 0x19, 0x1A" -->
<!-- check: edit session=c5m file=env_scripted.cfg line=43 text="reg 0x01 = 0x00" -->
<!-- check: edit session=c5m file=env_scripted.cfg delete=44 -->
<!-- check: run session=c5m file=env_scripted.cfg excerpt -->
```ini
[device tmp102]
addr = 0x48
kind = scripted
regseq 0x00 = 0x19, 0x1A
reg 0x01 = 0x00
```

（scripted 裝置沒有 `measure`、`field`、`gen`，那三行要刪掉。）執行：

<!-- check: run session=c5m ignore="^#" rc=0 -->
```
$ asmsim board.gen.inc tmp102.asm --env env_scripted.cfg --cycles 1200000 --record scripted.rec
stopped: cycle limit at cycle 1200000
$ cat scripted.rec        （# 開頭的標頭省略）
40729 tmp102 R 0x00/1 2 ack 19 00 src=sim
310630 tmp102 R 0x00/1 2 ack 1A 00 src=sim
580531 tmp102 R 0x00/1 2 ack 19 00 src=sim
850432 tmp102 R 0x00/1 2 ack 1A 00 src=sim
1120333 tmp102 R 0x00/1 2 ack 19 00 src=sim
```

---

## 5.8 錯誤、NACK 與延遲注入

Peri 程式要能處理「sensor 沒回應」。有六種注入方式：

| 方式 | 寫在哪 | 效果 |
|---|---|---|
| `fault nack_every = N` | 虛擬裝置的鍵 | 每第 N 筆交易 NACK，一直持續 |
| `nack = true`／`write_nack = true` | scripted 裝置的鍵 | 永遠 NACK／寫入 NACK |
| `[inject]` 區段：`at 週期 = nack addr=0x48 count=K`（或 `dev=DeviceMap 項目`） | 環境檔（設計器「模擬器環境」） | 指定週期起，該位址接下來 K 筆交易 NACK |
| 情境腳本 `inject at 週期 nack addr=0x48 count=K`（或 `inject in 週期數 …`） | `.scn` | 同上，只在這次情境 |
| `extra_cycles = n` | 裝置的鍵 | 每筆交易多 n 週期（慢的 sensor） |
| `fault stuck`／`fault jump` | 虛擬裝置的鍵 | 數值卡住／跳到異常值（不是 NACK，是「錯的值」） |

NACK 時：交易以 NACK 結束，設 `peri.error`，`PERI_RX_BUF` 不變，指令照常結束（不會 fault）。

### 5.8.1 實測：`fault nack_every = 3`

在 `models` 資料夾複製 `board.gen.env.cfg` 成 `env_nack.cfg`，在最後的 `[device tmp102]` 區段**最後加一行** `fault nack_every = 3`。區段變成：

<!-- check: edit session=c5m file=env_nack.cfg from=board.gen.env.cfg insert-after=44 text="fault nack_every = 3" -->
<!-- check: run session=c5m file=env_nack.cfg excerpt -->
```ini
[device tmp102]
addr = 0x48
kind = virtual
measure = continuous period=6750000
field temp = 0x00 s16be scale=0.00390625 unit=degC
gen temp = fixed value=25
fault nack_every = 3
```

執行：

<!-- check: run session=c5m ignore="^#" rc=0 -->
```
$ asmsim board.gen.inc tmp102.asm --env env_nack.cfg --cycles 1200000 --record nack.rec
stopped: cycle limit at cycle 1200000
$ cat nack.rec        （# 開頭的標頭省略）
40729 tmp102 R 0x00/1 2 ack 19 00 src=sim
310630 tmp102 R 0x00/1 2 ack 19 00 src=sim
580531 tmp102 R 0x00/1 2 nack src=sim
850432 tmp102 R 0x00/1 2 ack 19 00 src=sim
1120333 tmp102 R 0x00/1 2 ack 19 00 src=sim
```
第 3 筆 NACK。要停在出錯的那一刻：
<!-- check: run session=c5m rc=0 -->
```
$ asmsim board.gen.inc tmp102.asm --env env_nack.cfg --until "peri.error"
stopped: condition at cycle 580531 - until peri.error
```

### 5.8.2 實測：`[inject]` 與情境腳本的 `inject`

**環境檔的 `[inject]`**：再複製一份 `env_inject.cfg`，`[device tmp102]` 區段不動，在**檔案最後**加一個空行和兩行。檔案的最後幾行變成：

<!-- check: edit session=c5m file=env_inject.cfg from=board.gen.env.cfg insert-after=44 text="" -->
<!-- check: edit session=c5m file=env_inject.cfg insert-after=45 text="[inject]" -->
<!-- check: edit session=c5m file=env_inject.cfg insert-after=46 text="at 300000 = nack addr=0x48 count=1" -->
<!-- check: run session=c5m file=env_inject.cfg excerpt -->
```ini
[device tmp102]
addr = 0x48
kind = virtual
measure = continuous period=6750000
field temp = 0x00 s16be scale=0.00390625 unit=degC
gen temp = fixed value=25

[inject]
at 300000 = nack addr=0x48 count=1
```

意思：從週期 300,000 起，位址 0x48 的下一筆交易回 NACK。錄製檔**少了 310630 那一筆**（注入的 NACK 不是裝置回答的，所以不錄）：

<!-- check: run session=c5m ignore="^#" rc=0 -->
```
$ asmsim board.gen.inc tmp102.asm --env env_inject.cfg --cycles 1200000 --record inject.rec
stopped: cycle limit at cycle 1200000
$ cat inject.rec        （# 開頭的標頭省略）
40729 tmp102 R 0x00/1 2 ack 19 00 src=sim
580531 tmp102 R 0x00/1 2 ack 19 00 src=sim
850432 tmp102 R 0x00/1 2 ack 19 00 src=sim
1120333 tmp102 R 0x00/1 2 ack 19 00 src=sim
$ asmsim board.gen.inc tmp102.asm --env env_inject.cfg --until "peri.error"
stopped: condition at cycle 310630 - until peri.error
```

**情境腳本的 `inject`**：回到 5.3／5.4 的 `vtemp` 資料夾，新增一個情境腳本 `read_temp_nack.scn`（全文），讓同一個程式第一次讀取就失敗：

<!-- check: save session=c5 cd=vtemp file=read_temp_nack.scn -->
```
; the same program, but the sensor does not answer its first transaction
inject at 0 nack addr=0x48 count=1
run idle max 1000000
expect peri.error == 1 :: Peri saw the NACK
expect scratch[0] == 0 && scratch[1] == 0 :: nothing new was read (PERI_RX_BUF unchanged)
```

執行：

<!-- check: run session=c5 rc=0 -->
```
$ asmsim board.gen.inc read_temp.asm --env board.gen.env.cfg --scenario read_temp_nack.scn
     stop: idle at cycle 74777 (both domains halted or faulted)
ok   line 4: Peri saw the NACK
ok   line 5: nothing new was read (PERI_RX_BUF unchanged)
scenario: PASS (2 checks, 0 failures)
```
注意這個簡單的程式**沒有檢查錯誤**，照樣把空的 buffer 發佈給 Main——這正是注入要幫你抓的問題。

**`inject at` 與 `inject in`**：`at 週期` 是**絕對**週期（從模擬開始算），`in 週期數` 是**從現在起**再過幾個週期（＝目前的週期＋週期數）。情境腳本一開始的「現在」就是週期 0，所以上面的 `inject at 0` 和第 3 章 3.5 用的 `inject in 0` 效果相同；寫在某個 `run …` 之後時就不同了：`inject in 0` 是「從停下的這一刻起」，`inject at 300000` 永遠是週期 300,000。要「從某一個步驟之後算」用 `in`，要「固定在第幾個週期」用 `at`。環境檔的 `[inject]` 只有 `at`。

### 5.8.3 實測：裝置延遲 `extra_cycles`

還是在 `vtemp` 資料夾。把 `board.gen.env.cfg` 複製成 `env_slow.cfg`，在 `[device temp]` 區段最後加一行 `extra_cycles = 500000`。全文：

<!-- check: save session=c5 file=env_slow.cfg -->
```ini
; Generated by the AssemblyCore Hardware Designer from board.achw -- do not edit; change the description and generate again.

[device temp]
addr = 0x48
kind = virtual
field value = 0x00 s16be scale=0.0625 unit=degC
gen value = fixed value=25
extra_cycles = 500000
```

執行：

<!-- check: run session=c5 excerpt rc=0 -->
```
$ asmsim board.gen.inc read_temp.asm --env env_slow.cfg --dump --record slow.rec
stopped: idle at cycle 569689 - both domains halted or faulted
main.scratch:  01 90 00 00 00 00 00 00 00 00 00 00 00 00 00 00
```
（節錄。）值一樣是 `01 90`，但整個程式從 74,777 週期拖到 569,689 週期才結束。延遲小的時候（試過 5000）結束週期不一定變，因為 Main 等待迴圈本身的取指令時間就比它長。

---

## 5.9 看 bus 上發生了什麼

| 工具 | 怎麼開 | 看到 |
|---|---|---|
| 錄製檔 | `asmsim --record FILE`；IDE 即時轉送時自動（第 6 章） | 每筆**裝置回答過的**交易：`<週期> <裝置> R｜W <暫存器>/<位址長度> <長度> ack｜nack [byte…] [src=來源]` |
| 事件 CSV | `asmsim --events FILE` | 每個事件一列，含指令發出（`issue`）、bus 交易（`bus`，例如 `i2c.read`）、取指令（`eeprom.fetch`） |
| 指令追蹤 | `asmsim --trace FILE` | 兩個 domain 每條指令 |
| VCD | `asmsim --vcd FILE` | GTKWave 波形 |
| 結束狀態 | `asmsim --dump` | `main.scratch`、`slot`、`peri.rx`、訊號 `peri.error`… |
| ISA Top 裝置卡片 | IDE 除錯中（7.14） | 每個 `[device]` 一張：來源（「虛擬」、轉接器名稱、重播檔）、「XFER N 次   NACK M」、最近一筆交易、每個欄位「如果在這個週期讀取，會得到的值」；點卡片在硬體設計器中顯示該裝置 |

錄製檔開頭有標頭，例如：
```
# AssemblyCore recording (docs/SIM.md 4e): the transactions the I2C devices answered, in order.
# <cycle> <device> R|W <reg>/<addrLen> <len> ack|nack [bytes ...] [src=<what answered>]
#! version = 1
#! by = asmsim
```

事件 CSV 裡一次讀取長這樣（`sample/18` 的程式，`--events`）：
<!-- check: run copy=sample cd=sample/18_tmp102_temperature cmd="asmsim board.gen.inc tmp102.asm --env board.gen.env.cfg --cycles 100000 --events run.csv" file=run.csv excerpt -->
```
37689,peri,issue,2,"EXEC_XFER READ dev=DEV_TMP102, len=2, ptr=0, ext=[TMP102_TEMP]",...
40729,peri,bus,4,"i2c.read","",72,1,2
```
（72 ＝ 0x48。）

**「掃描 bus」只對真實轉接器有效**：硬體設計器的「掃描匯流排」是對 CH341 連線上的真 bus 掃描（第 6 章），不會列出虛擬裝置。要確認虛擬裝置「在」，看三件事：產生的環境檔有那個 `[device]`、`.devmap` 位址和它相同、執行後卡片的 XFER 次數增加而 NACK 是 0（或錄製檔有 `ack` 的那一行）。

---

## 5.10 現成的範例

| 範例 | 看什麼 |
|---|---|
| `sample/02_imu_gyro` | 完整 Main＋Peri 流程：Poll、讀狀態、讀 6 byte 陀螺儀資料、發佈 |
| `sample/18_tmp102_temperature` | 連續量測的 sensor，定期讀（本章 `models/` 的來源） |
| `sample/19_hdc1080_humidity` | 先觸發量測、等、再讀（`measure = on_write`） |
| `sample/20_multi_sensor` | 同一條 bus 三顆 sensor，Main 依服務 id 分派 |
| `sample/21_sensor_watch` | 同 20，但產生器會變化，適合在 ISA Top 上看卡片數值動 |
| `sample/23_timing_watch` | 以 21 為基礎加上畫面時序與 Main Timer |
| `sample/24_csr_readback` | CSR 讀回（不是 I2C，但常和 sensor 結果一起用） |

---

## 5.11 疑難排解

| 症狀 | 原因與處理 |
|---|---|
| `peri.error` 變 1、讀到全 0 | 位址上沒有裝置：比對 `.devmap` 與 `[device] addr`；裝置是否 `simulated = false`；專案的 `environment =` 是否指到產生的環境檔 |
| 數值一直不變 | `measure = continuous period=N` 的 N 比你跑的週期長；或 `on_write` 的量測沒被觸發 |
| 組譯錯誤「不認得 DEV_…」 | 產生的 `.inc` 沒有排在程式前面（命令列要寫在前面；專案的 sources 要排第一個） |
| 讀到的 byte 順序相反 | `field` 的 `be`／`le` 與程式的假設不同；服務的 `wire` 只影響組譯器檢查 |
| 數值被截斷 | `(數值 − offset) ÷ scale` 超出格式範圍；設計器／`asmhw check` 會警告 |
| 欄位名稱「找不到」 | 欄位名稱要小寫 |

---

## 5.12 本章小結

- 虛擬裝置住在**環境檔**的 `[device 名稱]` 區段；程式用 `.devmap` 的名稱找它，兩邊的 **I2C 位址必須相同**，否則 NACK（`peri.error = 1`）。
- 不要手寫兩邊：寫一份**硬體描述**（`.achw`），用 IDE 的硬體設計器（5.3）或 `asmhw gen`（5.4）產生 `board.gen.inc` 與 `board.gen.env.cfg`；產生的 `.inc` 排在程式前面。
- 兩種裝置模型：`scripted`（讀某暫存器回固定或依序的值）與 `virtual`（`field` 說數值在哪、怎麼編碼，`gen` 說數值怎麼隨模擬週期變，`measure` 說多久取一次樣）。常用的 sensor 寫成 `[sensor]` 定義重複使用（5.5.4）。
- 改產生器或裝置時，**從產生的環境檔複製一份再改 `[device]` 區段**，其他區段（`[sim]`、`[csr …]`）原樣保留（5.7.1）。
- 錯誤注入：`fault nack_every`、`[inject]`、情境腳本的 `inject at／in`、`extra_cycles`、`fault stuck／jump`（5.8）。
- 驗證：IDE 裡看記憶體面板與 ISA Top 的裝置卡片（XFER／NACK 次數）；命令列用 `asmsim --dump`、`--record`、`--scenario`（IDE 沒有執行情境腳本的按鈕）。
