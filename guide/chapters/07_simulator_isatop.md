# 第 7 章 模擬器分頁與 ISA Top

這一章介紹 IDE 的「模擬器」分頁：上半是 **ISA Top 架構圖**（把 Main、Peri 兩個 sequencer 與它們共用的硬體畫成方塊，執行時每個方塊即時顯示模擬器的數值），下半是 **執行狀態時間軸**。你會學到：

- 每個方塊代表什麼、方塊裡每一列顯示什麼、點它會開什麼；
- 怎麼在方塊上設定硬體參數，改完之後模擬結果**哪裡變、變多少**；
- `.simparams` 參數檔與 **全部 71 個參數**（名稱、意義、單位、初始值、範圍、屬於哪個方塊、還能在哪裡設定）；
- 時間軸、執行時序怎麼算、倒轉、軌跡環形緩衝與連線、裝置卡片；
- 用命令列 `asmsim` 證明「改一個參數，週期數真的跟著變」。

> 介面文字以繁體中文介面為準，括號內是英文介面的原文。切換語言：設定（Settings）→ 一般（General）→ 語言（Language），或 檢視（View）→ 語言（Language）。
> 本章的「預期結果」都假設：**剛啟動 IDE、還沒有改過任何模擬器參數**，「預設取指方式」是出廠值（每道指令都從 I2C EEPROM 讀出），而且沒有開啟其他專案。原因見 7.4.5 最後的「注意」。

---

## 7.1 先弄懂三件事

### 7.1.1 模擬器跑的是「硬體行為模型」

模擬器同時執行兩個 sequencer：**Main**（MOV、ALU、EXEC_CSR、BR）與 **Peri**（EXEC_XFER、EXEC_PUB、EXEC_CSR、BR），兩者共用一個週期計數器（單位是 **ISA 週期**，預設 27 MHz）。同一個週期兩邊都能動時，計時事件最先，其次 Main，再來 Peri（參數 `sim.tie_order` 可對調）。

### 7.1.2 預設每道指令都要先從 I2C EEPROM 讀出來

預設（`fetch.source = eeprom`、`fetch.read_mode = sequential`）兩個 Decoder 執行每道指令前，都先經 400 kHz 的 I2C 匯流排從 EEPROM 讀出它的程式碼位元組、描述子、常數，**一道指令要花幾千個週期**。所以範例 01 只有 52 道指令，卻在第 389,165 週期才停機；把取指改成不花時間（`fetch.read_mode = instant`）就變成第 122 週期（7.15 節實際跑給你看）。

### 7.1.3 所有「影響時間」的數字都是參數

指令延遲、時脈、計時器、I2C、仲裁器、取指方式……共 **71 個參數**，全部有初始值（規劃值）。沒設定就用初始值；上 FPGA 量到實際值後再改。參數可以在 ISA Top 方塊上改、在「所有參數」視窗改、在「快速參數」改、寫在 `.simparams` 檔，或在命令列用 `asmsim --param`。

---

## 7.2 打開模擬器分頁

有四種開法，結果都一樣（同一個視窗只會有一個「模擬器」分頁）：

| 方法 | 操作 |
|---|---|
| 選單 | 除錯（Debug）→ 模擬器（Simulator） |
| 快捷鍵 | `Ctrl+Shift+M` |
| 狀態列 | 按一下狀態列上的「參數：…（Parameters: …）」按鈕 |
| 專案樹 | 雙擊專案裡的 `.simparams` 檔 |

**實際操作（範例 01）**

1. 先把範例 01 複製出來再開：檔案（File）→ 新增專案…，在精靈第 1 頁的「範例專案」選 `01 hello csr`，建立到你自己的資料夾（第 2 章 2.2）。不要直接開 `sample` 裡的原件：Rocky 的 RPM 上那裡是唯讀的（建置寫不進 `out/`），Windows 上會改到原件（10.0.2）。
   - 看到：精靈建立的專案開啟並自動建置。這個範例建置結果是 0 個錯誤、0 個警告（命令列驗證見第 10 章的 `asmc` 範例）。
   - 狀態列的參數按鈕顯示「**參數：初始值**（Parameters: initial values）」：這個專案沒有 `.simparams`，也還沒改過任何參數。
2. 按 `Ctrl+Shift+M`。
   - 看到：多出一個分頁，標題「**模擬器**（Simulator）」。
   - 分頁上半：標題列左邊是粗體的「**ISA Top 架構圖**（ISA Top）」，旁邊一行琥珀色提示「開始除錯 (F5) 才能即時看到這張圖：下面的數值是模擬器目前持有的內容。」，下面是架構圖，每個方塊的數值列都是「-」（還沒有在除錯）。
   - 分頁下半（時間軸）：摘要第一行「**Main：11 條指令，Peri：0 條指令；停在週期 100000**」，第二行「**與基準相同：沒有任何一個週期不同。**」
   - 為什麼是 11 條、100000？時間軸在你沒有除錯時，會用目前的參數**另外跑一次**模擬器，最多跑「週期上限」欄的 100000 週期。範例 01 每道指令要先讀 EEPROM（數千週期），所以 10 萬週期內 Main 只跑了 11 條。「基準」是用**初始值**跑的同一次，目前沒有改任何參數，所以兩次完全相同。

![模擬器分頁：範例 01，尚未除錯](figures/sim_tab_overview.png)

---

## 7.3 分頁的版面

整頁是上下兩塊（中間的分隔線可以拖曳調整高度）：

### 7.3.1 上半：ISA Top 標題列

由左到右：

| 元件 | 英文原文 | 作用 |
|---|---|---|
| ISA Top 架構圖 | ISA Top | 標題 |
| 琥珀色提示 | Start debugging (F5)… | 還沒除錯時提醒你數值是「-」 |
| 編輯版面（可按下／彈起） | Edit layout | 進入版面編輯模式，見 7.8 |
| 版面 ▾ | Layout | 版面選單：復原上一個變更、全部重新繞線、重設版面、匯出版面檔…、匯入版面檔…、改用內建版面 |
| 時間軸（可按下／彈起） | Time line | 顯示或隱藏下半整塊；設定會記住（設定鍵 `simulator.timeline`，預設顯示） |
| 所有參數… | All parameters... | 開「模擬器參數」視窗，見 7.5 |
| 符合寬度 | Fit width | 圖的整個寬度放進視窗，字比較大，其餘用捲動 |
| 整張 | Fit | 整張圖放進視窗（在圖的空白處雙擊也一樣；`Ctrl+滾輪` 縮放） |
| 100% | 100% | 原始大小 |

**實際操作：收起時間軸**

1. 按標題列的「時間軸」。
   - 看到：下半整塊（執行控制、摘要、時間軸、表格）消失，架構圖佔滿整頁。
2. 再按一次「時間軸」。
   - 看到：下半回來。

### 7.3.2 下半：執行狀態（時間軸）

見 7.10。

---

## 7.4 ISA Top 架構圖：每個方塊

### 7.4.1 怎麼看一個方塊

- **標題列**：方塊名稱。標題右邊有 **⚙** 的方塊「有自己的參數」，按右鍵可以設定；⚙ 平常是半透明白色，**這個方塊的任何一個參數和初始值不同時，⚙ 變成琥珀色**。
- **數值列**：每一列左邊是名稱、右邊是模擬器目前的值。還沒除錯時是「-」。旗標顯示「● on」或「○ off」；位元組區域顯示十六進位位元組，例如 `05 00`；PC 顯示 `0x0012` 這種四位數十六進位。
- **除錯時**：某一列的值改變，那一列會**淡黃色閃一下**；執行一條指令時，它經過的**連線亮起**（Main 琥珀色、Peri 青色，帶流動虛線，約 0.7 秒淡出），對應的 Decoder 方塊外框閃一圈。「單步焦點」所在的 Decoder 標題列右邊有 **STEP ▶** 標籤。
- **滑鼠停在方塊上**：顯示說明；有參數的方塊多一行「按右鍵：設定參數…（共 N 個參數）」。
- **滑鼠停在連線上**：顯示連線名稱（例如 `EXEC_CSR`、`READ`）。
- **左鍵點方塊**：有對應位置的方塊會跳過去（下表「點一下」欄）；Decoder 方塊在除錯中會跳到它正在執行的那一行，沒在除錯時狀態列顯示「請先開始除錯，才看得到 Main decoder 在哪一行」。

### 7.4.2 方塊一覽（內建版面）

內建版面共 19 個方塊，分 Main、Peri、共用三組。

**Main**

| 方塊（標題） | 代表什麼 | 數值列 | 點一下 | ⚙ 參數數 |
|---|---|---|---|---|
| ISA Main Code | Main 程式：組合語言、描述子表、常數池 | PC；image（固定文字「tables + pool」） | 跳到 Main 正在執行的那一行 | — |
| Main-instruction Decoder | 執行 MOV、ALU、EXEC_CSR、BR | PC；next（下一條指令）；executed（已執行指令數）；fault（錯誤碼，沒有時 `none`）；does（固定文字） | 跳到 Main 正在執行的那一行 | 8 |
| ALU | iopa／iopb／oalu 與 ALU 狀態 | OPA、OPB、OUT（各 2 位元組）；cmp_true、zero、negative | 開「狀態」面板 | — |
| MAIN_SCRATCHPAD | Main 的暫存區（32 位元組） | [0..7]、[8..15]、[16..23]、[24..31] | 開「記憶體」面板 | — |
| Main Status Flag | BR 能測的條件 | PERI_RESULT_VALID、VBLANK_OPEN、MAIN_TIMER_DONE、FRAME_END_EVT、PGL_PENDING、ALU_CMP_TRUE | 開「訊號」面板 | 4 |
| MAIN_CSR_DATA_BUF | EXEC_CSR READ 讀回的位元組 | [0..3]、[4..7] | 開「記憶體」面板 | — |
| Frame Timing WCET | 影像時序：消隱視窗與 WCET 暫存器；和 Main Timer 一起放行 Main | VBLANK_OPEN；vblank left（視窗剩餘週期）；wcet_pgl；wcet_ae | 開「訊號」面板 | 9 |
| Main Timer | 由 EXEC_CSR 啟動；BR 輪詢它的 done | period；done；restarts（重新啟動次數） | 開「訊號」面板 | 7 |

**Peri**

| 方塊（標題） | 代表什麼 | 數值列 | 點一下 | ⚙ 參數數 |
|---|---|---|---|---|
| ISA Peri Code | Peri 程式 | PC；image（固定文字「descriptors」） | 跳到 Peri 正在執行的那一行 | — |
| Peri-instruction Decoder | 執行 EXEC_XFER、EXEC_PUB、EXEC_CSR、BR | PC；next；executed；done；error；fault | 跳到 Peri 正在執行的那一行 | 8 |
| Polling / Status Flag | I2C 裝置狀態輪詢與 Peri Timer | poll.ready、poll.arm、poll.timeout；poll_mask | 開「訊號」面板 | 4 |
| PERI_RX_BUF | EXEC_XFER READ 收到的位元組 | [0..7]、[8..15] | 開「記憶體」面板 | — |
| result_slot  (to Main) | EXEC_PUB 把 rx_buf 複製到這裡，Main 用 MOV 取走 | valid、busy、overrun；service_id；data[0..5] | 開「記憶體」面板 | 2 |
| Peri Timer | 由 EXEC_CSR 啟動；Peri 的 BR 輪詢 TIMER_DONE | period；done；restarts | 開「訊號」面板 | 7 |

**共用**

| 方塊（標題） | 代表什麼 | 數值列 | 點一下 | ⚙ 參數數 |
|---|---|---|---|---|
| Main/Peri CSR Arbiter | 兩個 Decoder 經它存取 CSR；先到先得，同時到 Main 先 | busy；Main waited、Peri waited（累計等待週期） | （無） | 2 |
| CSR | 程式命名的 CSR | 前 5 個 CSR，格式「名稱=0xNN」 | 開「CSR」面板 | 1 |
| Data Xfer | EXEC_XFER、EXEC_PUB 與 Main 讀結果槽共用的資料通道 | busy | （無） | 2 |
| i2ch | CSR → i2ch → i2cm_top | （無數值列） | （無） | 1 |
| i2cm_top | I2C 主控端 | （無數值列） | （無） | 4 |
| I2C device / EEPROM | 環境檔的 I2C 裝置，以及兩個 Decoder 取指令的 EEPROM | bus（固定文字「I2C」）；cycle（目前週期） | （無） | 4 |

### 7.4.3 連線與「一條指令點亮哪些線」

| 指令 | 點亮的連線（依序） | 一起閃的方塊 |
|---|---|---|
| Main `MOV` | descriptor → MOV（Decoder→Scratchpad）→ Scratchpad→ALU | （MOV 文字裡寫到的區域） |
| Main `MOV MAIN_CSR_DATA_BUF…` | descriptor → MOV → buffer→Scratchpad 的 MOV 線 → Scratchpad→ALU | |
| Main `ALU` | descriptor → Decoder→ALU → status（ALU→Status Flag） | ALU、Main Status Flag |
| Main `EXEC_CSR` | descriptor → EXEC_CSR → Arbiter→CSR | CSR Arbiter、CSR |
| Main `EXEC_CSR READ…` | 同上，再加 READ（Arbiter→MAIN_CSR_DATA_BUF） | CSR Arbiter、CSR、MAIN_CSR_DATA_BUF |
| Main `BR` | descriptor → BR（Status Flag→Decoder） | Main Status Flag |
| Main `JMP`／`CALL`／`RET`／`CASCADE` | descriptor | （CASCADE：Main Status Flag） |
| Peri `EXEC_XFER` | descriptor → Peri 匯流排 → EXEC_XFER → Data Xfer→i2ch → i2ch→i2cm_top → I2C → READ（到 PERI_RX_BUF） | Data Xfer、i2ch、i2cm_top、I2C device、PERI_RX_BUF |
| Peri `EXEC_PUB` | descriptor → READ → EXEC_PUB（rx→slot）→ to Main | PERI_RX_BUF、result_slot |
| Peri `EXEC_CSR` | descriptor → Peri 匯流排 → EXEC_CSR → Arbiter→CSR | CSR Arbiter、CSR |
| Peri `BR` | descriptor → BR（Polling→Decoder） | Polling / Status Flag |

### 7.4.4 裝置卡片

環境檔裡每個 `kind = virtual` 的 I2C 裝置（以及即時轉送、重播的裝置）在圖的下方有一張**卡片**，一條線從 i2cm_top 接到卡片區。沒有這種裝置的專案（例如範例 01、14）**不畫卡片**。詳見 7.14。

### 7.4.5 在方塊上設定參數（一步一步）

**範例 01：改「I2C device / EEPROM」的取指方式**（前提：7.2 的步驟 1、2 已做，參數仍是初始值）

1. 在架構圖**右下角**標題為「**I2C device / EEPROM**」的方塊上按**右鍵**。
   - 看到：選單有「**設定參數…**（Set parameters...）」（可按）、分隔線、「**整體參數（時脈、速度、排程）…**」、「**所有參數…**」。這個方塊沒有對應的面板，所以沒有「開啟它的面板」。

   ![在 I2C device / EEPROM 方塊上按右鍵的選單](figures/isatop_context_menu.png)

2. 按「設定參數…」。
   - 看到：滑鼠旁跳出一個小視窗，標題「**I2C device / EEPROM：參數**」，列出 4 列，每列依序是：參數名稱、編輯器、單位、「初始值 …」、↺：

     | 參數 | 編輯器目前值 | 灰字 |
     |---|---|---|
     | `fetch.source` | 下拉 `eeprom` | 初始值 eeprom |
     | `fetch.read_mode` | 下拉 `sequential` | 初始值 sequential |
     | `fetch.transaction_overhead` | 數字 `2`，單位「ISA 週期」 | 初始值 2 |
     | `boot.load` | 下拉 `i2c` | 初始值 i2c |

   - 下方說明欄：小視窗打開時游標在第一列的編輯器上，所以說明欄一開始就是第一個參數（`fetch.source`）的說明：粗體參數名、範圍（`eeprom | sram | frontend`）與中文用途（「兩個解碼器從哪裡取指：…」）。在 FPGA 上有量法的參數，說明最後還有一段「在 FPGA 上：」。滑鼠移到（或游標移到）另一列時，說明欄換成那個參數。（沒有任何一列有焦點時，說明欄是「把滑鼠移到參數上，可以看到它的作用與在 FPGA 上的量法。」）
   - 最下面兩顆按鈕：「所有參數…」「關閉」。

   ![I2C device / EEPROM 的參數小視窗](figures/isatop_dev_params_dialog.png)

3. 把 `fetch.read_mode` 的下拉改成 **`instant`**。
   - 看到（約 0.25 秒內，時間軸自動重跑一次）：
     - 時間軸摘要第一行：「**Main：52 條指令，Peri：0 條指令；停在週期 122**」
     - 第二行：「**與基準相比：結束時間移動 -99878 週期  ·  Main: 最多位移 94217 週期，最後 -94217，從第 1 條指令開始，兩次的程式在第 12 條指令分岔（只比到那裡）**」
     - 下方表格列出 11 列（被移動的指令），第一列：定序器 `Main`、# `1`、指令 `EXEC_CSR WRITE8 AE_CTRL, 0x01`、基準週期 `7294`、週期 `0`、位移 `-7294`（藍字，負數＝變早）。
     - 「I2C device / EEPROM」方塊的 ⚙ 變成**琥珀色**。
     - 狀態列參數按鈕變成「**參數：1 項已更改 \***」（`*` 表示這些值沒有存到檔案）。
   - 為什麼：取指令不再花匯流排時間，整個程式在 122 週期就跑完（52 條指令、停機）；基準（初始值）在 10 萬週期上限內只跑了 11 條。兩次的前 11 條是同一串指令，所以「從第 1 條開始位移」；第 12 條以後基準沒有資料，所以說「在第 12 條指令分岔」。這和命令列 `asmsim --param fetch.read_mode=instant` 的結果（停在第 122 週期）一致，見 7.15。

   ![fetch.read_mode 改成 instant 之後的時間軸](figures/execution_after_instant.png)

4. 按同一列右邊的 **↺**。
   - 看到：下拉回到 `sequential`，⚙ 回到半透明白色，時間軸摘要回到「Main：11 條指令，Peri：0 條指令；停在週期 100000」與「與基準相同：沒有任何一個週期不同。」狀態列變成「**參數：初始值 \***」（值已回到初始值，但仍標示和檔案不同；這個專案沒有參數檔）。
5. 按「關閉」。

**範例 01：改 i2cm_top 的 I2C 時脈**（接續上面，參數已回到初始值）

1. 在「**i2cm_top**」方塊（Data Xfer 下方）按右鍵 →「設定參數…」。
   - 看到：標題「**i2cm_top：參數**」，4 列：`clock.i2c_hz`（400000，Hz）、`i2c.ack_delay`（0，ISA 週期／位元組）、`i2c.stretch`（0，ISA 週期／位元組）、`i2c.turnaround`（0，ISA 週期）。
2. 在 `clock.i2c_hz` 的數字框全選、輸入 `1000000`、按 `Enter`。（數字框要按 Enter 或離開欄位才生效，打字途中不會套用。）
   - 看到：時間軸摘要變成「**Main：32 條指令，Peri：0 條指令；停在週期 100000**」與「**與基準相比：結束時間移動 0 週期  ·  Main: 最多位移 56502 週期，最後 -56502，從第 1 條指令開始，兩次的程式在第 12 條指令分岔（只比到那裡）  ·  事件與匯流排傳輸最多移動 56502 週期**」。表格第一列：`Main`、`1`、`EXEC_CSR WRITE8 AE_CTRL, 0x01`、`7294`、`2920`、`-4374`。i2cm_top 的 ⚙ 變琥珀色。
   - 為什麼：I2C 快 2.5 倍，讀一條指令從 7,294 週期降到 2,920 週期（這正是 `asmc` 的 WCET 輸出「7294 → 2920 fetching」那兩個數字，見 7.15），所以同樣 10 萬週期內 Main 跑了 32 條。
3. 按 ↺ 還原，再按「關閉」。

**範例 14：改 Peri Timer 的計時器時脈**（另一個專案；前提：重新啟動 IDE，見下面的「注意」）

1. 同樣用新增專案精靈的「範例專案」把 `14 main peri sim` 複製成一個新專案並開啟，再按 `Ctrl+Shift+M`。
   - 看到：狀態列「**參數：2 項已更改 · main_peri.simparams**」（專案的參數檔設了 `frame.wcet_pgl = 120` 與 `i2ch.overhead = 4`）。
   - 時間軸摘要：「**Main：7 條指令，Peri：6 條指令；停在週期 100000**」與「**與基準相比：結束時間移動 0 週期  ·  Main: 沒有位移  ·  Peri: 沒有位移  ·  事件與匯流排傳輸最多移動 4 週期**」（「Main:」「Peri:」後面是半形冒號，畫面上就是這樣）——4 週期就是 `i2ch.overhead = 4`（每筆 EXEC_XFER 晚 4 週期開始）。
   - 「Frame Timing WCET」與「i2ch」兩個方塊的 ⚙ 已經是琥珀色。
2. 在左下方「**Peri Timer**」方塊按右鍵 →「設定參數…」。
   - 看到：標題「**Peri Timer：參數**」，7 列：`clock.timer_hz`（13500000）、`timer.prescaler`（free_running）、`timer.count`（n）、`timer.phase`（0）、`timer.peri.clock_div`（0）、`timer.peri.start_latency`（0）、`timer.peri.done_latency`（0）。
3. `clock.timer_hz` 全選、輸入 `6750000`、`Enter`。
   - 看到：摘要第二行變成「…**事件與匯流排傳輸最多移動 1200 週期**」；「Peri Timer」**和「Main Timer」**的 ⚙ 都變琥珀色（兩個計時器共用 `clock.timer_hz`）；狀態列「**參數：3 項已更改 · main_peri.simparams \***」（`*`＝參數檔的內容已在 IDE 裡改了、尚未存檔）。
   - 為什麼：Peri 程式把計時器設成 600 tick。原本 13.5 MHz＝每 tick 2 個 ISA 週期，改成 6.75 MHz＝每 tick 4 週期，600 tick 多等 600 × 2 = 1200 週期，所以計時器到期與之後的匯流排傳輸往後移 1200 週期。命令列驗證（取指不花時間時，Peri 發佈從第 6,686 週期變成第 7,884 週期）見 7.15。
4. 按 ↺ 還原（狀態列回到「參數：2 項已更改 · main_peri.simparams \*」），再按「關閉」。**不要存檔**，讓參數檔保持原樣（7.5 還要用）。

> **注意**：專案沒有 `.simparams` 時，參數值會**保留上一個專案的設定**（只有換到另一個**有**參數檔的專案時，才會重新讀參數）。所以要得到上面寫的數字，請從剛啟動的 IDE 開始，或先在「所有參數」視窗按「全部還原」。

### 7.4.6 整體參數（不屬於任何方塊）

在架構圖的**空白處**（不是方塊、不是卡片）按右鍵：選單只有「整體參數（時脈、速度、排程）…」與「所有參數…」。按前者，跳出標題「**整體參數**」的小視窗，4 列：`clock.cpu_hz`（27000000，Hz）、`sim.speed`（1000，ISA 週期／秒）、`sim.tie_order`（main_first）、`sim.fault_stops`（domain）。用法和方塊的小視窗相同。

### 7.4.7 積木上的參數（指令參數）

積木編輯器裡，在積木上按右鍵 →「設定參數…」，跳出「**（積木名稱）：指令參數**」小視窗，分兩段：「**指令週期（MOV）**」列出這道指令自己的週期參數，「**相關參數（周邊硬體、解碼器）**」列出會影響它的其他參數。哪道指令對應哪些參數，見 7.7 表格最右欄。積木的操作見第 4 章。

---

## 7.5 「所有參數」視窗（模擬器參數）

開法：ISA Top 標題列「所有參數…」、方塊小視窗的「所有參數…」、架構圖右鍵「所有參數…」，或在模擬器分頁按 `Ctrl+F`（直接把游標放在搜尋框）。視窗標題「**模擬器參數**（Simulator parameters）」。

| 區域 | 內容 |
|---|---|
| 上方按鈕 | 載入...（Load...）、儲存（Save）、另存為...（Save As...）、全部還原（Reset all）、用這些參數重新開始（Restart with these parameters，只在除錯中有作用：停止並以目前參數從週期 0 重新開始） |
| 檔案列 | 參數檔名稱；沒有檔案時顯示「（沒有檔案：這些值不會被儲存）」；有未存的修改時後面加「● 已更改」 |
| 搜尋框 | 提示文字「搜尋參數 (Ctrl+F)  —  按 Enter 直接編輯第一個符合的」；名稱、群組、單位、說明都比對，多個字要全部符合；中英文都可 |
| 只看有改的 | 勾選後只列出「有設定且（值和初始值不同，或狀態不是 planning，或有備註）」的參數 |
| 表格 | 依群組分組；欄位：參數、值、單位、初始值、狀態、備註。雙擊「值」直接改（數字、true/false、選項）；和初始值不同的值以**粗體橘色**顯示；「狀態」可選 planning／measured／confirmed（measured 綠字、confirmed 藍字）；「備註」沒寫時以淡色顯示參數用途；釘選到快速參數的參數名稱前有 ★ |
| 右鍵選單 | 還原為初始值、釘選到快速參數／從快速參數取消釘選 |
| 下方說明 | 選到的參數：名稱、範圍、單位、用途、在 FPGA 上怎麼量 |

**實際操作（範例 14，接續 7.4.5 第 4 步之後）**

1. 按 ISA Top 標題列「所有參數…」。
   - 看到：「模擬器參數」視窗；檔案列「main_peri.simparams  ● 已更改」（剛才改過又還原，緩衝區仍標為已更改）。
2. 勾「只看有改的」。
   - 看到：只剩兩個群組：「影像時序」下的 `frame.wcet_pgl`（值 `120`，粗體橘色）、「I2C 路徑」下的 `★ i2ch.overhead`（值 `4`，粗體橘色；★ 表示它在預設的快速參數裡）。備註欄是參數檔裡寫的備註（例如「暫定值，待量測」）。
3. 取消勾選，關閉視窗。

![模擬器參數視窗（只看有改的）](figures/all_params_changed_only.png)


---

## 7.6 快速參數與速度

### 7.6.1 快速參數（`Ctrl+Shift+P`）

除錯（Debug）→ 快速參數...（Quick Parameters...），任何分頁都能開。上面是搜尋框（「搜尋參數（名稱、群組、功能說明）」），下面「**已釘選**」列出常用參數，預設 11 個：`sim.speed`、`main.fetch_cycles`、`peri.fetch_cycles`、`csr.access_main`、`csr.access_peri`、`latency.alu`、`clock.timer_hz`、`timer.prescaler`、`i2c.stretch`、`i2ch.overhead`、`reset.boot_cycles`。搜尋時顯示「符合的參數」前 14 個。每列右邊：★ 釘選／取消、↺ 回到初始值、→ 在「所有參數」視窗中顯示。

### 7.6.2 模擬速度

`sim.speed` 只決定**畫面上**模擬器跑多快（每秒幾個 ISA 週期），**不改變程式的行為與時間**。除錯工具列有「速度：」下拉（選項：全速、每秒 100000 週期、每秒 10000 週期、每秒 1000 週期、每秒 100 週期、每秒 10 週期、每秒 1 週期，也可直接輸入數字，`0` 或 `full`＝全速）；除錯選單「加快」（`Ctrl+Alt+↑`）、「減慢」（`Ctrl+Alt+↓`）。選了之後狀態列顯示「模擬器速度：全速」或「模擬器速度：每秒 N 週期」。預設 1000：範例 01 要約 6.5 分鐘才跑完 389,165 週期，所以下面的除錯步驟都先設成全速。

### 7.6.3 預設取指方式

除錯 → 預設取指方式（Default Fetch Model）兩個選項：「每道指令都從 I2C EEPROM 讀出（依硬體的口述說明）」＝`eeprom`（出廠值）、「開機時把程式載入 SRAM（依規格 v31）」＝`frontend`。這是 IDE 的使用者設定，不寫進專案；專案的 `.simparams` 自己設了 `fetch.source` 時以專案為準，選單最下面一行顯示「目前使用：…」或「這個專案自己設定了 fetch.source：…」。

---

## 7.7 `.simparams` 檔與全部參數

### 7.7.1 檔案格式

`.simparams` 是文字檔，只列出**和初始值不同**的參數：

```ini
; 模擬器的硬體參數：只列出與初始值（規劃值）不同的項目。
; 每個參數上方的註解說明它的用途；註解在每次存檔時重新寫入。
; 在 FPGA 上量測之後：KEY.status = measured（或 confirmed）　KEY.note = 量測方式
[params]
; Frame Timing 的 WCET：PGL 提交最壞要花的時間（消隱視窗剩餘時間不少於它，PGL_COMMIT_ELIGIBLE 才成立）
; (單位： ISA cycles; 初始值： 0; 範圍： 0 .. 2147483647)
frame.wcet_pgl = 120
frame.wcet_pgl.note = 暫定值：400 kHz 下真正的上界是 17,634 個週期（比 14,362 個週期的視窗還長），見 README
; 從 EXEC_XFER 到 I2C 主控端開始動作的額外週期（i2ch 方塊）
; (單位： ISA cycles; 初始值： 0; 範圍： 0 .. 1000000)
i2ch.overhead = 4
i2ch.overhead.note = 暫定值，待量測
```
（這是 `sample/14_main_peri_sim/main_peri.simparams` 的原文。）

- `KEY = 值`：數字可寫十進位、`0x..`、負數；開關寫 true／false（也接受 on／off、yes／no、1／0）；選項寫名稱。
- `KEY.status = planning | measured | confirmed`：值的來源（規劃值／FPGA 實測／已對照 RTL）。
- `KEY.note = 文字`：備註。
- `;` 與 `#` 開頭是註解，讀檔時略過。**IDE 每次存檔都依當時的介面語言重寫所有註解**，你手寫的註解不會保留；要留的說明請寫在 `KEY.note`。
- 專案檔 `.acproj` 用 `simparams = 檔名` 指定；「所有參數」視窗的「另存為...」存在專案資料夾內時會自動寫進這一行。

### 7.7.2 優先順序

後者蓋前者：**初始值 → 環境檔的 `[latency]`、`[timing]`、`[bus i2c]`、`[sim]` 區段 → 環境檔的 `[params]` 區段 → IDE 的參數（`.simparams`）／命令列 `--params`、`--param`**。命令列 `--param` 又比 `--params` 優先。

另外：週期模型的參數（`latency.*`、`clock.cpu_hz`、`clock.i2c_hz`）與取指參數也會交給組譯器算 WCET；但**環境檔**裡的 `[latency]`、`[bus i2c]`、`[params]` 不會進到建置（只影響模擬器）。

### 7.7.3 全部 71 個參數

說明：「意義」是 IDE 中文介面顯示的用途；「ISA Top 方塊」是右鍵「設定參數…」會列出它的方塊；「其他設定處」是積木右鍵「設定參數…」會列出它的指令（本身＝列在「指令週期」段，相關＝列在「相關參數」段）。**每個參數都可以**在「所有參數」視窗、快速參數、`.simparams`、`asmsim --param`／`--params` 設定；`asmc --param`／`--params` 也接受全部參數，但只有週期模型（`latency.*`、`clock.cpu_hz`、`clock.i2c_hz`）與取指相關的參數會影響它算的週期數與 WCET，映像檔永遠不受影響。所有參數目前都被模擬器使用（目錄中沒有標成「尚未被模擬器使用」的參數）。

#### 指令延遲（Instruction latency）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `latency.br_cond` | BR.COND 一道指令的執行週期（條件成立與否相同） | ISA 週期 | 1 | 0 … 100000 | — | JMP／CALL／RET／BR…（本身） |
| `latency.cascade` | CASCADE_BEGIN／CASCADE_END 一道指令的執行週期 | ISA 週期 | 1 | 0 … 100000 | — | CASCADE_BEGIN／END（本身） |
| `latency.alu` | ALU 加、減、比較、邏輯、移位一道指令的執行週期 | ISA 週期 | 1 | 0 … 100000 | — | ALU（非 MUL，本身） |
| `latency.mul` | ALU 乘法一道指令的執行週期 | ISA 週期 | 2 | 0 … 100000 | — | ALU MUL（本身） |
| `latency.mov_setup` | MOV 的固定週期（MOV 的執行週期＝固定週期＋每位元組週期 × 長度） | ISA 週期 | 1 | 0 … 100000 | — | MOV（本身） |
| `latency.mov_byte` | MOV 每搬一個位元組的週期 | ISA 週期 | 1 | 0 … 100000 | — | MOV、從結果槽的 MOV（本身） |
| `latency.slot_consume_setup` | 從 PERI_RESULT_SLOT 取用結果的 MOV 的固定週期（總週期＝固定週期＋每位元組週期 × 長度） | ISA 週期 | 2 | 0 … 100000 | — | 從 PERI_RESULT_SLOT 的 MOV（本身） |
| `latency.csr_access` | 一次 CSR 存取的週期（單位元組 EXEC_CSR＝1＋存取；SET8／CLR8 讀改寫＝1＋2 × 存取） | ISA 週期 | 2 | 0 … 100000 | — | 單位元組 EXEC_CSR（本身） |
| `latency.csr_byte` | 多位元組 EXEC_CSR 每個位元組的週期 | ISA 週期 | 2 | 0 … 100000 | — | EXEC_CSR WRITE_SP／READ_BUF（本身） |
| `latency.csr_done` | 多位元組 EXEC_CSR 結尾的週期 | ISA 週期 | 1 | 0 … 100000 | — | EXEC_CSR WRITE_SP／READ_BUF（本身） |
| `latency.pub_setup` | EXEC_PUB 的固定週期（總週期＝固定週期＋每位元組週期 × 長度） | ISA 週期 | 2 | 0 … 100000 | — | EXEC_PUB（本身） |
| `latency.pub_byte` | EXEC_PUB 每發佈一個位元組的週期 | ISA 週期 | 1 | 0 … 100000 | — | EXEC_PUB（本身） |
| `latency.event_dispatch` | 事件派送時轉向處理程序向量所花的週期 | ISA 週期 | 2 | 0 … 100000 | — | 帶 safe 的 BR（相關） |
| `latency.eret` | BR.ERET 回到返回位址所花的週期 | ISA 週期 | 2 | 0 … 100000 | — | BR.ERET（本身） |
| `latency.xfer_issue` | EXEC_XFER 發出交易的固定週期（不含匯流排上的時間） | ISA 週期 | 2 | 0 … 100000 | — | EXEC_XFER（本身） |

#### 時脈（Clocks）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `clock.cpu_hz` | ISA 時脈的頻率（規格 14.1）；所有「週期」都以它為單位 | Hz | 27000000 | 1000 … 1000000000 | （空白處）整體參數 | — |
| `clock.i2c_hz` | I2C 匯流排時脈的頻率；決定 EXEC_XFER 與從 EEPROM 取指的時間（27 MHz 下 400 kHz＝每個 SCL 脈衝 67.5 個 ISA 週期） | Hz | 400000 | 1000 … 10000000 | i2cm_top | EXEC_XFER（相關） |
| `clock.timer_hz` | Main 與 Peri 兩個計時器共用的計數時脈（13.5 MHz＝ISA 時脈除以 2，即每個 tick 2 個 ISA 週期） | Hz | 13500000 | 1000 … 1000000000 | Main Timer、Peri Timer | — |

#### 影像時序（Frame timing）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `timing.frame_cycles` | 一個畫面的長度；0＝沒有畫面時序（FRAME_END_EVT 不會發生） | ISA 週期 | 0 | 0 … 2147483647 | Frame Timing WCET | — |
| `timing.vblank_start` | 垂直消隱視窗在畫面中的起點 | ISA 週期 | 0 | 0 … 2147483647 | Frame Timing WCET | — |
| `timing.vblank_len` | 垂直消隱視窗的長度 | ISA 週期 | 0 | 0 … 2147483647 | Frame Timing WCET | — |
| `timing.line_cycles` | 一行的長度；0＝沒有行時序 | ISA 週期 | 0 | 0 … 2147483647 | Frame Timing WCET | — |
| `timing.hblank_start` | 水平消隱視窗在一行中的起點 | ISA 週期 | 0 | 0 … 2147483647 | Frame Timing WCET | — |
| `timing.hblank_len` | 水平消隱視窗的長度 | ISA 週期 | 0 | 0 … 2147483647 | Frame Timing WCET | — |
| `frame.wcet_pgl` | Frame Timing 的 WCET：PGL 提交最壞要花的時間（消隱視窗剩餘時間不少於它，PGL_COMMIT_ELIGIBLE 才成立） | ISA 週期 | 0 | 0 … 2147483647 | Frame Timing WCET | — |
| `frame.wcet_ae` | Frame Timing 的 WCET：AE 提交最壞要花的時間（AE_COMMIT_ELIGIBLE 的門檻） | ISA 週期 | 0 | 0 … 2147483647 | Frame Timing WCET | — |
| `frame.wcet_line` | Frame Timing 的 WCET：行提交最壞要花的時間（LINE_COMMIT_ELIGIBLE 的門檻） | ISA 週期 | 0 | 0 … 2147483647 | Frame Timing WCET | — |

#### 模擬器速度（Simulator pace）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `sim.speed` | IDE 讓模擬器以多快的速度執行（真實時間每秒幾個 ISA 週期），只為了方便觀看：20～100 可以逐道指令跟著看，0＝全速。不影響程式的行為與時序 | ISA 週期／秒 | 1000 | 0 … 1000000000 | （空白處）整體參數 | — |

#### 排程（Scheduling）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `sim.tie_order` | 兩個 sequencer 在同一週期都可以執行時誰先（計時事件永遠最先）。I2C 匯流排、CSR 仲裁器、Status Flag 各有自己的規則，不由它決定 | — | main_first | main_first ｜ peri_first | （空白處）整體參數 | — |
| `sim.unmapped_csr` | EXEC_CSR 存取環境檔沒有定義的位址時：當成 RAM，或視為 fault | — | ram | ram ｜ fault | CSR | — |
| `sim.fault_stops` | 發生 fault 時只停下那一個 sequencer，或兩個都停 | — | domain | domain ｜ all | （空白處）整體參數 | — |

#### 程式儲存（Program store）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `fetch.source` | 兩個解碼器從哪裡取指：eeprom＝每道指令都經 I2C 從 EEPROM 讀出（依硬體的口述說明）；frontend＝開機把 ROM 載入程式 SRAM、之後從 SRAM 讀（依規格 v31）；sram＝直接用組譯結果、不花時間 | — | eeprom | eeprom ｜ sram ｜ frontend | I2C device / EEPROM | — |
| `boot.load` | fetch.source = frontend 時，開機把兩份映像從 ROM 讀進程式 SRAM 要多久：i2c＝讀六個區域的匯流排時間；instant＝不花時間。載入完成前兩個 sequencer 都停住 | — | i2c | instant ｜ i2c | I2C device / EEPROM | — |
| `frontend.sram_latency` | fetch.source = frontend 時，程式 SRAM 從送出讀取要求到回應的 SRAM 週期數（每個 ISA 週期 2 個 SRAM 週期） | SRAM 週期 | 1 | 1 … 16 | Main-instruction Decoder、Peri-instruction Decoder | — |
| `frontend.sram_policy` | fetch.source = frontend 時，兩個 Frontend 如何共用一個 SRAM 讀取埠：shared＝先到先得、同時則 Main 先；slots＝每個 ISA 週期 Main、Peri 各有一個時槽 | — | shared | shared ｜ slots | Main-instruction Decoder、Peri-instruction Decoder | — |
| `frontend.hold_cycles` | fetch.source = frontend 時，Frontend 在 CMD_HOLD（取下一道指令之前）停留的週期 | ISA 週期 | 0 | 0 … 1000 | Main-instruction Decoder、Peri-instruction Decoder | — |
| `frontend.dec_cycles` | fetch.source = frontend 時，Frontend 在 CMD_DEC（檢查並組成正規化命令）停留的週期 | ISA 週期 | 1 | 0 … 1000 | Main-instruction Decoder、Peri-instruction Decoder | — |
| `frontend.fire_cycles` | fetch.source = frontend 時，Frontend 在 CMD_FIRE（等執行引擎接受要求）停留的週期 | ISA 週期 | 1 | 0 … 1000 | Main-instruction Decoder、Peri-instruction Decoder | — |
| `fetch.read_mode` | fetch.source = eeprom 時，解碼器如何從 EEPROM 讀一道指令：sequential＝每個連續區段一次讀取；per_byte＝每個位元組各自一次讀取；instant＝不花匯流排時間 | — | sequential | sequential ｜ per_byte ｜ instant | I2C device / EEPROM | 每一種指令（相關） |
| `fetch.transaction_overhead` | 解碼器每次讀 EEPROM 的交易額外週期 | ISA 週期 | 2 | 0 … 100000 | I2C device / EEPROM | — |

#### 解碼器（Decoders）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `main.fetch_cycles` | Main 解碼器在每道指令上多花的週期（取描述子與解碼） | ISA 週期 | 0 | 0 … 1000 | Main-instruction Decoder | Main 的每一種指令（相關） |
| `peri.fetch_cycles` | Peri 解碼器在每道指令上多花的週期（取描述子與解碼） | ISA 週期 | 0 | 0 … 1000 | Peri-instruction Decoder | Peri 的每一種指令（相關） |
| `csr.access_main` | Main 這一側一次 CSR 存取的週期；-1＝與 latency.csr_access 相同 | ISA 週期 | -1 | -1 … 100000 | Main-instruction Decoder | Main 單位元組 EXEC_CSR（本身） |
| `csr.access_peri` | Peri 這一側一次 CSR 存取的週期；-1＝與 latency.csr_access 相同 | ISA 週期 | -1 | -1 … 100000 | Peri-instruction Decoder | Peri 單位元組 EXEC_CSR（本身） |
| `reset.boot_cycles` | 從重置結束到兩個 sequencer 執行第一道指令的週期 | ISA 週期 | 0 | 0 … 1000000 | Main-instruction Decoder、Peri-instruction Decoder | — |

#### 事件（Events）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `event.dispatch_extra` | 事件派送在 latency.event_dispatch 之外多花的週期（檢查點取樣、載入向量） | ISA 週期 | 0 | 0 … 100000 | — | 帶 safe 的 BR（相關） |
| `event.eret_extra` | BR.ERET 在 latency.eret 之外多花的週期 | ISA 週期 | 0 | 0 … 100000 | — | BR.ERET（本身） |

#### 計時器（Timers）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `timer.main.clock_div` | Main 計時器的時脈：0＝與另一個計時器一樣數 clock.timer_hz（正常情況）；填數字＝只有這個計時器每隔那麼多個 ISA 週期一個 tick（測試用） | ISA 週期／tick | 0 | 0 … 65535 | Main Timer | — |
| `timer.main.start_latency` | Main 計時器：從啟動它的 EXEC_CSR 到第一個 tick 的週期 | ISA 週期 | 0 | 0 … 1000000 | Main Timer | — |
| `timer.main.done_latency` | Main 計時器：從最後一個 tick 到 BR 看得到完成旗標的週期 | ISA 週期 | 0 | 0 … 1000000 | Main Timer | — |
| `timer.peri.clock_div` | Peri 計時器的時脈：0＝與另一個計時器一樣數 clock.timer_hz（正常情況）；填數字＝只有這個計時器每隔那麼多個 ISA 週期一個 tick（測試用） | ISA 週期／tick | 0 | 0 … 65535 | Peri Timer | — |
| `timer.peri.start_latency` | Peri 計時器：從啟動它的 EXEC_CSR 到第一個 tick 的週期 | ISA 週期 | 0 | 0 … 1000000 | Peri Timer | — |
| `timer.peri.done_latency` | Peri 計時器：從最後一個 tick 到 BR 看得到完成旗標的週期 | ISA 週期 | 0 | 0 … 1000000 | Peri Timer | — |
| `timer.prescaler` | 兩個計時器的 tick 怎麼產生：free_running＝除頻後的時脈一直在跑，tick 落在固定的格線上，等待時間與啟動時機有關；restart＝啟動時除頻器也重新開始，每次等待都剛好是週期 × 每 tick 的週期數 | — | free_running | free_running ｜ restart | Main Timer、Peri Timer | — |
| `timer.count` | 週期設為 N 時實際數幾個 tick：n＝N 個；n_plus_1＝N＋1 個（在下溢時才完成） | — | n | n ｜ n_plus_1 | Main Timer、Peri Timer | — |
| `timer.phase` | 只用於 free_running：重置後第一個 tick 所在的週期（tick 的格線由它起算） | ISA 週期 | 0 | 0 … 65535 | Main Timer、Peri Timer | — |

#### I2C 路徑（I2C path）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `i2ch.overhead` | 從 EXEC_XFER 到 I2C 主控端開始動作的額外週期（i2ch 方塊） | ISA 週期 | 0 | 0 … 1000000 | i2ch | EXEC_XFER（相關） |
| `i2c.ack_delay` | I2C 每個位元組階段在 ACK 上多花的週期 | ISA 週期／位元組 | 0 | 0 … 1000 | i2cm_top | EXEC_XFER（相關） |
| `i2c.stretch` | I2C 每個位元組階段的時脈延展週期 | ISA 週期／位元組 | 0 | 0 … 1000000 | i2cm_top | EXEC_XFER（相關） |
| `i2c.turnaround` | 帶暫存器位址的讀取在換向（重複起始）時多花的週期 | ISA 週期 | 0 | 0 … 1000000 | i2cm_top | EXEC_XFER（相關） |

#### CSR 仲裁器（CSR arbiter）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `csr.arbiter_policy` | Main／Peri 共用的 CSR 仲裁器：先到先得，被占用時另一邊的 EXEC_CSR 要等。兩邊同一週期抵達時由它決定誰先（none＝不模擬競爭） | — | main_first | none ｜ main_first ｜ peri_first ｜ round_robin | Main/Peri CSR Arbiter | EXEC_CSR（相關） |
| `csr.arbiter_penalty` | CSR 仲裁器空出來之後，等待的一方還要多等的週期（交接） | ISA 週期 | 0 | 0 … 100000 | Main/Peri CSR Arbiter | EXEC_CSR（相關） |

#### 資料通道（Data path）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `datapath.contention` | 是否模擬 Data Xfer 的競爭：Peri 的 EXEC_PUB 與 Main 從 PERI_RESULT_SLOT 的 MOV 共用它，被占用時要等 | — | false | true ｜ false | Data Xfer | EXEC_PUB、從結果槽的 MOV、Peri 的 EXEC_XFER（相關） |
| `datapath.contention_cycles` | Data Xfer 空出來之後，等待的一方還要多等的週期 | ISA 週期 | 0 | 0 … 100000 | Data Xfer | 同上（相關） |

#### 結果槽（Result slot）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `slot.copy_extra` | EXEC_PUB 把 rx_buf 複製到結果槽多花的週期：指令變長，結果也晚這麼久才看得到 | ISA 週期 | 0 | 0 … 100000 | result_slot  (to Main) | EXEC_PUB（本身） |
| `slot.valid_delay` | 從複製完成到 Main 看得到 PERI_RESULT_VALID 的延遲 | ISA 週期 | 0 | 0 … 100000 | result_slot  (to Main) | EXEC_PUB、從結果槽的 MOV（相關） |

#### 狀態旗標（Status flags）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `flag.arbiter_policy` | Main／Peri 共用的 Status Flag 單元：會讀旗標的 BR 占用它，另一邊的 BR 要等。兩邊同一週期抵達時由它決定誰先（none＝不模擬競爭） | — | main_first | none ｜ main_first ｜ peri_first ｜ round_robin | Main Status Flag、Polling / Status Flag | 條件 BR（相關） |
| `flag.access_cycles` | 一道 BR 占用 Status Flag 單元多久 | ISA 週期 | 1 | 1 … 100000 | Main Status Flag、Polling / Status Flag | 條件 BR（相關） |
| `flag.arbiter_penalty` | Status Flag 單元空出來之後，等待的 BR 還要多等的週期（交接） | ISA 週期 | 0 | 0 … 100000 | Main Status Flag、Polling / Status Flag | 條件 BR（相關） |
| `flag.sample_delay_main` | Main 的 BR 看到的是幾個週期以前的旗標（計時器、影像視窗、結果槽等；不含 ALU 旗標） | ISA 週期 | 0 | 0 … 100000 | Main Status Flag | Main 條件 BR（相關） |
| `flag.sample_delay_peri` | Peri 的 BR 看到的是幾個週期以前的旗標 | ISA 週期 | 0 | 0 … 100000 | Polling / Status Flag | Peri 條件 BR（相關） |

---

## 7.8 編輯版面（拖曳方塊、繞線）

內建版面的方塊位置是依 ISA Top 設計圖的描述排的；你可以自己移動方塊，連線會自動繞開。

1. 按 ISA Top 標題列的「**編輯版面**」（按下狀態）。
   - 看到：標題列出現綠字「編輯版面中：拖曳方塊即可移動；Ctrl+Z 復原；再按一次「編輯版面」結束」；畫布顯示 20 單位格線，右邊與下面多出一大片可擺放的空白；這時**左鍵點方塊不會開面板**。
2. 把滑鼠移到方塊上（游標變成移動樣式），按住左鍵拖曳。
   - 看到：預覽框跟著移動並對齊 10 單位格線；可以放的位置是綠色，不能放（離其他方塊不到 20、進入卡片區、超出左邊或上邊）是紅色。在紅色處放開，方塊留在原位；`Esc` 取消拖曳。拖到視窗邊緣 30 px 內，畫面會自動捲動。
   - 放開後：和這個方塊相連的線、被它壓到的線重新繞線（只走水平與垂直線）。找不到路線的線畫成直線，輸出面板記一行「ISA Top：… 找不到繞開方塊的路線（先畫成直線）」。
3. 「版面 ▾」選單：
   - 「復原上一個變更」（`Ctrl+Z`，最多 50 步）
   - 「全部重新繞線」：每條線都改走自動繞線的路線
   - 「重設版面」：回到原本載入的版面（只有改過時可按）
   - 「匯出版面檔…」：存成 `.layout`（預設檔名 `isa_top.layout`）
   - 「匯入版面檔…」：有錯誤時跳出「無法使用：原因」並拒絕
   - 「改用內建版面」：只有正在使用版面檔時可按
4. 再按一次「編輯版面」結束。

![編輯版面模式](figures/isatop_edit_layout.png)


你的修改會存在本機設定（內建版面存在 `isatop.edits.builtin`），下次開 IDE 還是同樣的版面。

> 拖曳必須用真的滑鼠操作；自動化 UI 測試無法在 offscreen 模式送出拖曳事件。

---

## 7.9 除錯時的 ISA Top（一步一步）

前提：範例 01 已開啟（7.2 步驟 1），參數是初始值，模擬器分頁已開（7.2 步驟 2）。

1. 在專案樹雙擊 `hello.asm` 開啟它，在**第 24 行**（`EXEC_CSR WRITE_SP GYRO_X_CORR_L, len=2, ptr=0`）的行號左邊點一下（或把游標放在第 24 行按 `F9`）。
   - 看到：第 24 行左邊出現紅點（中斷點）。
2. 在除錯工具列的「速度：」下拉選「**全速**」。
   - 看到：狀態列「模擬器速度：全速」。（預設每秒 1000 週期，要跑 6 分多鐘才到中斷點。）
3. 切回「模擬器」分頁，按 `F5`。
   - 看到：模擬器在中斷點停下，編輯器把第 24 行標成目前執行的位置。ISA Top 各方塊的值：

     | 方塊 | 列 | 值 |
     |---|---|---|
     | Main-instruction Decoder | PC／executed／fault | `0x0012`／`50`／`none`；標題列右邊有 **STEP ▶**（單步焦點預設是 Main） |
     | ISA Main Code | PC | `0x0012` |
     | Peri-instruction Decoder | PC／executed | `0x0000`／`0`（這個範例沒有 Peri 程式） |
     | MAIN_SCRATCHPAD | [0..7] | `05 00 01 00 05 00 00 00`（計數器 5、步進 1、上限 5） |
     | ALU | OPA／OPB／OUT | `05 00`／`05 00`／`05 00` |
     | ALU | cmp_true／zero／negative | `● on`／`○ off`／`○ off` |
     | Main Status Flag | ALU_CMP_TRUE | `● on` |
     | I2C device / EEPROM | cycle | `382472` |

   - 時間軸改成**即時模式**（「即時：執行中的模擬器」預設勾選）：摘要以「即時：停在週期 382472」開頭，後面接「  ·  歷史裡有 N 條 Main 與 0 條 Peri 指令」（全速時 N 可能少於 50：有一部分事件來不及送到時間軸，見 7.13），下一行「在時間軸上雙擊：把模擬器倒回到那個週期（更晚的部分會被忘掉；從那裡繼續執行）。」；「執行」「存下這次」等分析用的按鈕變灰。
   - 這些數字和命令列 `asmsim` 停在同一個中斷點時一致（`stop: breakpoint at cycle 382472`、`main.pc: 0x0012`、`instructions=50`，見 7.15）。

   ![範例 01 停在中斷點時的 ISA Top](figures/isatop_at_breakpoint.png)

4. 按 `F10`（單步跳過）。
   - 看到：Main Decoder 的 PC 變成 `0x0014`、executed `51`；`EXEC_CSR` 連線（Decoder → CSR Arbiter）與 Arbiter→CSR 連線亮起琥珀色，CSR Arbiter、CSR 方塊閃一下；寫入的是 CSR `0x120`（`GYRO_X_CORR_L`）= `0x05`、`0x121` = `0x00`。「CSR」方塊顯示程式命名的前 5 個 CSR，依組譯結果符號表的順序（sample 01 是 `AE_CTRL`、`GYRO_X_CORR_L`、`PERI_CTRL`、`PERI_TPER`、`PERI_TPER_H`），所以 `GYRO_X_CORR_L` 是第二列，變成 `GYRO_X_CORR_L=0x05` 並閃黃色。
5. 按 `Shift+F5` 停止。

---

## 7.10 執行狀態（時間軸）

### 7.10.1 控制列

| 元件 | 英文原文 | 說明 |
|---|---|---|
| 即時：執行中的模擬器 | live: the running simulator | 除錯中才可勾；勾選（預設）時時間軸顯示正在除錯的模擬器的歷史 |
| 跟隨 | follow | 即時模式才可勾；讓最新部分一直在視野右邊；縮放或拖曳時間軸會自動取消，再勾一次追上最新 |
| 執行 | Run | 分析模式：用目前參數另外跑一次 |
| 參數一改就自動執行 | run when a parameter changes | 預設勾選：參數或程式一改，約 0.25 秒後重跑 |
| 比較對象 | compare with | 「比較對象：初始值」（預設；用初始值再跑一次當基準）、「比較對象：存下的那次」、「比較對象：無」 |
| 存下這次 | Save this run | 把這次當基準，比較對象自動切成「存下的那次」 |
| 週期上限 | （數字框，後綴「 週期」） | 分析模式最多跑幾個週期：預設 100000，範圍 1000～20000000，每格 10000 |
| 全部看到 | Fit | 整段縮放到視窗 |
| 第一個差異 | First difference | 跳到最先被移動的指令並放大 |

第二列是六個類別開關（各自的顏色）：**事件**（洋紅）、**匯流排**（青綠）、**結果（Peri → Main）**（綠）、**計時器**（橘）、**消隱視窗**（藍）、**等共用資源**（橘紅）。

接著是摘要、統計行、說明行（預設「游標停在標記、色條或箭頭上：看它是什麼。點標記：跳到造成它的那條指令。」）、時間軸圖，最下面是差異表（欄：定序器、#、指令、基準週期、週期、位移；位移正數紅字＝變晚、負數藍字＝變早；最多列 400 筆；點一列，時間軸聚焦到那條指令）。

### 7.10.2 兩種模式

| 模式 | 什麼時候 | 時間軸畫什麼 |
|---|---|---|
| 分析模式 | 沒有在除錯，或取消「即時」 | 用目前參數獨立跑一次（不影響除錯），Main、Peri 兩條軌道（方塊寬度＝指令花的週期），下方疊一條「基準」軌道，最下面是兩個定序器的累積位移折線 |
| 即時模式 | 除錯中且勾「即時」 | 正在除錯的模擬器最近的歷史（7.13）；紅色虛線「現在」標出目前週期 |

### 7.10.3 標記、色條與連線

| 類別 | 畫成什麼 |
|---|---|
| 結果（Peri → Main） | Peri 軌道上 `EXEC_PUB` 的菱形，到 Main 取走的圓點之間一條帶箭頭的線，線旁寫等了幾週期；還沒取走是虛線；被蓋掉（overrun）是紅色叉 |
| 事件 | 提出→派送：斜線色條；派送→返回：實心色條 |
| 計時器 | 啟動→到期：軌道下緣的色條；到期前又被啟動畫成虛線框 |
| 匯流排 | I2C 傳輸結束的方塊（NACK 寫在說明裡） |
| 消隱視窗 | 兩條軌道背後一片淡藍 |
| 等共用資源 | 等 I2C 匯流排、CSR 仲裁器、Status Flag 單元、Data Xfer 的那段時間 |

游標停在標記上，說明行顯示它是什麼（例如「service 1 的結果：Peri 在週期 N 發佈，Main 在週期 M 取走（等了 K 週期）」）；點標記跳到造成它的指令。統計行例如「結果：發佈 N 筆、取走 M 筆，在結果槽裡等了平均…／最多…週期」「計時器： Peri N 次、平均 … 週期；」「匯流排：N 次傳輸，M 次沒有回應」「等共用資源：Main … 次（共 … 週期）、Peri …」。

---

## 7.11 執行時序：週期怎麼算

一道指令的時間＝**取指**＋**執行**（＋等共用資源）。

**執行週期**（`.lst` 清單的 CYC 欄就是它）：

| 指令 | 執行週期（初始值） | 範例 01 清單的 CYC |
|---|---|---|
| `MOV`（n 位元組） | `latency.mov_setup` + `latency.mov_byte` × n = 1 + n | 2 位元組 → 3 |
| `ALU`（非 MUL） | `latency.alu` = 1 | 1 |
| `EXEC_CSR WRITE8` | 1 + `latency.csr_access` = 3 | 3 |
| `EXEC_CSR SET8／CLR8`（讀改寫） | 1 + 2 × `latency.csr_access` = 5 | 5 |
| `EXEC_CSR WRITE_SP`（2 位元組） | 1 + `latency.csr_byte` × 2 + `latency.csr_done` = 6 | 6 |
| `BR`／`JMP` | `latency.br_cond` = 1 | 1 |

**取指週期**（`fetch.source = eeprom`）：一次讀 n 個位元組要傳 `2 + 位址位元組數 + n` 個位元組階段，每階段 9 個 SCL 脈衝。
週期＝⌈9 × 階段數 × `clock.cpu_hz` ÷ `clock.i2c_hz`⌉ ＋ 階段數 × (`i2c.ack_delay` + `i2c.stretch`) ＋ `fetch.transaction_overhead`。
27 MHz／400 kHz、2 個位址位元組時：讀 1 位元組 3,040 週期、2 位元組 3,647、4 位元組 4,862。一道指令要讀程式碼、描述子（EXEC_XFER 另加 DeviceMap）、常數，各一次讀取。`asmsim --decoded` 每一行最後的數字就是它（範例 01 實測：`ALU ADD` 6080、`MOV` 7902、`BR`／`JMP` 6687、單位元組 `EXEC_CSR` 7294、從常數池的 `MOV` 11549）。
`fetch.source = frontend` 時改用 `frontend.*` 各狀態的週期（每道只有幾週期）；`fetch.source = sram` 或 `fetch.read_mode = instant` 時取指不花時間。

**WCET**：建置時 `.wcet` 查詢會算「執行＋取指」，輸出面板顯示例如「WCET commit_write: 7300 cycles (6 executing + 7294 fetching the instructions)」。**不含**等另一個 sequencer 的時間。

---

## 7.12 倒轉（回到過去的某個週期）

除錯中、暫停時，在**時間軸上雙擊**：在指令上＝回到那條指令開始的週期，在空白處＝回到滑鼠所在的週期。

- 看到：狀態列「正在把模擬器倒回週期 N」；之後 ISA Top、各面板、編輯器游標都顯示**那個週期**的狀態。
- 更晚的歷史會被忘掉，可以從那裡單步或繼續。
- 原理：模擬器每 10,000 週期存一個快照、保留 500 個，倒轉＝還原最近的快照再往前重播，所以只能回到**最近約 500 萬週期**內。
- 有即時連線（真實 sensor）的專案，倒轉前會先詢問（會重新讀寫真實 sensor，或由錄製回答）。

---

## 7.13 軌跡環形緩衝與連線

- 除錯時 IDE 持續記錄**最近的指令與標記**（兩個序列器的指令、事件的提出／派送／返回、I2C 傳輸結束、發佈、取走、overrun、故障），預設保留最近 **60,000 條指令**（設定鍵 `trace.rows`，1,000～2,000,000），滿了丟最舊的；摘要會寫「（從週期 N 開始：更早的 M 條已經丟掉）」。
- **全速**時一次更新送不完所有事件，沒送到的那一段在時間軸上畫成**斜線**並寫「事件缺漏」，摘要寫「有 N 段模擬器跑得太快、沒能全部記錄（斜線）」。要完整紀錄就把速度調慢。
- 停止除錯：緩衝清空，時間軸回到分析模式。

---

## 7.14 裝置狀態（卡片）

用範例 20 或 21（三顆虛擬 sensor）就看得到：

| 卡片顏色 | 意思 |
|---|---|
| 藍 | 虛擬 I2C 模組（`kind = virtual`） |
| 綠 | 即時轉送到真實 sensor（例如 `CH341 #0`，範例 22） |
| 琥珀 | 連線失敗後改用虛擬模組（標籤「虛擬（CH341 #0 失敗）」） |
| 紫 | 從錄製檔重播（範例 25，標籤 `replay mpu6050_bench.rec`） |

卡片內容：名稱與位址、sensor 定義（沒有時「沒有 sensor 定義」）、最近一筆交易（「最近」，例如 `R 0x43 x6 : 05 1F FD 71 00 00`；沒有時「尚無 XFER」）、每個欄位**現在這一刻**的產生值與單位（量測尚未完成時「-（尚未量測）」）、「XFER N 次   NACK M」。還沒除錯時數值是「開始 Debug（F5）後顯示數值」。

![範例 21 除錯中的三張裝置卡片](figures/device_cards_sample21.png)


- Peri 對哪個裝置做 EXEC_XFER，i2cm_top 到那張卡片的支線亮起（NACK 是紅色），卡片裡碰到的列閃淡黃色。
- 點卡片：開啟硬體設計器並選到那個裝置（提示「點一下：在硬體設計器中顯示」）。
- 除錯中改了硬體描述：卡片標題旁出現「（硬體已變更：重新開始 Debug 才會套用）」。
- 倒轉時卡片也回到那個時間點（XFER 次數、最近一筆、數值）。

---

## 7.15 用命令列證明：參數一改，週期就變

以下每個指令都在複製出來的範例資料夾內實際執行過，輸出原樣貼上。IDE 的時間軸用的是同一個模擬器核心。

**(1) 取指方式：`fetch.read_mode`（範例 01）**

在 10.0.2 複製出來的範例資料夾 `ac_work` 裡執行（工具在 PATH 上）：

<!-- check: run session=c7 copy=sample cd=sample rc=0 -->
```
$ cd 01_hello_csr
$ asmsim -I ../common hello.asm --scenario hello.scn
     stop: condition at cycle 389165 (until main.halted)
ok   line 3: the counter reached the limit
ok   line 4: WRITE_SP wrote the counter to the CSR (low byte)
ok   line 5: WRITE8, SET8 and CLR8 left bit 4 set
ok   line 6: main.faulted == 0
scenario: PASS (4 checks, 0 failures)
$ asmsim -I ../common hello.asm --scenario hello.scn --param fetch.read_mode=instant
     stop: condition at cycle 122 (until main.halted)
...（4 個 ok 同上）
scenario: PASS (4 checks, 0 failures)
```
程式結果相同（4 項檢查都通過），停機時間從 389,165 變成 122 週期。

**(2) 指令延遲：`latency.alu`（範例 01，取指不花時間以便看清楚）**

<!-- check: run session=c7 rc=0 -->
```
$ asmsim -I ../common hello.asm --scenario hello.scn --param fetch.read_mode=instant --param latency.alu=3
     stop: condition at cycle 142 (until main.halted)
...
scenario: PASS (4 checks, 0 failures)
```
122 → 142，多 20 週期。手算：迴圈跑 5 圈，每圈 2 道 ALU（`ADD`、`CMP.EQ`），共 10 道，每道從 1 週期變 3 週期，10 × 2 = 20。✔

**(3) I2C 時脈：`clock.i2c_hz`（範例 14）**

<!-- check: run session=c7 rc=0 -->
```
$ cd ../14_main_peri_sim
$ asmsim main_peri.asm -I ../common --env main_peri_env.cfg --params main_peri.simparams --scenario main_peri.scn
     stop: condition at cycle 111854 (until slot.valid)
ok   line 3: Peri published SID_IMU_GYRO_RAW
ok   line 4: gyro X raw = 10, high byte first
     stop: condition at cycle 458953 (until csr[0x120] == 10)
ok   line 6: Main committed the corrected X to the CSR
ok   line 7: peri.error == 0
scenario: PASS (4 checks, 0 failures)
$ asmsim main_peri.asm -I ../common --env main_peri_env.cfg --params main_peri.simparams --scenario main_peri.scn --param clock.i2c_hz=1000000
     stop: condition at cycle 44780 (until slot.valid)
...
     stop: condition at cycle 451437 (until csr[0x120] == 10)
...
```
Peri 發佈從 111,854 提早到 44,780；Main 寫入 CSR 從 458,953 變 451,437。組譯器的 WCET 也跟著變：

<!-- check: run session=c7 rc=0 -->
```
$ asmc main_peri.asm -I ../common --params main_peri.simparams -o /tmp/mp
Main: code 31 bytes, image 106 bytes -> /tmp/mp.main.bin
Peri: code 16 bytes, image 33 bytes -> /tmp/mp.peri.bin
WCET commit_write: 7300 cycles (6 executing + 7294 fetching the instructions)
the WCET is planning-only, not a guarantee: readiness is L0 structural (asmc --readiness says what is missing)
fetch time counted as: I2C EEPROM, one read per region, 400000 Hz; waiting for the other sequencer (shared bus, arbiters) is not counted
$ asmc main_peri.asm -I ../common --params main_peri.simparams --param clock.i2c_hz=1000000 -o /tmp/mp
...
WCET commit_write: 2926 cycles (6 executing + 2920 fetching the instructions)
...
fetch time counted as: I2C EEPROM, one read per region, 1000000 Hz; waiting for the other sequencer (shared bus, arbiters) is not counted
```
（輸出路徑在實際執行時是暫存資料夾，這裡寫成 `/tmp/mp`。）

**(4) 計時器：`clock.timer_hz`、`timer.count`（範例 14，取指不花時間）**

<!-- check: run session=c7 excerpt rc=0 -->
```
$ asmsim main_peri.asm -I ../common --env main_peri_env.cfg --params main_peri.simparams --scenario main_peri.scn --param fetch.read_mode=instant
     stop: condition at cycle 6686 (until slot.valid)
     stop: condition at cycle 435640 (until csr[0x120] == 10)
$ ... --param fetch.read_mode=instant --param clock.timer_hz=6750000
     stop: condition at cycle 7884 (until slot.valid)
     stop: condition at cycle 435640 (until csr[0x120] == 10)
$ ... --param fetch.read_mode=instant --param timer.count=n_plus_1
     stop: condition at cycle 6688 (until slot.valid)
     stop: condition at cycle 435640 (until csr[0x120] == 10)
```
（`...` 代表和第一行相同的前段；只列出 `stop` 行。）Peri 計時器 600 tick：時脈減半，每 tick 從 2 變 4 週期，發佈晚 1,198 週期（≈ 600 × 2，差的 2 週期是 `free_running` 的 tick 格線對齊）；`n_plus_1` 多數一個 tick，晚 2 週期。Main 寫入時間不變，因為它在等消隱視窗（第一個視窗 435,638～450,000）。

**(5) Frame Timing WCET：`frame.wcet_pgl`（範例 14）**

<!-- check: run session=c7 rc=1 -->
```
$ asmsim main_peri.asm -I ../common --env main_peri_env.cfg --params main_peri.simparams --scenario main_peri.scn --param frame.wcet_pgl=20000
     stop: condition at cycle 111854 (until slot.valid)
ok   line 3: Peri published SID_IMU_GYRO_RAW
ok   line 4: gyro X raw = 10, high byte first
     stop: cycle_limit at cycle 100111854
FAIL line 6: Main committed the corrected X to the CSR   [csr[0x120] == 10 is false]
ok   line 7: peri.error == 0
scenario: FAIL (4 checks, 1 failures)
```
WCET 20,000 比消隱視窗（14,362 週期）還長，`PGL_COMMIT_ELIGIBLE` 永遠不成立，Main 一直等，不提交（結束碼 1）。這正是範例 14 README 說「要看到的」失敗。

**(6) 中斷點時的狀態（對照 7.9）**

情境檔 `bp.scn`（自己建立，放在任何資料夾）：
<!-- check@2: run session=c7 cd=sample/01_hello_csr sub="/路徑/=>/tmp/" rc=0 -->
<!-- check: save session=c7 file=/tmp/bp.scn -->
```
break main:finish
run 10000000
dump
```
```
$ asmsim -I ../common hello.asm --scenario /路徑/bp.scn
     breakpoint 1 at main:finish (pc 18)
     stop: breakpoint at cycle 382472 (Main breakpoint at pc 18)
     state:
cycle: 382472
main.pc: 0x0012
main.state: running  instructions=50
main.scratch:  05 00 01 00 05 00 00 00 00 00 00 00 00 00 00 00 
...
main.alu: opa=0x0005 opb=0x0005 out=0x00000005
main.flags: cmp=1 zero=0 neg=0 carry=0 borrow=0 ovs=0 ov16=0
...
scenario: PASS (0 checks, 0 failures)
```

---

## 7.16 本章小結

- 「模擬器」分頁＝上半 ISA Top（19 個方塊、連線、裝置卡片）＋下半時間軸。
- 有 ⚙ 的方塊按右鍵「設定參數…」；空白處右鍵是「整體參數」；積木右鍵是指令參數；全部都在「所有參數」。
- 改參數後：⚙ 變琥珀色、狀態列「參數：N 項已更改」、時間軸自動重跑並和基準比較。
- 參數存在 `.simparams`；命令列 `asmsim --param` 得到一樣的數字。
