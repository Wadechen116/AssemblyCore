# 第 3 章　完整專案從無到有

本章從一個空的資料夾開始，做出一個**真的能跑**的專案：Peri 定期經 I2C 讀一顆 TMP102 溫度 sensor，把原始讀值經結果槽交給 Main；Main 換算成 0.0625 °C 一格的整數寫進 CSR，再和門檻 30 °C 比較，決定「過熱警報」CSR 是 1 還是 0。

每一步都寫兩種做法：**IDE**（點哪裡、輸入什麼、會看到什麼、為什麼）和**命令列**（同一件事的指令與它真正的輸出）。本章所有指令都實際執行過，輸出原樣貼上；本章完整列出每一個專案檔（程式碼區塊上方的「**檔案 `名稱`**」標出它是哪個檔案；檔名不屬於檔案內容，不要貼進去），所以只看手冊就能做完。完成的專案也放在 `guide/example/temp_alarm/`，內容和本章列出的逐字相同（`guide/check_example.py` 會檢查，見 3.9 節）。`guide/` 資料夾隨安裝提供：Windows 在發佈資料夾的 `guide\`（例如 `D:\Tools\AssemblyCore\guide\`），Rocky Linux 的 RPM 在 `/usr/lib64/assemblycore-ide/guide/`（唯讀；要修改請先複製出來）。

| 角色 | 做什麼 | 用到的硬體 |
|---|---|---|
| Peri | 清除上一輪的 latch → `EXEC_XFER` 從 TMP102 讀 2 byte → 沒有 NACK 才 `EXEC_PUB` → 設 done → 用 Peri Timer 休息約 4.85 ms → 重來 | DeviceMap 第 0 項（I2C 0x48）、`PERI_CTRL`、Peri Timer |
| Main | 等結果槽 → 用 ALU 確認 service id → 取出 2 byte、交換高低位元組、`SHR 4 signed` → 寫 `TEMP_Q4_L/H` → 和 480（30 °C）比較 → 寫 `TEMP_ALARM` | 結果槽、ALU、Const Pool、CSR |
| 模擬的 TMP102 | 虛擬 I2C 模組：25 °C，第 20,000,000 週期起 35 °C，第 40,000,000 週期起 22 °C | `board.achw` 的 `gen temp = table …` |

做完後的資料夾（`out/` 是建置產生的，`.acide/` 是 IDE 自己用的）：

```text
temp_alarm/
├── temp_alarm.acproj      專案檔
├── board.achw             硬體描述（唯一的事實來源）
├── board.gen.inc          ← 由 board.achw 產生：組譯器的定義
├── board.gen.env.cfg      ← 由 board.achw 產生：模擬器的環境
├── app.inc                程式自己的設定（警報門檻），main.asm 用 .include 引入
├── peri.asm               Peri 程式
├── main.asm               Main 程式
├── temp_alarm.scn         情境腳本：自動檢查整條鏈
├── breakpoints.scn        情境腳本：3.6 節的除錯過程
├── .acide/drafts/         IDE 的當機復原資料夾（精靈建立）
└── out/                   建置輸出（F7 之後才有）
```

**本章步驟一覽**（每一步完成時的檢查點寫在括號裡）：

1. 3.1 用精靈建立專案（F7 建置成功）。
2. 3.2 用硬體設計器建立 `board.achw`（「問題」分頁：沒有問題）。
3. 3.3 寫 `peri.asm`、`app.inc`、`main.asm`（0 個錯誤、0 個警告）。
4. 3.4 F7 建置，讀建置摘要（WCET `convert` 52905 週期）。
5. 3.5 情境腳本 `temp_alarm.scn`（`scenario: PASS (14 checks, 0 failures)`）。
6. 3.6 在 Main 和 Peri 各設中斷點、單步（週期 67477、178110、263214）。
7. 3.7 看虛擬 TMP102 的卡片，把溫度改成 31 °C 再改回來（警報 1 → 0）。
8. 3.8 產生、反組譯、驗證 EEPROM 燒錄檔（134 byte，0 differ）。
9. 3.9 （可選）用 `check_example.py` 一次重新檢查全部。

## 3.0　開始之前

**起始狀態**：本章假設 IDE 是第一次執行（沒有設定、沒有「最近的專案」）。如果你的 IDE 用過，結果只有一處不同：3.1 節第 2 頁的「位置：」會預先填入最近一個專案的上一層資料夾，照本章改掉即可。

1. 啟動 AssemblyCoreIDE。第一次啟動會開「歡迎」頁籤（設定 `welcome.show` 預設開啟）。
2. 介面語言：本章用繁體中文的標籤，英文寫在括號裡。語言預設「自動（系統語言）」(Automatic (system language))；系統不是繁體中文時，選 **檢視(&V) → 語言(&L) → 繁體中文**（View → Language → 繁體中文）。切換後整個視窗以新語言重建。
3. 命令列：本章的指令都在專案資料夾裡執行，並假設 `asmc`、`asmsim`、`asmdis`、`asmhw` 在 `PATH` 上（第 10 章 10.0）。Rocky Linux 的 RPM 已經把它們放在 `/usr/bin`，不必設定；Windows 在「命令提示字元」先執行一次下面這行（`D:\Tools\AssemblyCore` 換成你的發佈資料夾），這個視窗之後就能直接打 `asmc`：

<!-- check: skip reason="setup only: the checker runs the tools of --bin-dir" -->
```bat
set PATH=D:\Tools\AssemblyCore;%PATH%
```

   本章的指令照 Linux 的寫法列出（`$ ` 是提示符號，不用輸入）。工具本身的參數在 Windows 完全一樣；少數用到的系統指令（`grep`、`cp`）在出現的地方會說明 Windows 的寫法。`asmc -o out/…` 的輸出資料夾不存在時，`asmc` 會自己建立。

> **重做本章時的資料夾**：成品已經在 `guide/example/temp_alarm/`（位置見本章開頭）。新增專案精靈不接受「已存在且不是空的」資料夾，所以請在**另一個空的位置**照做（本章用 `D:/work`），做完和 `guide/example/temp_alarm/` 比較，內容應該相同。

## 3.1　新增專案：精靈與它建立的資料夾

### IDE

1. **檔案(&F) → 新增專案(&N)…**（File → New Project…，`Ctrl+Shift+N`；歡迎頁的「新增專案...」是同一個精靈）。出現「新增專案」(New Project) 視窗，第 1 頁標題「起點」(Start from)，副標題「選擇一個範本，或複製一個範例專案。」。
2. 清單有兩組：**範本**(Templates)——「最小程式」「Peri 讀取、Main 使用」「硬體事件與 handler」；**範例專案**(Sample projects)——`sample/` 裡的 27 個專案（每個 `.acproj` 一項；`07_errors` 有 4 個）（IDE 旁邊找不到 `sample` 資料夾時，這組只有一行「在 IDE 旁邊找不到範例專案。」）。一開始選的是第一項「最小程式」。
3. 點 **Peri 讀取、Main 使用**（Peri reads, Main uses）。清單下方的說明變成「Peri 讀感測器並發佈數值；Main 取用後處理。」。選它是因為它已經是「Peri 讀、Main 用」的骨架，最接近我們要做的東西。按 **下一個(N) ＞**（Next >）。

![新增專案精靈第 1 頁，選了「Peri 讀取、Main 使用」](figures/wizard_start_from.png)

4. 第 2 頁「名稱與位置」(Name and location)。「專案名稱：」已經自動填了範本的代號 `peri_main`；「位置：」是空的，下面一行提示「請選擇專案要放的資料夾」。
   - 「專案名稱：」改成 `temp_alarm`（只能用英文字母、數字、`_`、`-`、`.`，不能以 `.` 開頭）。
   - 「位置：」輸入 `D:/work`（或按「瀏覽...」選一個資料夾）。
   - 下方立刻顯示「專案資料夾會是：D:/work/temp_alarm」。按 **下一個(N) ＞**。
   - 如果 `D:/work/temp_alarm` 已存在且不是空的，這頁會用紅字顯示 `The folder 'D:/work/temp_alarm' exists and is not empty.`，不會往下走。

![精靈第 2 頁：名稱 temp_alarm、位置 D:/work](figures/wizard_name_location.png)

5. 第 3 頁「摘要」(Summary)，副標題「按「建立」才會寫入這些檔案，在那之前什麼都不會寫。」。上方寫出資料夾、專案檔與「檔案（2 個）：」，下方列出兩個檔案：`D:/work/temp_alarm/temp_alarm.acproj` 和 `D:/work/temp_alarm/main.asm`。按 **建立**（Create）。
6. 精靈建立資料夾、寫入這兩個檔案，另外建立空的 `.acide/drafts/`（IDE 的當機復原用），然後**自動開啟專案**：
   - 「輸出」(Output) 面板出現 `已開啟專案 D:/work/temp_alarm/temp_alarm.acproj`。
   - 歡迎頁關閉，編輯區開啟 `main.asm`。
   - 「專案」(Project) 面板顯示 `temp_alarm` → `原始碼`(Sources) → `main.asm`。

精靈寫出的專案檔（純文字，一行一個 `鍵 = 值`，`#` 開頭是註解）：

```ini
# AssemblyCoreIDE project
name = temp_alarm
source = main.asm
call_model = inline
dataflow = warn
output_dir = out
```

| 鍵 | 意思 |
|---|---|
| `name` | 專案名稱，也是輸出檔名的前綴（`out/temp_alarm.*`） |
| `source` | 原始碼，**依列出的順序**組譯；前面檔案的定義後面的檔案看得到 |
| `call_model` | `CALL`／`RET` 的展開方式（本章沒有程序，不影響） |
| `dataflow` | 資料流檢查：`warn` = 有問題時給 W5xx 警告 |
| `output_dir` | 建置輸出的資料夾 |

精靈寫出的 `main.asm`（範本 `peri_main`，第一行帶入專案名稱）：

```asm
; temp_alarm - AssemblyCore project
; Peri reads a sensor and publishes the bytes; Main picks them up from the result slot.

.service SVC = 1                    ; service id shared by Main and Peri
.devmap 0, I2C, 0x68, sensor        ; DeviceMap entry 0

.main
wait:
    BR.COND PERI_RESULT_VALID, check
    JMP wait
check:
    MOV PERI_RESULT_META[0..1] -> ALU_OPA       ; the service id
    MOV CONST(SVC) -> MAIN_SCRATCHPAD[20..21]   ; constants go to the scratchpad first
    MOV MAIN_SCRATCHPAD[20..21] -> ALU_OPB
    ALU CMP.EQ unsigned
    BR.COND ALU_CMP_TRUE, handle
    MOV PERI_RESULT_SLOT[0..0] -> MAIN_SCRATCHPAD[31]   ; an unknown service: consume and drop
    JMP wait
handle:
    MOV PERI_RESULT_SLOT[0..5] -> MAIN_SCRATCHPAD[0..5]
    JMP wait

.peri
poll:
    EXEC_XFER READ dev=0, len=6, ptr=0, ext=[0x10]
    EXEC_PUB service=SVC, src=0, len=6
    JMP poll
```

7. 按 **F7**（建置(&B) → 建置(&B)，Build → Build）。「輸出」面板出現 `建置成功：0 個錯誤、0 個警告`，接著一串 `  已寫出 D:/work/temp_alarm/out/temp_alarm.main.bin` 之類的行；狀態列顯示 `成功 - N 毫秒`。這一步只是確認範本本身是好的：範本的 `.devmap 0` 指向 0x68 的假 sensor，下一節會換成真正的板子描述。

### 命令列

精靈沒有命令列版本；它做的事就是建立資料夾和上面兩個檔案。範本的程式可以直接組譯：

<!-- check: write file=main.asm session=wizard text='; temp_alarm - AssemblyCore project\n; Peri reads a sensor and publishes the bytes; Main picks them up from the result slot.\n\n.service SVC = 1                    ; service id shared by Main and Peri\n.devmap 0, I2C, 0x68, sensor        ; DeviceMap entry 0\n\n.main\nwait:\n    BR.COND PERI_RESULT_VALID, check\n    JMP wait\ncheck:\n    MOV PERI_RESULT_META[0..1] -> ALU_OPA       ; the service id\n    MOV CONST(SVC) -> MAIN_SCRATCHPAD[20..21]   ; constants go to the scratchpad first\n    MOV MAIN_SCRATCHPAD[20..21] -> ALU_OPB\n    ALU CMP.EQ unsigned\n    BR.COND ALU_CMP_TRUE, handle\n    MOV PERI_RESULT_SLOT[0..0] -> MAIN_SCRATCHPAD[31]   ; an unknown service: consume and drop\n    JMP wait\nhandle:\n    MOV PERI_RESULT_SLOT[0..5] -> MAIN_SCRATCHPAD[0..5]\n    JMP wait\n\n.peri\npoll:\n    EXEC_XFER READ dev=0, len=6, ptr=0, ext=[0x10]\n    EXEC_PUB service=SVC, src=0, len=6\n    JMP poll' -->
<!-- check: run session=wizard -->
```console
$ asmc --fetch-time main.asm -o out/temp_alarm
Main: code 11 bytes, image 41 bytes -> out/temp_alarm.main.bin
Peri: code 4 bytes, image 11 bytes -> out/temp_alarm.peri.bin
```

## 3.2　硬體設計器：用 .achw 描述板子

規格只**命名** CSR、裝置、服務，沒有給位址與意義；這些是「這塊板子」的事實。硬體描述 `.achw` 是它們**唯一**的來源：組譯器用的 `board.gen.inc` 和模擬器用的 `board.gen.env.cfg` 都由它產生，所以兩者不會不一致（詳見 `docs/HARDWARE.md`）。

```text
board.achw ──設計器 / asmhw gen──►  board.gen.inc      （.equ .csr .csrbit .service .devmap，給 asmc）
                                └►  board.gen.env.cfg  （[csr] [device]，給 asmsim / 除錯）
```

### 3.2.1　建立描述檔

1. **檔案(&F) → 硬體(&H) → 新增硬體描述(&N)...**（File → Hardware → New Hardware Description…）。出現存檔對話框「新增硬體描述」，位置是專案資料夾，類型「硬體描述 (*.achw)」。檔名輸入 `board`，按「存檔」（沒有寫副檔名時 IDE 自動補 `.achw`）。
2. 結果：
   - 寫出三個檔案：`board.achw`（名稱 `board`，其餘是空的）、`board.gen.inc`、`board.gen.env.cfg`。
   - 專案改成使用它們，並且存檔：`board.gen.inc` 插到原始碼**第一個**（板子的名稱要在程式之前定義），`board.gen.env.cfg` 成為專案的環境檔。
   - 「輸出」面板：`已建立硬體描述 D:/work/temp_alarm/board.achw`。
   - 開啟頁籤「硬體: board.achw」（Hardware: board.achw）：左邊是元件樹（`板子: board`、`常數`、`CSR 暫存器`、`I2C 裝置`、`Sensor 定義`、`服務`、`模擬器環境`、`裝置資料來源`、`目標 profile`、`組譯器行 (0)`），右邊是選到的元件的表單，下方是「問題」「產生的定義檔（.inc）」「產生的環境檔」三個分頁。
   - 「專案」面板多了 `硬體`(Hardware) → `board.achw`、`環境`(Environment) → `board.gen.env.cfg`，`原始碼`變成 `board.gen.inc`、`main.asm`。

這時的 `temp_alarm.acproj`：

```ini
# AssemblyCoreIDE project
name = temp_alarm
source = board.gen.inc
source = main.asm
environment = board.gen.env.cfg
hardware = board.achw
call_model = inline
dataflow = warn
output_dir = out
```

### 3.2.2　填入元件

設計器的每個修改**立即生效**：右下的預覽馬上更新，產生的兩個檔案在工作區裡也跟著變（還沒存檔），下一次建置就用新的。「問題」分頁即時列出錯誤與警告；做到一半時出現的暫時性問題（例如兩個 CSR 都還是預設位址）在填完後會消失。新增的元件會被自動選取，右邊直接是它的表單。下面依序做，**順序會影響檔案裡的順序**（要和 `guide/example` 完全相同就照這個順序）。

**(a) 三個具名數值**：`PERI_CTRL` 各位元的遮罩，程式用名稱而不是魔術數字。

| 動作 | 表單欄位 | 輸入 | 樹上顯示 |
|---|---|---|---|
| 「新增」(Add) → 「具名數值（.equ）」 | 名稱 ／ 數值（運算式） | `PERI_DONE` ／ `0x01` | `PERI_DONE  =  0x01` |
| 同上 | 同上 | `PERI_RESET` ／ `0x04` | `PERI_RESET  =  0x04` |
| 同上 | 同上 | `PERI_TIMER_START` ／ `0x08` | `PERI_TIMER_START  =  0x08` |

（新增時預設是 `NEW_VALUE` ＝ `0`，把兩欄改掉即可。）

**(b) 六個 CSR**：「新增」→「CSR 暫存器」(CSR register)。新的 CSR 叫 `NEW_CSR`、位址從 0x010 起找空位、種類 `ram`。

| 名稱 | 位址 | 種類 | 其他欄位 | 為什麼 |
|---|---|---|---|---|
| `PERI_CTRL` | `0x302` | action - 對位元寫 1 會觸發動作 | 位元表：位元 0 的「模擬器：動作／運算式」選 `done_set`、位元 2 選 `service_reset`、位元 3 選 `timer_start`；位元 3 的「組譯器角色（.csrbit）」選 `timer_start` | Peri 寫 1 到這些位元時，模擬器設 done、清 latch、啟動計時器；角色讓組譯器知道哪一位啟動計時器（檢查 `BR.IF_TIMER_*` 的流程） |
| `PERI_TPER` | `0x310` | value - 讀寫模擬器的某個訊號 | 訊號（bind）選 `timer_period`；訊號的位元組數 `2` | Peri Timer 的週期（2 byte，低位元組在 0x310） |
| `PERI_TPER_H` | `0x311` | ram（預設） | **取消勾選**「模擬器有這個暫存器（…）」 | 只是給組譯器的名字（`PERI_TPER` 的第二個 byte，模擬器已經由 `PERI_TPER` 涵蓋） |
| `TEMP_Q4_L` | `0x130` | ram | 說明 `temperature in 0.0625 degC steps, low byte` | 溫度低位元組 |
| `TEMP_Q4_H` | `0x131` | ram | 說明 `temperature in 0.0625 degC steps, high byte` | 溫度高位元組 |
| `TEMP_ALARM` | `0x132` | ram | 重置值 `255`；說明 `0xFF until the first reading, then 1 at or above the limit, else 0` | 警報。開機值 0xFF 表示「還沒有讀值」，這樣情境腳本才分得出「Main 寫了 0」和「還沒寫」 |

樹上每個 CSR 顯示成 `名稱  位址  (種類)`，例如 `PERI_CTRL  0x302  (action)`。說明欄位**不要用分號**：`;` 在 `.achw` 裡是註解起點，後面的字會不見。

![硬體設計器：PERI_CTRL 的表單與位元表](figures/hw_designer_peri_ctrl.png)

**(c) Sensor 定義**：「新增」→「從檔案匯入 Sensor 定義...」(Sensor definition from file…)。對話框「匯入 Sensor 定義」預設開在安裝資料夾的 `lib/sensors`（Windows：發佈資料夾的 `lib\sensors\`；Rocky Linux：`/usr/lib64/assemblycore-ide/lib/sensors/`）；選 `TMP102.achw`。樹上的「Sensor 定義」下出現 `TMP102  (溫度)`，表單顯示：類型 `溫度`、輸出單位 `degC`、預設 I2C 位址 `0x48`、欄位表一列 `temp | 0x00 | s16be | 0.00390625 | | | ramp from=20 to=30 time=27000000 hold + noise amp=0.05`，其他鍵 `measure = continuous period=6750000`（每 6,750,000 週期 = 250 ms 取樣一次，和真的 TMP102 一樣每秒 4 次）。`s16be` 加倍率 0.00390625（= 0.0625 ÷ 16）描述了 TMP102「12 位元值左對齊放在 16 位元裡」的格式。

**(d) I2C 裝置**：「新增」→「I2C 裝置」(I2C device)。新的裝置是 `new_device  0x50  - DeviceMap 0`。在表單：

| 欄位 | 輸入 | 為什麼 |
|---|---|---|
| 名稱 | `tmp102` | 環境檔的 `[device tmp102]`；暫存器名稱的前綴（`TMP102_TEMP`） |
| DeviceMap 名稱（EXEC_XFER dev=...） | 把 `DEV_NEW_DEVICE` 改成 `DEV_TMP102` | 程式裡 `EXEC_XFER dev=DEV_TMP102` 用的名字 |
| DeviceMap | `DeviceMap 項目 0`（預設） | `.devmap 0, I2C, 0x48, DEV_TMP102` |
| 種類 | `virtual` | 虛擬 I2C 模組：值由產生器隨模擬時間變化（`docs/SIM.md` 4b） |
| Sensor 定義 | `TMP102` | 選了之後「I2C 位址（7 位元）」自動變成 `0x48`（定義的預設位址） |

接著在暫存器表按「新增一列」(Add row)：出現一列 `init | 0x00 | 0x00`。把「類型」改成 `gen`、「暫存器／名稱」改成 `temp`、「數值」改成 `table 0:25, 20000000:35, 40000000:22 step`。這一列**蓋過**定義的斜坡產生器（裝置自己的鍵優先）：25 °C，第 20,000,000 週期跳到 35 °C，第 40,000,000 週期降到 22 °C（`step` = 保持到下一點，不內插）。固定的數值才能手算、才能讓情境腳本比對。樹上變成 `tmp102  0x48  - DeviceMap 0`。

![硬體設計器：tmp102 裝置，種類 virtual，gen temp 一列](figures/hw_designer_device_tmp102.png)

**這個虛擬 sensor 在檔案裡長什麼樣子**：(c)、(d) 兩步在 `board.achw` 寫下 `[device tmp102]` 與 `[sensor TMP102]` 兩段。下面是**加了逐行註解**的版本，只用來說明（設計器寫檔時不保留註解，所以 3.2.3 節的真正檔案沒有這些註解）；若你不用設計器、用文字編輯器手寫，可以照抄這兩段，註解保留也沒關係——`;` 之後是註解，`asmhw gen` 產生的兩個檔案和不加註解時逐字相同（已用 `asmhw check`、`asmhw gen` 驗證）。

```ini
[device tmp102]                                       ; 一個 I2C 裝置；名稱 tmp102 = 環境檔的 [device tmp102]、暫存器名稱的前綴
addr = 0x48                                           ; 7 位元 I2C 位址：EXEC_XFER 經 DeviceMap 送到這個位址
index = 0                                             ; DeviceMap 第 0 項 -> .devmap 0, I2C, 0x48, DEV_TMP102
symbol = DEV_TMP102                                   ; 程式裡的名字：EXEC_XFER READ dev=DEV_TMP102
kind = virtual                                        ; 虛擬 I2C 模組：值由產生器依模擬時間算出（不是 scripted 的固定回答）
sensor = TMP102                                       ; 用 [sensor TMP102] 的定義：field、measure、預設的 gen
gen temp = table 0:25, 20000000:35, 40000000:22 step  ; 蓋過定義的 gen：週期 0 起 25 degC，2e7 起 35，4e7 起 22；step = 不內插

[sensor TMP102]                                       ; sensor 定義（從 lib/sensors/TMP102.achw 匯入）
description = TI TMP102 temperature sensor: 12-bit value left-justified in 16 bits, 0.0625 degC per step, 4 conversions per second. The virtual module addresses bytes, so the temperature takes 0x00..0x01 and the configuration register is not modelled
type = 溫度                                           ; 分類，只用於顯示（樹上的「TMP102  (溫度)」）
unit = degC                                           ; 欄位數值的單位（ISA Top 卡片顯示「25.00 degC」）
addr = 0x48                                           ; 預設位址：裝置選了這個定義時，位址自動填 0x48
field temp = 0x00 s16be scale=0.00390625              ; 欄位 temp 在暫存器 0x00 起，有號 16 位元、高位元組先；原始值 = 數值 / 0.00390625
gen temp = ramp from=20 to=30 time=27000000 hold + noise amp=0.05   ; 定義的預設產生器（本專案被裝置的 gen 蓋過，不使用）
measure = continuous period=6750000                   ; 每 6,750,000 週期（27 MHz 下 250 ms）取樣一次；兩次之間讀到同一個值
```

（`description` 那一行沒有註解：說明文字本身就是那一行的內容，加 `;` 會把後面當成註解。）

產生器把「溫度」換成 TMP102 會回的 byte：原始值 = round(數值 ÷ 0.00390625)，以有號 16 位元、高位元組先放在暫存器 0x00、0x01。25 °C → 6400 = 0x1900 → Peri 讀到 `19 00`。

**確認設計器接受了它**（還沒寫程式也能看）：

- 「問題」分頁：沒有 `tmp102` 的錯誤或警告（全部填完時摘要是「沒有問題」）。產生器的值超出 `s16be` 的範圍時這裡會有警告。
- 「產生的定義檔（.inc）」分頁有 `.devmap 0, I2C, 0x48, DEV_TMP102` 與 `.equ TMP102_TEMP = 0x00    ; tmp102: TMP102`——程式要用的兩個名字。
- 「產生的環境檔」分頁有 `[device tmp102]` 一段：`addr = 0x48`、`kind = virtual`、`measure = …`、`field temp = 0x00 s16be scale=0.00390625 unit=degC`、`gen temp = table …`。這就是模擬器看到的裝置：sensor 定義的鍵已經展開進來，裝置自己的 `gen` 取代了定義的 `gen`。

程式真的讀得到它、改它的值會怎樣，要等程式寫好：見 3.7 節。所有裝置模型（`scripted`、`virtual`）、每個鍵、每種產生器與錯誤注入的完整說明，詳見第 5 章。

**(e) 服務**：「新增」→「服務」(Service)。新的服務是 `NEW_SERVICE`、id 1。改：名稱 `SID_TEMP_RAW`、服務 id（1..15）`1`、資料位元組數 `2`、線上位元組序「big - 高位元組先（感測器送出的順序）」、說明 `TMP102 temperature register, hi lo (12-bit value left-justified)`。這是 Peri 與 Main 之間的契約：組譯器據此檢查發佈與取用的長度（W517、W507），以及高位元組在前的值沒交換就進 ALU（W514）。

**(f) 板子**：點樹最上面的 `板子: board`，名稱改 `temp_alarm_board`，說明填 `TMP102 on I2C, Main converts the reading and raises an over-temperature alarm`。

做完時下方「問題」分頁的摘要是「沒有問題」(No problems)。按 **Ctrl+S**（檔案 → 儲存，硬體設計器頁籤在前面時會存描述檔和兩個產生檔；`Ctrl+Shift+S`「全部儲存」也可以）。

此時「問題」面板會有 **1 個錯誤**：`main.asm` 第 5 行 `E104 DeviceMap[0] is already defined`。原因是範本 `main.asm` 自己也有 `.devmap 0, I2C, 0x68, sensor`，和板子描述的 DeviceMap 第 0 項重複。3.3 節換掉 `main.asm` 後就消失。

### 3.2.3　結果：三個檔案

描述檔（設計器寫檔時不保留手寫的註解，說明請寫在 `description` 欄位）：

**檔案 `board.achw`**

<!-- file: board.achw -->
```ini
; AssemblyCore hardware description. Edited with the Hardware Designer (or by hand); `asmhw` generates the .inc and the environment file from it.

[hardware]
name = temp_alarm_board
description = TMP102 on I2C, Main converts the reading and raises an over-temperature alarm

[equ PERI_DONE]
value = 0x01

[equ PERI_RESET]
value = 0x04

[equ PERI_TIMER_START]
value = 0x08

[csr PERI_CTRL]
addr = 0x302
kind = action
bit0 = done_set
bit2 = service_reset
bit3 = timer_start
role3 = timer_start

[csr PERI_TPER]
addr = 0x310
kind = value
bind = timer_period
bytes = 2

[csr PERI_TPER_H]
addr = 0x311
simulated = false
kind = ram

[csr TEMP_Q4_L]
description = temperature in 0.0625 degC steps, low byte
addr = 0x130
kind = ram

[csr TEMP_Q4_H]
description = temperature in 0.0625 degC steps, high byte
addr = 0x131
kind = ram

[csr TEMP_ALARM]
description = 0xFF until the first reading, then 1 at or above the limit, else 0
addr = 0x132
kind = ram
reset = 255

[device tmp102]
addr = 0x48
index = 0
symbol = DEV_TMP102
kind = virtual
sensor = TMP102
gen temp = table 0:25, 20000000:35, 40000000:22 step

[sensor TMP102]
description = TI TMP102 temperature sensor: 12-bit value left-justified in 16 bits, 0.0625 degC per step, 4 conversions per second. The virtual module addresses bytes, so the temperature takes 0x00..0x01 and the configuration register is not modelled
type = 溫度
unit = degC
addr = 0x48
field temp = 0x00 s16be scale=0.00390625
gen temp = ramp from=20 to=30 time=27000000 hold + noise amp=0.05
measure = continuous period=6750000

[service SID_TEMP_RAW]
id = 1
len = 2
wire = big
description = TMP102 temperature register, hi lo (12-bit value left-justified)
```

產生的定義檔（每個 `description` 變成行尾註解；`.csrbit` 來自位元 3 的角色；`TMP102_TEMP` 是「裝置名稱＿欄位名稱」）：

**檔案 `board.gen.inc`**

<!-- file: board.gen.inc -->
```asm
; Generated by the AssemblyCore Hardware Designer from board.achw -- do not edit; change the description and generate again.
; Hardware: temp_alarm_board

.equ PERI_DONE = 0x01
.equ PERI_RESET = 0x04
.equ PERI_TIMER_START = 0x08

.csr PERI_CTRL = 0x302
.csr PERI_TPER = 0x310
.csr PERI_TPER_H = 0x311
.csr TEMP_Q4_L = 0x130    ; temperature in 0.0625 degC steps, low byte
.csr TEMP_Q4_H = 0x131    ; temperature in 0.0625 degC steps, high byte
.csr TEMP_ALARM = 0x132    ; 0xFF until the first reading, then 1 at or above the limit, else 0

; which CSR bits start / clear the timer and arm / clear the poll evaluator (lets the assembler check the flows)
.csrbit PERI_CTRL[3] = timer_start

.service SID_TEMP_RAW = 1, len=2, big    ; TMP102 temperature register, hi lo (12-bit value left-justified)

; DeviceMap: the physical endpoints EXEC_XFER dev=... selects
.devmap 0, I2C, 0x48, DEV_TMP102

; sensor registers: DEVICE_FIELD = register (from the [sensor] definitions)
.equ TMP102_TEMP = 0x00    ; tmp102: TMP102
```

產生的環境檔（只有模擬器需要的：CSR 的行為、虛擬裝置展開後的鍵——sensor 定義的 `measure`、`field` 加上裝置自己的 `gen`；`PERI_TPER_H` 因為取消了「模擬器有這個暫存器」所以不在這裡）：

**檔案 `board.gen.env.cfg`**

<!-- file: board.gen.env.cfg -->
```ini
; Generated by the AssemblyCore Hardware Designer from board.achw -- do not edit; change the description and generate again.

[csr PERI_CTRL]
addr = 0x302
kind = action
bit0 = done_set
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

[csr TEMP_ALARM]
addr = 0x132
kind = ram
reset = 255

[device tmp102]
addr = 0x48
kind = virtual
measure = continuous period=6750000
field temp = 0x00 s16be scale=0.00390625 unit=degC
gen temp = table 0:25, 20000000:35, 40000000:22 step
```

![硬體設計器下方「產生的定義檔（.inc）」分頁](figures/hw_designer_generated_inc.png)

### 命令列

沒有 IDE 時，用文字編輯器寫 `board.achw`（格式見 `docs/HARDWARE.md`），再用 `asmhw` 檢查與產生：

<!-- check: run session=ta copy=guide/example/temp_alarm cd=guide/example/temp_alarm rc=0 -->
```console
$ asmhw check board.achw
board.achw: ok
$ asmhw gen board.achw
wrote board.gen.inc and board.gen.env.cfg
```

`asmhw check` 除了檢查描述本身，也會把產生的檔案交給真的組譯器與模擬器跑一次（設計器的「安全網」是同一件事）。結束碼 0 = 正常、1 = 描述有錯誤、2 = 用法或讀寫錯誤。

## 3.3　寫 Peri 與 Main 程式（多個檔案、.include）

專案最後有三個原始碼（依序組譯）和一個被引入的檔案：

| 檔案 | 怎麼進專案 | 內容 |
|---|---|---|
| `board.gen.inc` | 原始碼第 1 個（3.2 節自動加入） | 板子的名稱：CSR、裝置、服務、遮罩 |
| `main.asm` | 原始碼第 2 個（精靈建立） | `.main` 程式；第 3 行 `.include "app.inc"` |
| `peri.asm` | 原始碼第 3 個（本節加入） | `.peri` 程式 |
| `app.inc` | **不是**原始碼，由 `main.asm` 引入 | 程式自己的設定：警報門檻 |

為什麼這樣分：`board.gen.inc` 是產生的，不能手改，而且兩個程式都要用，所以放在原始碼第一個；門檻是「程式」的選擇而不是「板子」的事實，不該放進 `.achw`，只有 Main 用，所以由 `main.asm` 引入。`.include` 會先找引入它的檔案所在的資料夾，再找 `-I` 指定的資料夾。

### 3.3.1　peri.asm

**IDE**：在「專案」面板對最上面的 `temp_alarm` 按右鍵 → **新增原始碼檔案...**（New Source File…）。存檔對話框「在專案中新增檔案」開在專案資料夾，輸入 `peri.asm`，存檔。結果：建立空的 `peri.asm`，加到原始碼**最後**，專案存檔；「輸出」面板 `已把 peri.asm 加進專案`；編輯區開啟 `peri.asm`。輸入（或貼上）下面的內容，按 `Ctrl+S`。

**檔案 `peri.asm`**

<!-- file: peri.asm -->
```asm
; peri.asm - the Peri sequencer: read the TMP102 again and again and hand each raw reading to Main.
; DEV_TMP102, TMP102_TEMP, SID_TEMP_RAW, PERI_CTRL ... come from board.gen.inc (the first source of the project).

.peri
service_start:
    EXEC_CSR SET8 PERI_CTRL, PERI_RESET                              ; clear the done / error latches of the previous round
    EXEC_XFER READ dev=DEV_TMP102, len=2, ptr=0, ext=[TMP102_TEMP]   ; 2 bytes from register 0x00 -> PERI_RX_BUF[0..1]
    BR.IF_ERROR finish                                               ; no answer (NACK): PERI_RX_BUF still holds old bytes, do not publish
publish:
    EXEC_PUB service=SID_TEMP_RAW, src=0, len=2                      ; PERI_RX_BUF[0..1] -> result slot, service id SID_TEMP_RAW
finish:
    EXEC_CSR SET8 PERI_CTRL, PERI_DONE                               ; this round is over
    EXEC_CSR WRITE8 PERI_TPER, 0xFF                                  ; rest 0xFFFF timer ticks (about 4.85 ms at 13.5 MHz) ...
    EXEC_CSR WRITE8 PERI_TPER_H, 0xFF
    EXEC_CSR SET8 PERI_CTRL, PERI_TIMER_START                        ; ... starting now
rest:
    BR.IF_TIMER_NOT_DONE rest                                        ; wait here until the timer has run out
    JMP service_start                                                ; then read again
```

| 行 | 指令 | 做什麼、為什麼 |
|---|---|---|
| 4 | `.peri` | 之後的指令屬於 Peri sequencer |
| 5 | `service_start:` | 每一輪的起點 |
| 6 | `EXEC_CSR SET8 PERI_CTRL, PERI_RESET` | 寫 1 到 bit 2 → 模擬器動作 `service_reset`：清掉上一輪的 poll／error／done latch（規格 13.2）。不清的話，上一輪的錯誤會讓這一輪的 `BR.IF_ERROR` 誤判 |
| 7 | `EXEC_XFER READ dev=DEV_TMP102, len=2, ptr=0, ext=[TMP102_TEMP]` | 經 DeviceMap 第 0 項（I2C 0x48）送出暫存器位址 0x00，再讀 2 byte 放進 `PERI_RX_BUF[0..1]`。TMP102 先送高位元組 |
| 8 | `BR.IF_ERROR finish` | 裝置沒有回 ACK 時，交易以 NACK 結束、設 `peri.error`，而 `PERI_RX_BUF` **保留舊資料**；這時跳過發佈，免得 Main 拿到舊值 |
| 9–10 | `publish:` `EXEC_PUB service=SID_TEMP_RAW, src=0, len=2` | 把 `PERI_RX_BUF[0..1]` 複製到結果槽，帶 service id 1。長度 2 和 `.service … len=2` 一致（否則 W517）。`publish:` 標籤給 3.6 節設中斷點用 |
| 11–12 | `finish:` `EXEC_CSR SET8 PERI_CTRL, PERI_DONE` | 這一輪結束（bit 0 → `done_set`） |
| 13–14 | `EXEC_CSR WRITE8 PERI_TPER, 0xFF` ／ `PERI_TPER_H, 0xFF` | 計時器週期 0xFFFF tick。計時器時脈 13.5 MHz，0xFFFF tick ≈ 4.85 ms，是 2 byte 週期暫存器的最大值 |
| 15 | `EXEC_CSR SET8 PERI_CTRL, PERI_TIMER_START` | 啟動計時器（bit 3 → `timer_start`）；**只啟動一次**，在等待迴圈外 |
| 16–17 | `rest:` `BR.IF_TIMER_NOT_DONE rest` | 計時器還沒到就跳回自己：等待。Peri 沒有 ALU、不能數迴圈，等待一律靠計時器 |
| 18 | `JMP service_start` | 下一輪 |

Peri 讀得比 sensor 更新得快（每 250 ms 才有新樣本），這沒有關係：每次讀到的是最新樣本。休息 4.85 ms 是為了讓 Main 有時間在下一筆發佈之前取走結果——結果槽只有一格，規則是「保留舊的、丟掉新的」（`slot.overrun`）。

### 3.3.2　app.inc

**IDE**：**檔案(&F) → 新增檔案(&F)…**（File → New File…，`Ctrl+N`）。存檔對話框「新增檔案」開在專案資料夾，檔名 `app.inc`。IDE 建立空檔並開啟；**副檔名不是 `.asm` 的檔案不會加進原始碼**——這正是我們要的（它由 `.include` 引入，若同時是原始碼，定義會重複）。輸入內容，`Ctrl+S`。

**檔案 `app.inc`**

<!-- file: app.inc -->
```asm
; app.inc - the program's own settings (not facts of the board: those are in board.achw).
; main.asm includes this file with .include "app.inc".

.equ TEMP_LIMIT_C  = 30                    ; the alarm limit in degC
.equ TEMP_LIMIT_Q4 = TEMP_LIMIT_C * 16     ; the same limit in the CSR unit (0.0625 degC per step): 30 x 16 = 480
```

`.equ` 可以用前面定義過的名稱寫運算式：30 × 16 = 480，也就是 30 °C 換成 CSR 的單位（每格 0.0625 °C）。要改門檻只改這一行。

### 3.3.3　main.asm

**IDE**：切到 `main.asm` 頁籤，`Ctrl+A` 全選，換成下面的內容，`Ctrl+S`。存檔後自動建置，「問題」面板的 E104 消失，狀態列 `成功 - N 毫秒`（0 個錯誤、0 個警告）。

**檔案 `main.asm`**

<!-- file: main.asm -->
```asm
; main.asm - the Main sequencer: take each temperature from the result slot, convert it, write it to a CSR and compare it
; with the alarm limit. The board's names come from board.gen.inc (the first source); the limit comes from app.inc.
.include "app.inc"

.main
.wcet convert, take, check                               ; ask the build: worst-case cycles from take: to check:

wait:
    BR.COND PERI_RESULT_VALID, dispatch                  ; has Peri published something?
    JMP     wait

dispatch:                                                ; which service is it? (a branch cannot compare ids: the ALU does)
    MOV PERI_RESULT_META[0..1]  -> ALU_OPA                ; the service id of the result
    MOV CONST(SID_TEMP_RAW)     -> MAIN_SCRATCHPAD[20..21]
    MOV MAIN_SCRATCHPAD[20..21] -> ALU_OPB
    ALU CMP.EQ unsigned
    BR.COND ALU_CMP_TRUE, take
    JMP     drop

take:                                                    ; consume the 2 bytes: temp_hi temp_lo, in the order of the bus
    MOV PERI_RESULT_SLOT[0..1]  -> MAIN_SCRATCHPAD[0..1]
    MOV MAIN_SCRATCHPAD[1..1]   -> MAIN_SCRATCHPAD[8..8]  ; the ALU is little-endian: swap the bytes
    MOV MAIN_SCRATCHPAD[0..0]   -> MAIN_SCRATCHPAD[9..9]
    MOV MAIN_SCRATCHPAD[8..9]   -> ALU_OPA
    ALU SHR 4 signed                                     ; 12-bit value, left-justified: >> 4 gives 0.0625 degC steps, sign kept
    MOV ALU_OUT[0..1]           -> MAIN_SCRATCHPAD[10..11]
    EXEC_CSR WRITE_SP TEMP_Q4_L, len=2, ptr=10           ; TEMP_Q4_L / TEMP_Q4_H = the temperature

check:                                                   ; the threshold: temperature >= limit ?
    MOV MAIN_SCRATCHPAD[10..11] -> ALU_OPA
    MOV CONST(TEMP_LIMIT_Q4)    -> MAIN_SCRATCHPAD[16..17]
    MOV MAIN_SCRATCHPAD[16..17] -> ALU_OPB
    ALU CMP.GE signed
    BR.COND ALU_CMP_TRUE, too_hot
    EXEC_CSR WRITE8 TEMP_ALARM, 0                        ; below the limit: alarm off
    JMP     wait
too_hot:
    EXEC_CSR WRITE8 TEMP_ALARM, 1                        ; at or above the limit: alarm on
    JMP     wait

drop:                                                    ; an id Main does not know: consume it and drop it (spec 12.7)
    MOV PERI_RESULT_SLOT[0..0]  -> MAIN_SCRATCHPAD[12..12]
    JMP     wait
```

| 行 | 指令 | 做什麼、為什麼 |
|---|---|---|
| 3 | `.include "app.inc"` | 引入門檻；`board.gen.inc` 不必引入，它是第一個原始碼 |
| 5 | `.main` | 之後屬於 Main |
| 6 | `.wcet convert, take, check` | 請組譯器算出從 `take:` 到 `check:` 的最壞週期數（3.4 節的建置摘要會列出），不產生任何指令 |
| 8–10 | `wait:` `BR.COND PERI_RESULT_VALID, dispatch` ／ `JMP wait` | 等 Peri 發佈。分支只能看條件旗標 |
| 12–18 | `dispatch:` … `BR.COND ALU_CMP_TRUE, take` ／ `JMP drop` | 確認是哪個服務。分支不能比較數值，要經過 ALU：service id（`PERI_RESULT_META[0..1]`）進 `ALU_OPA`；常數 1 不能直接進 ALU，先由 Const Pool 搬到 scratchpad（`CONST(SID_TEMP_RAW)`）再進 `ALU_OPB`；`CMP.EQ` 後看 `ALU_CMP_TRUE`。這是組譯器認得的固定寫法，認得才會做 W507／W510 的跨 domain 檢查 |
| 21 | `MOV PERI_RESULT_SLOT[0..1] -> MAIN_SCRATCHPAD[0..1]` | **取用**結果：讀結果槽的 MOV 會在完成時清掉 `valid`，Peri 才能發佈下一筆 |
| 22–23 | 兩條 1 byte 的 `MOV` | 交換高低位元組：線上先送高位元組，ALU 運算元是 little-endian（byte 0 = 低位元組）。少了這兩行，組譯器會給 W514 |
| 24 | `MOV MAIN_SCRATCHPAD[8..9] -> ALU_OPA` | 25 °C 時是 0x1900 |
| 25 | `ALU SHR 4 signed` | 12 位元值左對齊在 16 位元裡：算術右移 4 位得到 0.0625 °C 的格數（0x1900 → 0x0190 = 400 = 25.0 °C）；`signed` 讓零下溫度保持負號 |
| 26 | `MOV ALU_OUT[0..1] -> MAIN_SCRATCHPAD[10..11]` | ALU 結果要再搬回 scratchpad 才能用 |
| 27 | `EXEC_CSR WRITE_SP TEMP_Q4_L, len=2, ptr=10` | 從 scratchpad[10..11] 寫 2 個 CSR：`TEMP_Q4_L`(0x130) = 0x90、`TEMP_Q4_H`(0x131) = 0x01 |
| 29–33 | `check:` … `ALU CMP.GE signed` | 門檻判斷：溫度（scratchpad[10..11]）≥ 480？門檻 `TEMP_LIMIT_Q4` 同樣經 Const Pool → scratchpad → `ALU_OPB` |
| 34–36 | `BR.COND ALU_CMP_TRUE, too_hot` ／ `EXEC_CSR WRITE8 TEMP_ALARM, 0` ／ `JMP wait` | 低於門檻：警報 0 |
| 37–39 | `too_hot:` `EXEC_CSR WRITE8 TEMP_ALARM, 1` ／ `JMP wait` | 到達或超過門檻：警報 1。兩條 `WRITE8` 只差在內嵌的資料 byte，共用一個描述子 |
| 41–43 | `drop:` … | 不認得的 service id 也要取用並丟掉（規格 12.7），否則結果槽一直滿著 |

**命令列**：用編輯器寫同樣的三個檔案，依專案的原始碼順序組譯：

<!-- check: run session=ta rc=0 -->
```console
$ asmc board.gen.inc main.asm peri.asm -o out/temp_alarm
Main: code 29 bytes, image 101 bytes -> out/temp_alarm.main.bin
Peri: code 16 bytes, image 33 bytes -> out/temp_alarm.peri.bin
WCET convert: 21 cycles
the WCET is planning-only, not a guarantee: readiness is L0 structural (asmc --readiness says what is missing)
```

（沒有 `--fetch-time` 時 WCET 只算執行的 21 週期；IDE 和 3.4 節的指令會把從 EEPROM 取指的時間也算進去。）

## 3.4　建置與建置摘要

### IDE

按 **F7**（建置(&B) → 建置(&B)）。F7 先存所有檔案再建置；成功時把整組產物寫到 `out/`：

- 「輸出」面板：`建置成功：0 個錯誤、0 個警告`，接著 22 行 `  已寫出 …/out/temp_alarm.…`（`main.bin`、`main.layout.json`、`main.hex`、`peri.bin`、`peri.layout.json`、`peri.hex`、`eeprom.bin`、`eeprom.hex`、`eeprom.json`、`eeprom.sym`、`lst`、`map`、`dbg.json`、`sram.hex`、`boot.json`、`memory.json`、`sections.json`、`descriptors.json`、`services.json`、`events.json`、`validation.json`、`manifest.json`），然後
  `  WCET convert：52905 個週期（執行 21 ＋ 取指 52884）`、
  `  WCET 僅供規劃，不是保證值：就緒等級為 L0 …`、
  `  取指時間的算法：I2C EEPROM, one read per region, 400000 Hz。不含等待另一個 sequencer（共用匯流排、仲裁器）的時間。`
- 狀態列：`成功 - N 毫秒`。
- 「建置摘要」(Build Summary) 面板（和「問題」「輸出」並排）：標題「建置成功・0 個錯誤、0 個警告…」，三個區塊：
  - **程式大小**：Main 映像 101 / 2048 byte、Main 程式碼 29 / 256、Peri 映像 33 / 2048、Peri 程式碼 16 / 256、兩個 SRAM 視窗、程式 SRAM 35 / 1024 word、EEPROM 134 / 65536 byte。
  - **描述子表（最滿的排前面）**：最滿的是 `MainMoveDesc_32b` 12 / 64 格。
  - **WCET（規劃值）**：`convert` 52905 週期（執行 21 + 取指 52884）。
  - 最後一行「全部放得下。」。用到上限 90% 以上的列會變黃、超過的變紅；滑鼠停在一列上會說明數字的意思、上限來自哪個 profile 鍵、超過時報哪個錯誤碼。

![建置摘要面板](figures/build_summary.png)

**怎麼讀這些數字**：

- 程式碼 29 byte 對上限 256：每條指令 1 byte（`EXEC_CSR WRITE8` 之類多 1 個內嵌 byte）；實際的位址、長度都在描述子表裡。
- 描述子表：相同的描述子共用一格（例如兩條 `WRITE8 TEMP_ALARM` 只占 `MainCsrOneByteDesc_16b` 的 1 格）。表滿了是 E207。
- WCET 52,905 週期裡只有 21 個是執行，其餘是**取指**：每條指令執行前，Decoder 要先經 400 kHz 的 I2C 從 EEPROM 讀出它的 byte（一條約 6,000～11,500 週期，見 3.8 節的 `--decoded`）。WCET 不含等另一個 sequencer 讓出匯流排的時間，所以 3.6 節實際量到的 `take:`→`check:` 比它長。
- 就緒等級 L0：profile 的數值（ALU 編碼、描述子位元組序……）還是規劃值，尚未對照硬體確認（`asmc --readiness`、`docs/HARDWARE.md`「目標 profile」）。

### 命令列

和 F7 寫出同一組檔案、用同樣的方式算 WCET（`--fetch-time`：把取指時間算進 WCET，IDE 一律這樣算），並印出同一份摘要：

<!-- check: run session=ta rc=0 -->
```console
$ asmc --artifacts --eeprom --list --map --dbg --hex --fetch-time --summary board.gen.inc main.asm peri.asm -o out/temp_alarm
build summary (profile planning-default)
  result: built, 0 error(s), 0 warning(s)
  readiness: L0, 16 item(s) missing for L2 (asmc --readiness)

sizes
  Main image                             101 / 2048    bytes     4%  ok    (main_capacity_bytes)
  Main code                               29 / 256     bytes    11%  ok    (max_code_bytes)
  Peri image                              33 / 2048    bytes     1%  ok    (peri_capacity_bytes)
  Peri code                               16 / 256     bytes     6%  ok    (max_code_bytes)
  Main SRAM window                        26 / 512     words     5%  ok    (main_image_base_word / main_capacity_bytes)
  Peri SRAM window                         9 / 512     words     1%  ok    (peri_image_base_word / peri_capacity_bytes)
  SRAM (both images)                      35 / 1024    words     3%  ok    (sram_depth_words)
  EEPROM                                 134 / 65536   bytes     0%  ok    (eeprom_capacity)

tables (the fullest first)
  Main MainMoveDesc_32b                   12 / 64      entries  18%  ok    (main_move_depth)
  Peri DeviceMap                           1 / 8       entries  12%  ok    (device_map_depth)
  Peri PeriCsrOneByteDesc_16b              3 / 32      entries   9%  ok    (peri_csr1_depth)
  Main MainBranchDesc_16b                  5 / 64      entries   7%  ok    (main_branch_depth)
  Main MainAluDesc_8b                      3 / 64      entries   4%  ok    (main_alu_depth)
  Peri PeriBranchDesc_16b                  3 / 64      entries   4%  ok    (peri_branch_depth)
  Main MainCsrOneByteDesc_16b              1 / 32      entries   3%  ok    (main_csr1_depth)
  Main MainCsrMultiByteDesc_16b            1 / 32      entries   3%  ok    (main_csrm_depth)
  Peri PeriXferMultiByteDesc_16b           1 / 32      entries   3%  ok    (peri_xferm_depth)
  Main MAIN_CONST_POOL                     4 / 256     bytes     1%  ok    (const_pool_max)
  Peri PeriPublishDesc_16b                 1 / 64      entries   1%  ok    (peri_pub_depth)
  Peri PeriXferOneByteDesc_16b             0 / 32      entries   0%  ok    (peri_xfer1_depth)

WCET (planning values, not a timing signoff)
  convert  take -> check  52905 cycles (21 executing + 52884 fetching)

calls: model inline, max depth 0, 0 procedure(s)

everything fits
Main: code 29 bytes, image 101 bytes -> out/temp_alarm.main.bin
Peri: code 16 bytes, image 33 bytes -> out/temp_alarm.peri.bin
note: 10 profile group(s) are unconfirmed planning values, so the images and timing are planning-only (asmc --profile-gaps)
EEPROM: 134 bytes -> out/temp_alarm.eeprom.bin (main.code @0x0000 32, main.desc @0x0020 65, main.const @0x0061 4, peri.code @0x0065 16, peri.desc @0x0075 16, peri.devmap @0x0085 1)
WCET convert: 52905 cycles (21 executing + 52884 fetching the instructions)
the WCET is planning-only, not a guarantee: readiness is L0 structural (asmc --readiness says what is missing)
readiness: L0 structural (asmc --readiness)
fetch time counted as: I2C EEPROM, one read per region, 400000 Hz; waiting for the other sequencer (shared bus, arbiters) is not counted
```

## 3.5　模擬：虛擬 sensor 與自動檢查的情境腳本

TMP102 的數值來自 3.2 節的虛擬 I2C 模組（`gen temp = table …`），不需要硬體。要確認「整條鏈是對的」，不用自己盯著畫面：**情境腳本**（`.scn`）把模擬跑到某個條件、再檢查數值，全部通過才算 PASS。語法見 `docs/SIM.md` 第 7 節：`run until 運算式 max 週期數`、`expect 運算式 :: 說明`、`inject`……；運算式裡可以用 `slot[i]`、`slot.valid`、`slot.service_id`、`csr[位址]`、`rx[i]`、`scratch[a..b]`、`peri.error`、`now`（目前週期）等。

### 手算預期值

| 溫度 | 暫存器（s16be，0.00390625 °C／格） | 線上順序 | `SHR 4 signed` | `TEMP_Q4_H` `TEMP_Q4_L` | 警報（≥ 480） |
|---|---|---|---|---|---|
| 25 °C | 25 ÷ 0.00390625 = 6400 = 0x1900 | `19 00` | 0x0190 = 400 | `01` `90` | 0 |
| 35 °C | 8960 = 0x2300 | `23 00` | 0x0230 = 560 | `02` `30` | 1 |
| 22 °C | 5632 = 0x1600 | `16 00` | 0x0160 = 352 | `01` `60` | 0 |

### IDE

1. 「專案」面板對 `temp_alarm` 按右鍵 → **新增情境...**（New Scenario…）。存檔對話框「在專案中新增檔案」，輸入 `temp_alarm.scn`。結果：「專案」面板多了 `情境`(Scenarios) → `temp_alarm.scn`，檔案開在編輯區，「輸出」面板 `已把 temp_alarm.scn 加進專案`。輸入下面的內容，`Ctrl+S`。
2. 同樣再新增 `breakpoints.scn`（內容在 3.6 節）。

> IDE 目前**沒有執行情境腳本的按鈕**（「專案」面板只列出它們、可以開啟編輯）。執行請用下面「命令列」的 `asmsim … --scenario temp_alarm.scn`，或 3.9 節的檢查腳本。

**檔案 `temp_alarm.scn`**

<!-- file: temp_alarm.scn -->
```ini
; temp_alarm.scn - checks the whole chain automatically: asmsim --scenario temp_alarm.scn (see the guide, chapter 3).
; The TMP102 of board.achw reads 25 degC, 35 degC from cycle 20,000,000 and 22 degC from cycle 40,000,000 (gen temp = table ... step).

; 1. Peri reads the sensor and publishes the raw register
run until slot.valid max 2000000
expect slot.service_id == 1 :: the result is SID_TEMP_RAW
expect slot[0] == 0x19 && slot[1] == 0x00 :: 25 degC = 6400 = 0x1900, high byte first

; 2. Main converts it, writes the CSRs and decides the alarm (TEMP_ALARM is 0xFF until then)
run until csr[0x132] != 0xFF max 2000000
expect csr[0x130] == 0x90 && csr[0x131] == 0x01 :: 0x1900 >> 4 = 400 = 0x0190 (400 x 0.0625 = 25.0 degC)
expect csr[0x132] == 0 :: 400 < 480 (30 degC): no alarm

; 3. the sensor jumps to 35 degC: the alarm comes on
run until csr[0x132] == 1 max 30000000
expect now >= 20000000 :: not before the sensor changed
expect csr[0x130] == 0x30 && csr[0x131] == 0x02 :: 35 degC = 0x2300 >> 4 = 560 = 0x0230
; 4. back to 22 degC: the alarm goes off again
run until csr[0x132] == 0 max 30000000
expect now >= 40000000 :: not before the sensor changed
expect csr[0x130] == 0x60 && csr[0x131] == 0x01 :: 22 degC = 0x1600 >> 4 = 352 = 0x0160
expect slot.overrun == 0 :: Main took every reading before the next one came
expect peri.error == 0

; 5. the sensor does not answer once (NACK): Peri reports the error and publishes nothing, the next round reads again
inject in 0 nack addr=0x48 count=1
run until peri.error max 1000000
expect peri.error == 1 :: the NACK set the error latch
expect slot.valid == 0 :: and nothing was published
run until slot.valid max 1000000
expect peri.error == 0 :: the next round cleared the latch (PERI_RESET) ...
expect slot[0] == 0x16 && slot[1] == 0x00 :: ... and read 22 degC again
```

| 段落 | 檢查什麼 |
|---|---|
| 1 | Peri 第一次發佈：service id 1、線上 `19 00`（25 °C，高位元組先） |
| 2 | Main 換算後寫的 CSR：0x90、0x01；警報從開機的 0xFF 變成 0（低於門檻）。等「`!= 0xFF`」而不是等「`== 0`」，才能確定 Main 真的寫過 |
| 3 | sensor 跳到 35 °C 後警報變 1，而且**不早於**第 20,000,000 週期 |
| 4 | 降到 22 °C 後警報回到 0；全程沒有掉資料（`slot.overrun == 0`）、沒有 I2C 錯誤 |
| 5 | `inject in 0 nack addr=0x48 count=1`：讓 0x48 的下一筆交易回 NACK。`in 0` 是**相對**時間：從現在（第 4 段停下的週期）起 0 個週期後生效；寫 `inject at 週期` 則是**絕對**週期（第 5 章 5.8 用的寫法）。這裡用相對時間，因為停下的週期事先不知道。Peri 設 error、沒有發佈；下一輪 `PERI_RESET` 清掉 error 並讀到 22 °C |

專案檔現在是最終版：

**檔案 `temp_alarm.acproj`**

<!-- file: temp_alarm.acproj -->
```ini
# AssemblyCoreIDE project
name = temp_alarm
source = board.gen.inc
source = main.asm
source = peri.asm
environment = board.gen.env.cfg
hardware = board.achw
scenario = temp_alarm.scn
scenario = breakpoints.scn
call_model = inline
dataflow = warn
output_dir = out
```

### 命令列

`asmsim` 的參數和專案檔一一對應：原始碼（依序）、`--env` 環境檔、`--scenario`。

<!-- check: run session=ta rc=0 -->
```console
$ asmsim board.gen.inc main.asm peri.asm --env board.gen.env.cfg --scenario temp_alarm.scn
     stop: condition at cycle 67477 (until slot.valid)
ok   line 6: the result is SID_TEMP_RAW
ok   line 7: 25 degC = 6400 = 0x1900, high byte first
     stop: condition at cycle 351357 (until csr[0x132] != 0xFF)
ok   line 11: 0x1900 >> 4 = 400 = 0x0190 (400 x 0.0625 = 25.0 degC)
ok   line 12: 400 < 480 (30 degC): no alarm
     stop: condition at cycle 20691047 (until csr[0x132] == 1)
ok   line 16: not before the sensor changed
ok   line 17: 35 degC = 0x2300 >> 4 = 560 = 0x0230
     stop: condition at cycle 41030737 (until csr[0x132] == 0)
ok   line 20: not before the sensor changed
ok   line 21: 22 degC = 0x1600 >> 4 = 352 = 0x0160
ok   line 22: Main took every reading before the next one came
ok   line 23: peri.error == 0
     stop: condition at cycle 41300636 (until peri.error)
ok   line 28: the NACK set the error latch
ok   line 29: and nothing was published
     stop: condition at cycle 41585132 (until slot.valid)
ok   line 31: the next round cleared the latch (PERI_RESET) ...
ok   line 32: ... and read 22 degC again
scenario: PASS (14 checks, 0 failures)
```

每個 `stop:` 行是一次 `run` 停下的原因與週期；`ok`／`FAIL` 行是一次 `expect`。結束碼：0 = 全部通過，1 = 有檢查失敗（或組譯錯誤、fault）。從週期數可以看出時間：第一筆結果在 67,477 週期（約 2.5 ms，27 MHz），35 °C 的警報在 20,691,047 週期（sensor 在 20,000,000 變化，下一次取樣在 20,250,000，之後 Peri 讀到、Main 處理完）。

**試試看**：把 `app.inc` 的 `TEMP_LIMIT_C` 改成 `20`，重跑：第 2 段的 `400 < 480 (30 degC): no alarm` 會失敗（400 ≥ 320，Main 寫了 1）。改回 30。

## 3.6　除錯：在 Main 和 Peri 各設一個中斷點

### IDE

1. **速度**：除錯工具列有一個速度下拉框（預設 1,000 週期／秒，讓畫面看得到在動）。本專案每條指令要先從 EEPROM 讀數千週期，1,000 週期／秒要等好幾分鐘才到中斷點，所以先選 **全速**（Full speed）。這個設定只影響畫面跑多快，不影響程式的行為與週期數；它是這次 IDE 工作階段的參數，沒有存進專案（要存，用「模擬器參數」視窗存成 `.simparams`）。
2. **Peri 的中斷點**：在「專案」面板雙擊 `peri.asm`，`Ctrl+G` 輸入 `10`（`EXEC_PUB` 那行），按 **F9**（除錯(&D) → 切換中斷點，Debug → Toggle Breakpoint）。行號左邊出現紅點。
3. **Main 的中斷點**：開 `main.asm`，`Ctrl+G` 輸入 `21`（`MOV PERI_RESULT_SLOT[0..1] …`），**F9**。（在沒有程式碼的行——例如 `take:` 那行——按 F9，中斷點會移到下一個有程式碼的行，狀態列左側短暫顯示「該行沒有程式碼：中斷點已移到第 21 行」。）
4. 開面板：**檢視(&V) → 狀態**、**記憶體**、**CSR**（View → State / Memory / CSRs）。
5. 按 **F5**（除錯(&D) → 開始除錯，Debug → Start Debugging）。IDE 先建置，再啟動模擬器；兩個 sequencer 一起跑。**先停在 Peri 的中斷點**：編輯器切到 `peri.asm` 第 10 行，以青色標示（Peri 的目前行；Main 是黃色）。「狀態」面板：
   - 時間 → 週期 `67477`
   - Peri → PC `0x05   peri.asm:10`
   - 結果槽 → 有效 `否`（還沒發佈）
   - 「記憶體」面板選 `rx`：第一列 `19 00 …`——`EXEC_XFER` 已經把 25 °C 的原始值放進 `PERI_RX_BUF`。

![停在 Peri 的中斷點：peri.asm 第 10 行、狀態面板、記憶體面板 rx](figures/debug_peri_breakpoint.png)

6. 再按 **F5**（現在叫「繼續」(Continue)）。**停在 Main 的中斷點**：`main.asm` 第 21 行黃色標示。「狀態」面板：週期 `178110`；Main → PC `0x08   main.asm:21`；結果槽 → 有效 `是`、服務編號 `1`。這表示 Peri 已經發佈、Main 已經用 ALU 確認過 id。
7. **單步 Main**：除錯(&D) → 單步焦點 預設就是「Main 定序器」(Main sequencer)。按 **F10**（單步跳過）7 次，每按一次 Main 前進一行（Peri 同時也在跑）。7 次之後：
   - 編輯器停在 `main.asm` 第 30 行（`check:` 底下第一條 `MOV`）；「狀態」面板 Main → PC `0x10   main.asm:30`，週期 `263214`。
   - 「狀態」面板 ALU → ALU_OUT `0x00000190  (400)`：右移的結果，400 × 0.0625 = 25.0 °C。
   - 「記憶體」面板選 `scratch`：位移 08 那一列是 `00 19 90 01 …`（交換後的 0x1900、換算後的 0x0190）。
   - 「CSR」面板：`TEMP_Q4_L  0x130  0x90`、`TEMP_Q4_H  0x131  0x01`，`TEMP_ALARM  0x132  0xFF`（還沒判斷門檻）。
   - 結果槽 → 有效 `否`：第 21 行的 MOV 已經取用了結果。
   - 從第 6 步到這裡花了 263,214 − 178,110 = 85,104 週期，比 3.4 節的 WCET 52,905 長：差的就是 Main 等 Peri 用完共用 I2C 匯流排的時間（WCET 不算它）。
8. 想看門檻判斷，可以用 **除錯(&D) → 執行到運算式成立…**（Run Until Expression…），輸入 `csr[0x132] != 0xFF`：停下時 CSR 面板的 `TEMP_ALARM` 是 `0x00`。最後按 **停止**（Shift+F5，除錯(&D) → 停止）。中斷點保留著，3.7 節還要用。

![停在 Main 單步 7 次之後：State 面板 ALU_OUT 400、CSR 面板](figures/debug_main_stepped.png)

### 命令列

情境腳本也能設中斷點、單步：`break main:標籤`／`break peri:標籤`、`run`（碰到中斷點就停）、`expect_stop breakpoint`、`expect_pc`、`step main 7`、`delete 編號`。下面這個檔案就是上面的 IDE 操作：

**檔案 `breakpoints.scn`**

<!-- file: breakpoints.scn -->
<!-- check@2: run session=ta rc=0 -->
```ini
; breakpoints.scn - the debugging session of the guide (chapter 3, step 6) as a script: a breakpoint in Peri and one in Main,
; stop, look at the state, step, go on. In the IDE the same is F9 on the two lines, F5, F10 / F11 and the State / Memory panels.

break peri:publish                                ; Peri: before EXEC_PUB
break main:take                                   ; Main: before it consumes the result slot

run 5000000
expect_stop breakpoint
expect_pc peri publish
expect rx[0] == 0x19 && rx[1] == 0x00 :: EXEC_XFER has put the raw temperature into PERI_RX_BUF
expect slot.valid == 0 :: not published yet

run 5000000
expect_stop breakpoint
expect_pc main take
expect slot.valid == 1 && slot.service_id == 1 :: Peri has published, Main has checked the id
step main 7
expect_pc main check
expect scratch[10..11] == 400 :: after the conversion: 400 steps of 0.0625 degC = 25.0 degC
expect csr[0x130] == 0x90 && csr[0x131] == 0x01 :: and WRITE_SP has written the CSRs
expect slot.valid == 0 :: the MOV from the slot consumed the result

delete 1
delete 2
run until csr[0x132] != 0xFF max 2000000
expect csr[0x132] == 0 :: 25 degC is below the limit
```

```console
$ asmsim board.gen.inc main.asm peri.asm --env board.gen.env.cfg --scenario breakpoints.scn
     breakpoint 1 at peri:publish (pc 5)
     breakpoint 2 at main:take (pc 8)
     stop: breakpoint at cycle 67477 (Peri breakpoint at pc 5)
ok   line 8: stop reason is breakpoint (was breakpoint)
ok   line 9: Peri pc is publish (was 5)
ok   line 10: EXEC_XFER has put the raw temperature into PERI_RX_BUF
ok   line 11: not published yet
     stop: breakpoint at cycle 178110 (Main breakpoint at pc 8)
ok   line 14: stop reason is breakpoint (was breakpoint)
ok   line 15: Main pc is take (was 8)
ok   line 16: Peri has published, Main has checked the id
     stop: instr_limit at cycle 178110 (stepped)
     stop: instr_limit at cycle 192699 (stepped)
     stop: instr_limit at cycle 207288 (stepped)
     stop: instr_limit at cycle 221877 (stepped)
     stop: instr_limit at cycle 234644 (stepped)
     stop: instr_limit at cycle 249233 (stepped)
     stop: instr_limit at cycle 263214 (stepped)
ok   line 18: Main pc is check (was 16)
ok   line 19: after the conversion: 400 steps of 0.0625 degC = 25.0 degC
ok   line 20: and WRITE_SP has written the CSRs
ok   line 21: the MOV from the slot consumed the result
     stop: condition at cycle 351357 (until csr[0x132] != 0xFF)
ok   line 26: 25 degC is below the limit
scenario: PASS (12 checks, 0 failures)
```

停下的週期（67477、178110、263214）和 IDE 的「狀態」面板一樣：兩邊用的是同一個模擬器。

## 3.7　虛擬 TMP102：確認程式讀得到它、改它的值

3.2 節建立的虛擬 sensor 是 `[device tmp102]`（`kind = virtual`）。本節用三種方式確認 Peri 真的在讀它，再把溫度改掉，看整條鏈跟著變。（裝置模型與所有鍵的完整參考詳見第 5 章；本節只用到 `gen` 一個鍵。）

### IDE：ISA Top 的裝置卡片

1. 按 **Ctrl+Shift+M**（除錯(&D) → 模擬器，Debug → Simulator）。多出「模擬器」(Simulator) 分頁，上半是 ISA Top 架構圖；圖的下方有一張 **tmp102 的卡片**（環境檔裡每個 `kind = virtual` 的裝置一張，一條線從 i2cm_top 接到卡片區）。還沒開始除錯時卡片寫：標題 `tmp102  0x48`、標記「虛擬」、`TMP102 (溫度)`、「最近」`-`、`temp  - degC`、最下面「開始 Debug（F5）後顯示數值」。
2. 3.6 節的兩個中斷點還在。按 **F5**：停在 Peri 的中斷點（`peri.asm` 第 10 行，週期 67477）。卡片變成：
   - 「最近」`R 0x00 x2 : 19 00`——Peri 剛才那筆 `EXEC_XFER`：讀（R）、暫存器 0x00、2 byte、裝置回了 `19 00`。
   - `temp  25.00 degC`——**如果現在讀**會得到的溫度。
   - `XFER 1 次   NACK 0   @40729`——這個位址被讀過 1 次、沒有 NACK，最近一筆在週期 40729 完成。
   - 同時「記憶體」面板選 `rx`，第一列是 `19 00`：程式收到的就是卡片上的那兩個 byte。
   - 滑鼠停在卡片上，提示列出 `temp = 25.00 degC   (table)`（產生器種類）。
3. 按 **Shift+F5** 停止。

![模擬器分頁：ISA Top 下方的 tmp102 卡片，最近 R 0x00 x2 : 19 00、temp 25.00 degC](figures/isatop_tmp102_card.png)

### IDE：把溫度改成 31 °C

25 °C 低於門檻 30 °C，所以開機後警報是 0。把開始的溫度改成 31 °C，警報應該一開始就是 1：31 ÷ 0.00390625 = 7936 = 0x1F00 → Peri 讀到 `1F 00` → `SHR 4` = 0x01F0 = 496 ≥ 480。

1. 點 ISA Top 上的 tmp102 卡片（提示「點一下：在硬體設計器中顯示」），或切到「硬體: board.achw」頁籤點樹上的 `tmp102  0x48  - DeviceMap 0`。右邊是裝置表單。
2. 在暫存器表 `gen | temp | table 0:25, 20000000:35, 40000000:22 step` 那一列，雙擊「數值」，把 `0:25` 改成 `0:31`，按 Enter。「產生的環境檔」分頁的那一行立刻變成 `gen temp = table 0:31, 20000000:35, 40000000:22 step`；「問題」仍是「沒有問題」。按 **Ctrl+S**。
3. 按 **F5**（IDE 先重新建置，模擬器用新的環境）。停在 Peri 的中斷點：卡片「最近」`R 0x00 x2 : 1F 00`、`temp  31.00 degC`；「記憶體」面板 `rx` 是 `1F 00`。
4. **除錯(&D) → 移除所有中斷點**（Remove All Breakpoints），然後 **除錯(&D) → 執行到運算式成立…**，輸入 `csr[0x132] != 0xFF`、確定。停在週期 351357，「CSR」面板：`TEMP_Q4_L  0x130  0xF0`、`TEMP_Q4_H  0x131  0x01`、`TEMP_ALARM  0x132  0x01`——Main 換算成 0x01F0 = 496（31.0 °C），≥ 480，警報 1。
5. **Shift+F5** 停止。**改回來**：數值改回 `table 0:25, 20000000:35, 40000000:22 step`，**Ctrl+S**。（後面的步驟與 `guide/example` 都是 25 °C 的版本；不改回來，3.9 節的檢查會說 `board.achw` 和範例不同。）

### 命令列：錄下交易、看結果

`asmsim --record` 把裝置回答的每一筆 I2C 交易寫進一個錄製檔（`docs/SIM.md` 4e），`--dump` 印出停下時的狀態。在 25 °C 的版本（3.4 節建置後已有 `out/`）：

<!-- check: run session=ta -->
```console
$ asmsim board.gen.inc main.asm peri.asm --env board.gen.env.cfg --cycles 400000 --record out/tmp102.rec
stopped: cycle limit at cycle 400000
$ grep tmp102 out/tmp102.rec
#! device = tmp102 addr=0x48 kind=virtual
40729 tmp102 R 0x00/1 2 ack 19 00 src=sim
330689 tmp102 R 0x00/1 2 ack 19 00 src=sim
$ asmsim board.gen.inc main.asm peri.asm --env board.gen.env.cfg --until "csr[0x132] != 0xFF" --dump | grep "csr\[0x13"
stopped: condition at cycle 351357 - until csr[0x132] != 0xFF
csr[0x130]: 144
csr[0x131]: 1
csr[0x132]: 0
```

`grep tmp102 out/tmp102.rec` 只列出錄製檔裡含 `tmp102` 的行（Windows 的命令提示字元用 `findstr tmp102 out\tmp102.rec`）；最後一條指令的 `| grep "csr\[0x13"` 只留下 `--dump` 輸出中 CSR 0x130～0x13F 那幾行（Windows：`| findstr "csr\[0x13"`）。錄製檔每列是「完成的週期、裝置、R／W、暫存器／位址長度、長度、ack、回傳的 byte、來源」：週期 40729 那一筆和 ISA Top 卡片的「最近」一樣。`--dump` 的 CSR 是十進位：144 = 0x90、1，警報 0。

改值：用編輯器把 `board.achw` 裡裝置那一行的 `0:25` 改成 `0:31`，**重新產生**兩個檔案（模擬器讀的是 `board.gen.env.cfg`，不是 `.achw`），再跑一次：

<!-- check: edit session=ta file=board.achw replace="table 0:25," with="table 0:31," -->
<!-- check: run session=ta -->
```console
$ asmhw gen board.achw
wrote board.gen.inc and board.gen.env.cfg
$ asmsim board.gen.inc main.asm peri.asm --env board.gen.env.cfg --cycles 400000 --record out/tmp102.rec
stopped: cycle limit at cycle 400000
$ grep tmp102 out/tmp102.rec
#! device = tmp102 addr=0x48 kind=virtual
40729 tmp102 R 0x00/1 2 ack 1F 00 src=sim
330689 tmp102 R 0x00/1 2 ack 1F 00 src=sim
$ asmsim board.gen.inc main.asm peri.asm --env board.gen.env.cfg --until "csr[0x132] != 0xFF" --dump | grep "csr\[0x13"
stopped: condition at cycle 351357 - until csr[0x132] != 0xFF
csr[0x130]: 240
csr[0x131]: 1
csr[0x132]: 1
```

交易變成 `1F 00`，CSR 是 240 = 0xF0、1，警報 1。情境腳本是用 25 °C 寫的，現在當然失敗——這也表示腳本真的在檢查 sensor 的值：

<!-- check: run session=ta rc=1 -->
```console
$ asmsim board.gen.inc main.asm peri.asm --env board.gen.env.cfg --scenario temp_alarm.scn
     stop: condition at cycle 67477 (until slot.valid)
ok   line 6: the result is SID_TEMP_RAW
FAIL line 7: 25 degC = 6400 = 0x1900, high byte first   [slot[0] == 0x19 && slot[1] == 0x00 is false]
     stop: condition at cycle 351357 (until csr[0x132] != 0xFF)
FAIL line 11: 0x1900 >> 4 = 400 = 0x0190 (400 x 0.0625 = 25.0 degC)   [csr[0x130] == 0x90 && csr[0x131] == 0x01 is false]
FAIL line 12: 400 < 480 (30 degC): no alarm   [csr[0x132] == 0 is false]
     stop: condition at cycle 358044 (until csr[0x132] == 1)
FAIL line 16: not before the sensor changed   [now >= 20000000 is false]
FAIL line 17: 35 degC = 0x2300 >> 4 = 560 = 0x0230   [csr[0x130] == 0x30 && csr[0x131] == 0x02 is false]
     stop: cycle_limit at cycle 30358044
FAIL line 20: not before the sensor changed   [now >= 40000000 is false]
FAIL line 21: 22 degC = 0x1600 >> 4 = 352 = 0x0160   [csr[0x130] == 0x60 && csr[0x131] == 0x01 is false]
ok   line 22: Main took every reading before the next one came
ok   line 23: peri.error == 0
     stop: condition at cycle 30549657 (until peri.error)
ok   line 28: the NACK set the error latch
ok   line 29: and nothing was published
     stop: condition at cycle 30834153 (until slot.valid)
ok   line 31: the next round cleared the latch (PERI_RESET) ...
FAIL line 32: ... and read 22 degC again   [slot[0] == 0x16 && slot[1] == 0x00 is false]
scenario: FAIL (14 checks, 8 failures)
```

（第 3 段 `run until csr[0x132] == 1` 在 358044 就成立，因為警報從一開始就是 1；第 4 段等不到 0，跑滿 3000 萬週期後停在 `cycle_limit`。）把 `0:31` 改回 `0:25`、再 `asmhw gen board.achw` 一次，情境腳本又全部 PASS。

## 3.8　EEPROM 燒錄檔與反組譯驗證

硬體的兩個 Decoder 從 I2C EEPROM 讀指令：opcode、描述子、常數、DeviceMap 分在六個區域（`docs/EEPROM.md`）。建置（F7 或 `asmc --eeprom`）已經寫出燒錄檔；本節確認它**正確**（反組譯得回同一個程式、符合規格）而且**就是我們的程式**（逐 byte 比對）。

### IDE

1. **建置(&B) → 產生 EEPROM 燒錄檔…**（Build → Build the EEPROM Image…）。開啟「EEPROM」視窗的「產生燒錄檔」頁：表格列出六個區域與位址暫存器——`main.code` 0x0000 32 byte、`main.desc` 0x0020 65、`main.const` 0x0061 4、`peri.code` 0x0065 16、`peri.desc` 0x0075 16、`peri.devmap` 0x0085 1；上方 `EEPROM 使用 134 / 65536 byte · I2C 位址 0x50 · 記憶體位址 2 byte`；「寫到：」預設 `…/out/temp_alarm.eeprom.bin`。按「產生燒錄檔」：下方列出「已寫出：」與四個檔案（`.eeprom.bin`、`.eeprom.hex`、`.eeprom.json`、`.eeprom.sym`）。

![EEPROM 視窗「產生燒錄檔」頁](figures/eeprom_build.png)

2. 切到「反組譯燒錄檔」頁（Disassemble an image）。按「瀏覽…」選 `out/temp_alarm.eeprom.bin`（旁邊要有 `.eeprom.json`），「使用符號檔的名稱」預設已勾選，按「反組譯」。上方綠字「✔ 符合規格的程式：每個 byte 都正確解碼，組譯器沒有發現錯誤，而且組回完全相同的燒錄檔。」與「Main：程式碼 29 byte，位於 0x0000 · Peri：程式碼 16 byte，位於 0x0065 · 名稱來自 temp_alarm.eeprom.sym。」；文字區是從燒錄檔反推回來的 Main 與 Peri 組合語言（標籤、CSR、服務、裝置都還原了名稱）。
3. 切到「驗證燒錄檔」頁（Verify an image），選同一個檔案，按「驗證」：綠字「✔ 燒錄檔和程式一致：比對了 134 byte，沒有不同，每條指令都解回原始碼。」。
4. **故意弄壞一份**看看驗證抓不抓得到（這一步用命令列做，IDE 不改燒錄檔）：

<!-- check: edit session=ta file=board.achw replace="table 0:31," with="table 0:25," -->
<!-- check: cmd session=ta before="asmhw gen board.achw" outputs=0 -->
```bash
python3 -c "d=bytearray(open('out/temp_alarm.eeprom.bin','rb').read()); d[0x63]=0x40; open('out/broken.eeprom.bin','wb').write(d)"
cp out/temp_alarm.eeprom.json out/broken.eeprom.json
```

   這兩行做的事：把 `out/temp_alarm.eeprom.bin` 複製成 `out/broken.eeprom.bin`，並把位址 0x63 的 byte 改成 0x40；再把位址對照表 `.eeprom.json` 也複製一份給它。第一行用 Python 3（Windows 的發佈資料夾不附 Python；沒有的話，用任何十六進位編輯器複製檔案後改那一個 byte 也一樣），第二行在 Windows 的命令提示字元寫成 `copy out\temp_alarm.eeprom.json out\broken.eeprom.json`。

   0x63 是 Const Pool 裡門檻 480（0x01E0，little-endian `E0 01`）的低位元組；改成 0x40 之後門檻變成 0x0140 = 320（20 °C）。在「驗證燒錄檔」頁選 `out/broken.eeprom.bin` → 「驗證」：紅字「✘ 燒錄檔和程式不一致：134 byte 中有 1 byte 不同，1 條指令解出的內容不一樣。」；表格第一列是那條指令（Main 011，應該是 `… ; const E0 01`，燒錄檔裡是 `… ; const 40 01`），第二列是那個 byte（`main.const`、`0x0063`、`E0`、`40`）。雙擊指令那一列會跳到 `main.asm` 第 31 行。

![EEPROM 視窗「驗證燒錄檔」頁：broken.eeprom.bin 不一致](figures/eeprom_verify_broken.png)

> 注意：這份壞掉的燒錄檔**反組譯檢查仍然會通過**——它還是一個合法、符合規格的程式，只是門檻不同。「反組譯」回答「這是不是一個正確的程式」，「驗證」回答「這是不是**我的**程式」，兩個都要做。

### 命令列

反組譯並做三項檢查（解碼、規格、組回同一份燒錄檔）；旁邊的 `.eeprom.sym` 提供名稱：

<!-- check: run session=ta rc=0 -->
```console
$ asmdis --eeprom out/temp_alarm.eeprom.bin --check
check: OK - 0 decode error(s), 0 spec error(s), 0 warning(s), it assembles to the identical image
; disassembled from out/temp_alarm.eeprom.bin, names from out/temp_alarm.eeprom.sym
; names from the symbol file
.csr TEMP_Q4_L = 0x130
.csr TEMP_ALARM = 0x132
.csr PERI_CTRL = 0x302
.csr PERI_TPER = 0x310
.csr PERI_TPER_H = 0x311
.service SID_TEMP_RAW = 1
; asmcore disassembly: Main, 29 bytes of code
.main
.const __pool db 0x01, 0x00, 0xE0, 0x01
wait:
    BR.COND PERI_RESULT_VALID, dispatch
    JMP wait
dispatch:
    MOV PERI_RESULT_META[0..1] -> ALU_OPA
    MOV MAIN_CONST_POOL[0..1] -> MAIN_SCRATCHPAD[20..21]
    MOV MAIN_SCRATCHPAD[20..21] -> ALU_OPB
    ALU CMP.EQ unsigned
    BR.COND ALU_CMP_TRUE, take
    JMP drop
take:
    MOV PERI_RESULT_SLOT[0..1] -> MAIN_SCRATCHPAD[0..1]
    MOV MAIN_SCRATCHPAD[1] -> MAIN_SCRATCHPAD[8]
    MOV MAIN_SCRATCHPAD[0] -> MAIN_SCRATCHPAD[9]
    MOV MAIN_SCRATCHPAD[8..9] -> ALU_OPA
    ALU SHR 4 signed
    MOV ALU_OUT[0..1] -> MAIN_SCRATCHPAD[10..11]
    EXEC_CSR WRITE_SP TEMP_Q4_L, len=2, ptr=10
check:
    MOV MAIN_SCRATCHPAD[10..11] -> ALU_OPA
    MOV MAIN_CONST_POOL[2..3] -> MAIN_SCRATCHPAD[16..17]
    MOV MAIN_SCRATCHPAD[16..17] -> ALU_OPB
    ALU CMP.GE signed
    BR.COND ALU_CMP_TRUE, too_hot
    EXEC_CSR WRITE8 TEMP_ALARM, 0x00
    JMP wait
too_hot:
    EXEC_CSR WRITE8 TEMP_ALARM, 0x01
    JMP wait
drop:
    MOV PERI_RESULT_SLOT[0] -> MAIN_SCRATCHPAD[12]
    JMP wait

; asmcore disassembly: Peri, 16 bytes of code
.peri
.devmap 0, I2C, 0x48, DEV_TMP102
service_start:
    EXEC_CSR SET8 PERI_CTRL, 0x04
    EXEC_XFER READ dev=DEV_TMP102, len=2, ptr=0, ext=[0x00]
    BR.IF_ERROR finish
publish:
    EXEC_PUB service=SID_TEMP_RAW, src=0, len=2
finish:
    EXEC_CSR SET8 PERI_CTRL, 0x01
    EXEC_CSR WRITE8 PERI_TPER, 0xFF
    EXEC_CSR WRITE8 PERI_TPER_H, 0xFF
    EXEC_CSR SET8 PERI_CTRL, 0x08
rest:
    BR.IF_TIMER_NOT_DONE rest
    JMP service_start
```

逐 byte 驗證（不一致時結束碼 1，可放進燒錄前後的檢查腳本）：

<!-- check@2: run session=ta rc=1 -->
<!-- check: run session=ta rc=0 -->
```console
$ asmsim board.gen.inc main.asm peri.asm --verify-eeprom out/temp_alarm.eeprom.bin
EEPROM image out/temp_alarm.eeprom.bin (134 bytes) against board.gen.inc:
OK: 134 byte(s) compared, 0 differ, 0 instruction(s) differ
```

```console
$ asmsim board.gen.inc main.asm peri.asm --verify-eeprom out/broken.eeprom.bin
EEPROM image out/broken.eeprom.bin (134 bytes) against board.gen.inc:
  main.const   @0063  expected E0, burned 40
  Main 011 @0011: decodes to  MOV MAIN_CONST_POOL[2..3] -> MAIN_SCRATCHPAD[16..17]   ; const 40 01
               should be   MOV MAIN_CONST_POOL[2..3] -> MAIN_SCRATCHPAD[16..17]   ; const E0 01   ; MOV CONST(TEMP_LIMIT_Q4)    -> MAIN_SCRATCHPAD[16..17]
MISMATCH: 134 byte(s) compared, 1 differ, 1 instruction(s) differ
```

讓模擬器**直接執行燒錄檔**（Decoder 從這些 byte 取指令，原始碼只用來對照）：好的燒錄檔通過情境腳本，壞的那份在門檻相關的檢查上失敗——20 °C 的門檻讓 25 °C 就觸發警報：

<!-- check@2: run session=ta rc=1 -->
<!-- check: run session=ta rc=0 -->
```console
$ asmsim board.gen.inc main.asm peri.asm --env board.gen.env.cfg --eeprom out/temp_alarm.eeprom.bin --scenario temp_alarm.scn
...
ok   line 31: the next round cleared the latch (PERI_RESET) ...
ok   line 32: ... and read 22 degC again
scenario: PASS (14 checks, 0 failures)
```

```console
$ asmsim board.gen.inc main.asm peri.asm --env board.gen.env.cfg --eeprom out/broken.eeprom.bin --scenario temp_alarm.scn
     stop: condition at cycle 67477 (until slot.valid)
ok   line 6: the result is SID_TEMP_RAW
ok   line 7: 25 degC = 6400 = 0x1900, high byte first
     stop: condition at cycle 351357 (until csr[0x132] != 0xFF)
ok   line 11: 0x1900 >> 4 = 400 = 0x0190 (400 x 0.0625 = 25.0 degC)
FAIL line 12: 400 < 480 (30 degC): no alarm   [csr[0x132] == 0 is false]
     stop: condition at cycle 358044 (until csr[0x132] == 1)
FAIL line 16: not before the sensor changed   [now >= 20000000 is false]
FAIL line 17: 35 degC = 0x2300 >> 4 = 560 = 0x0230   [csr[0x130] == 0x30 && csr[0x131] == 0x02 is false]
     stop: cycle_limit at cycle 30358044
FAIL line 20: not before the sensor changed   [now >= 40000000 is false]
FAIL line 21: 22 degC = 0x1600 >> 4 = 352 = 0x0160   [csr[0x130] == 0x60 && csr[0x131] == 0x01 is false]
ok   line 22: Main took every reading before the next one came
ok   line 23: peri.error == 0
     stop: condition at cycle 30549657 (until peri.error)
ok   line 28: the NACK set the error latch
ok   line 29: and nothing was published
     stop: condition at cycle 30834153 (until slot.valid)
ok   line 31: the next round cleared the latch (PERI_RESET) ...
FAIL line 32: ... and read 22 degC again   [slot[0] == 0x16 && slot[1] == 0x00 is false]
scenario: FAIL (14 checks, 6 failures)
```

`--decoded` 列出 Decoder 從 EEPROM 解出的每一條指令、它的 EEPROM 位址與 byte、讀它要花的 I2C 週期，以及原始碼（和組譯器產生的不同時行首標 `!!`）：

<!-- check: run session=ta rc=0 -->
```console
$ asmsim board.gen.inc main.asm peri.asm --env board.gen.env.cfg --cycles 70000 --decoded
stopped: cycle limit at cycle 70000
Main (decoded from the EEPROM; the number is the cycles of reading it over the I2C bus):
     000  @0000  40        BR.COND PERI_RESULT_VALID, dispatch               6687  ; BR.COND PERI_RESULT_VALID, dispatch
     001  @0001  41        JMP wait                                          6687  ; JMP wait
     002  @0002  80        MOV PERI_RESULT_META[0..1] -> ALU_OPA             7902  ; MOV PERI_RESULT_META[0..1]  -> ALU_OPA
     003  @0003  81        MOV MAIN_CONST_POOL[0..1] -> MAIN_SCRATCHPAD[20..21]   ; const 01 00   11549  ; MOV CONST(SID_TEMP_RAW)     -> MAIN_SCRATCHPAD[20..21]
     004  @0004  82        MOV MAIN_SCRATCHPAD[20..21] -> ALU_OPB            7902  ; MOV MAIN_SCRATCHPAD[20..21] -> ALU_OPB
     005  @0005  C0        ALU CMP.EQ unsigned                               6080  ; ALU CMP.EQ unsigned
     006  @0006  42        BR.COND ALU_CMP_TRUE, take                        6687  ; BR.COND ALU_CMP_TRUE, take
     007  @0007  43        JMP drop                                          6687  ; JMP drop
     008  @0008  83        MOV PERI_RESULT_SLOT[0..1] -> MAIN_SCRATCHPAD[0..1]    7902  ; MOV PERI_RESULT_SLOT[0..1]  -> MAIN_SCRATCHPAD[0..1]
     009  @0009  84        MOV MAIN_SCRATCHPAD[1] -> MAIN_SCRATCHPAD[8]      7902  ; MOV MAIN_SCRATCHPAD[1..1]   -> MAIN_SCRATCHPAD[8..8]
     00A  @000A  85        MOV MAIN_SCRATCHPAD[0] -> MAIN_SCRATCHPAD[9]      7902  ; MOV MAIN_SCRATCHPAD[0..0]   -> MAIN_SCRATCHPAD[9..9]
     00B  @000B  86        MOV MAIN_SCRATCHPAD[8..9] -> ALU_OPA              7902  ; MOV MAIN_SCRATCHPAD[8..9]   -> ALU_OPA
     00C  @000C  C1        ALU SHR 4 signed                                  6080  ; ALU SHR 4 signed
     00D  @000D  87        MOV ALU_OUT[0..1] -> MAIN_SCRATCHPAD[10..11]      7902  ; MOV ALU_OUT[0..1]           -> MAIN_SCRATCHPAD[10..11]
     00E  @000E  20 30     EXEC_CSR WRITE_SP 0x130, len=2, ptr=10            7294  ; EXEC_CSR WRITE_SP TEMP_Q4_L, len=2, ptr=10
     010  @0010  88        MOV MAIN_SCRATCHPAD[10..11] -> ALU_OPA            7902  ; MOV MAIN_SCRATCHPAD[10..11] -> ALU_OPA
     011  @0011  89        MOV MAIN_CONST_POOL[2..3] -> MAIN_SCRATCHPAD[16..17]   ; const E0 01   11549  ; MOV CONST(TEMP_LIMIT_Q4)    -> MAIN_SCRATCHPAD[16..17]
     012  @0012  8A        MOV MAIN_SCRATCHPAD[16..17] -> ALU_OPB            7902  ; MOV MAIN_SCRATCHPAD[16..17] -> ALU_OPB
     013  @0013  C2        ALU CMP.GE signed                                 6080  ; ALU CMP.GE signed
     014  @0014  44        BR.COND ALU_CMP_TRUE, too_hot                     6687  ; BR.COND ALU_CMP_TRUE, too_hot
     015  @0015  00 00     EXEC_CSR WRITE8 0x132, 0x00                       7294  ; EXEC_CSR WRITE8 TEMP_ALARM, 0
     017  @0017  41        JMP wait                                          6687  ; JMP wait
     018  @0018  00 01     EXEC_CSR WRITE8 0x132, 0x01                       7294  ; EXEC_CSR WRITE8 TEMP_ALARM, 1
     01A  @001A  41        JMP wait                                          6687  ; JMP wait
     01B  @001B  8B        MOV PERI_RESULT_SLOT[0] -> MAIN_SCRATCHPAD[12]    7902  ; MOV PERI_RESULT_SLOT[0..0]  -> MAIN_SCRATCHPAD[12..12]
     01C  @001C  41        JMP wait                                          6687  ; JMP wait
Peri (decoded from the EEPROM; the number is the cycles of reading it over the I2C bus):
     000  @0065  00 04     EXEC_CSR SET8 0x302, 0x04                         7294  ; EXEC_CSR SET8 PERI_CTRL, PERI_RESET
     002  @0067  E0 00     EXEC_XFER READ dev=0, len=2, ptr=0, ext=[0x00]   10334  ; EXEC_XFER READ dev=DEV_TMP102, len=2, ptr=0, ext=[TMP102_TEMP]
     004  @0069  40        BR.IF_ERROR finish                                6687  ; BR.IF_ERROR finish
     005  @006A  80        EXEC_PUB service=1, src=0, len=2                  6687  ; EXEC_PUB service=SID_TEMP_RAW, src=0, len=2
     006  @006B  00 01     EXEC_CSR SET8 0x302, 0x01                         7294  ; EXEC_CSR SET8 PERI_CTRL, PERI_DONE
     008  @006D  01 FF     EXEC_CSR WRITE8 0x310, 0xFF                       7294  ; EXEC_CSR WRITE8 PERI_TPER, 0xFF
     00A  @006F  02 FF     EXEC_CSR WRITE8 0x311, 0xFF                       7294  ; EXEC_CSR WRITE8 PERI_TPER_H, 0xFF
     00C  @0071  00 08     EXEC_CSR SET8 0x302, 0x08                         7294  ; EXEC_CSR SET8 PERI_CTRL, PERI_TIMER_START
     00E  @0073  41        BR.IF_TIMER_NOT_DONE rest                         6687  ; BR.IF_TIMER_NOT_DONE rest
     00F  @0074  42        JMP service_start                                 6687  ; JMP service_start
0 instruction(s) differ from what the assembler produced; problems in the bytes: A 0, B 0
```

## 3.9　一鍵重新檢查整個範例

`guide/check_example.py` 把本章的命令列步驟全部做一次：本章每個標了「**檔案 `名稱`**」的程式碼區塊和 `guide/example/temp_alarm/` 的檔案逐字相同，而且範例的每個檔案本章都有列出；`asmhw check`、產生的兩個檔案是最新的；建置 0 錯誤 0 警告；兩個邏輯映像與 EEPROM 燒錄檔反組譯回同一份；`--verify-eeprom`；每個情境腳本分別從原始碼和從燒錄檔執行都 PASS。

<!-- check: run repo rc=0 -->
```console
$ python3 guide/check_example.py
chapter code blocks
  PASS  block 'board.achw' is identical to example/temp_alarm/board.achw
  PASS  block 'board.gen.inc' is identical to example/temp_alarm/board.gen.inc
  PASS  block 'board.gen.env.cfg' is identical to example/temp_alarm/board.gen.env.cfg
  PASS  block 'peri.asm' is identical to example/temp_alarm/peri.asm
  PASS  block 'app.inc' is identical to example/temp_alarm/app.inc
  PASS  block 'main.asm' is identical to example/temp_alarm/main.asm
  PASS  block 'temp_alarm.scn' is identical to example/temp_alarm/temp_alarm.scn
  PASS  block 'temp_alarm.acproj' is identical to example/temp_alarm/temp_alarm.acproj
  PASS  block 'breakpoints.scn' is identical to example/temp_alarm/breakpoints.scn
  PASS  the chapter shows every file of the example (9 marked block(s), 9 file(s))

temp_alarm
  PASS  hardware description board.achw is valid (asmhw check)
  PASS  board.gen.inc is what board.achw generates (asmhw gen)
  PASS  board.gen.env.cfg is what board.achw generates (asmhw gen)
  PASS  builds with 0 errors and 0 warnings (asmc)
  PASS  main image -> asmdis -> the same image
  PASS  peri image -> asmdis -> the same image
  PASS  EEPROM image -> asmdis (with names) -> spec check -> the same image
  PASS  the EEPROM image is what the program burns (asmsim --verify-eeprom)
  PASS  scenario temp_alarm.scn (sources)
  PASS  scenario temp_alarm.scn (EEPROM image)
  PASS  scenario breakpoints.scn (sources)
  PASS  scenario breakpoints.scn (EEPROM image)

OK      0 failure(s)
```

這個腳本是**開發與驗證用**的，需要 Python 3（只用標準函式庫）：Rocky Linux 8 內建 `python3`；Windows 的發佈資料夾**不附** Python，要另外安裝。它隨 `guide/` 一起安裝，不需要原始碼：

- Windows：`python <發佈資料夾>\guide\check_example.py`（例如 `python D:\Tools\AssemblyCore\guide\check_example.py`）
- Rocky Linux：`python3 /usr/lib64/assemblycore-ide/guide/check_example.py`

工具的位置自動尋找（`guide/` 旁邊的建置資料夾 `build/`、RPM 的 `bin/`、發佈資料夾本身，最後是 `PATH`）；要指定時加 `--bin-dir 資料夾`。腳本只在暫存資料夾裡建置，不會寫入 `guide/`，所以唯讀的安裝位置也能執行。任何一項失敗時印出 `FAIL` 與細節，結束碼 1。上面的輸出是在原始碼樹裡執行 `python3 guide/check_example.py` 的結果。

## 3.10　這一章用到的東西

| 步驟 | IDE | 命令列 |
|---|---|---|
| 新增專案 | 檔案 → 新增專案…（範本「Peri 讀取、Main 使用」） | 建立資料夾與 `.acproj` |
| 板子描述 | 檔案 → 硬體 → 新增硬體描述…；硬體設計器 | `asmhw check`／`asmhw gen board.achw` |
| 加檔案 | 專案面板右鍵 → 新增原始碼檔案…／新增情境…；檔案 → 新增檔案… | 編輯器 |
| 建置 | F7；建置摘要面板 | `asmc --artifacts --eeprom --list --map --dbg --hex --fetch-time --summary …` |
| 模擬與自動檢查 | （情境腳本沒有執行按鈕） | `asmsim … --env … --scenario …` |
| 除錯 | F9、F5、F10；狀態／記憶體／CSR 面板；速度下拉「全速」 | 情境腳本的 `break`、`step`、`expect_pc` |
| 虛擬 sensor | 模擬器分頁（Ctrl+Shift+M）的裝置卡片；硬體設計器改 `gen` 一列 | `asmsim --record`、`--dump`；改 `.achw` 後 `asmhw gen` |
| EEPROM | 建置 → 產生／驗證／反組譯 EEPROM 燒錄檔… | `asmdis --eeprom … --check`、`asmsim --verify-eeprom`、`asmsim --eeprom` |
