# AssemblyCore 專案進度與後續計畫

更新日期：2026-11-20 ・ 最新程式提交：`a32cc44`（分支 `blocks-toolbox-single-pieces`，已推送）・ 儲存庫：<https://github.com/Wadechen116/AssemblyCore>（Apache-2.0）

AssemblyCore 是 Sensor Micro-Sequencer ISA v1.6 r10（規格 v31）的組譯器、模擬器、反組譯器，附 Qt Widgets IDE、積木編輯器與範例專案。核心是標準 C++17、不依賴 Qt。

分支關係：`master`（`df4ab1e`，2026-11-02）← `sim-timer-flag-toolbox-longrun`（`93c8125`，2026-11-10）← `blocks-toolbox-single-pieces`（目前工作分支）。三者尚未合併；依使用者決定（2026-11-18），功能穩定之前不開 PR，持續在工作分支提交並推送。

---

## 1. 目前狀態一覽

| 項目 | 狀態 |
|---|---|
| 核心：組譯器、模擬器、反組譯器、硬體描述、EEPROM 映像 | 完成（v31 遷移階段 1–5 完成；階段 6、7 見 `docs/V31_MIGRATION.md`） |
| CLI 工具：`asmc`、`asmsim`、`asmdis`、`asmhw`、`asmblk` | 完成 |
| IDE：編輯器、語言服務、建置、除錯 | P0–P1、P3 完成；P4、P5 部分；P2 待做（見 `AssemblyCoreIDE/docs/IDE_PLAN.md`） |
| 積木編輯器 | B0、B1（M1–M6）、B2 完成；B4 部分（缺多段常數、程序介面）；工具箱改為單片積木 |
| 模擬器（硬體參數、Main／Peri 同跑、即時執行） | S1–S7 完成；EEPROM 取指、共用 I2C、Frontend 七狀態模型完成；虛擬 I2C 模組（`kind = virtual`，2026-12-08）完成；S8 待做 |
| Sensor 定義（`docs/EDGE_SENSORS.md` W-1） | 完成（2026-12-08）：`.achw` 的 `[sensor]`、硬體設計器、匯入／匯出、`lib/sensors/` 範例 MPU6050、TMP102、HDC1080 |
| 自動除錯（找出並修復） | 完成；編輯器的波浪線可按右鍵修復 |
| EEPROM 流程（建置、驗證、反組譯、從映像除錯） | 完成 |
| Linux 測試 | `ctest` 19/19 通過（2026-12-11 重跑）；UI 測試 168 項通過、1 項刻意略過（長時間測試） |
| Windows（MSVC 2026）建置 | 0 個 `warning C`；組譯器 389、模擬器 407、服務層 711 等全部通過（2026-12-11）；範例檢查通過（2026-12-08）；UI 測試（offscreen）168 項通過、1 項刻意略過（2026-12-11） |
| `dist\msvc2026` | exe 更新到「Sensor 定義」（2026-12-08）；附 `lib\sensors\`（sensor 範例定義）；另有 `conformance\`（一致性套件與映像檔），範例含 17 |
| macOS | 尚未驗證 |

測試數量（Linux，2026-11-20）：

| 套件 | 項數 |
|---|---|
| 核心：組譯器 | 389（2026-12-11，v24 升級 +18） |
| 核心：模擬器 | 407（2026-12-11，v24 升級 +5） |
| 核心：反組譯器 | 63 |
| 核心：解碼交叉比對（反組譯器對模擬器） | 6（0 個不一致） |
| 核心：硬體描述 | 133（2026-12-08，sensor 定義 +45） |
| 核心：積木（模型 125、元件 200、編輯 125） | 450 |
| IDE 服務層：積木 | 267 |
| IDE 服務層：其餘 | 734（2026-12-11） |
| IDE 介面（offscreen，六個測試類別） | 149 通過、1 略過（2026-12-08；長時間浸泡測試，需 `ACIDE_SOAK_SECONDS` 才跑） |
| 範例專案、`asmc` 參數選項（11 項檢查，含 `--summary`）、一致性套件（15 支程式：第 1 層 160 個數值、第 2 層的順序與匯流排交易；10 項反向驗證）、時間量測套件（8 支程式、21 項對照規劃公式）、錯誤偵測套件（48 份映像）、說明文件的圖（11 張）、建置檔一致性、翻譯完整性 | 各 1 項，通過 |

**使用前要知道的限制**：模擬器與 WCET 的許多數值是規劃值或假設，尚未對照 RTL／FPGA（見第 7 節）。在硬體答覆之前，模擬結果可用來理解行為與比較方案，不能當作時序簽核的依據。

---

## 2. 已完成的階段

### 2.1 模擬器（S 系列）

| 階段 | 內容 | 提交 |
|---|---|---|
| S1 | 硬體參數資料庫（約 70 個參數、`SimParams`、運行中可改） | `51425bb` |
| S2 | 參數面板、目標檔、執行檢視 | `3001530` |
| — | 「模擬器」分頁：參數與執行並排 | `c350052` |
| — | 即時執行（直到中斷點或暫停），由 `sim.speed` 調速；參數運行中立即生效 | `40cbfe8` |
| — | 範例 `14_main_peri_sim`（Main＋Peri 同跑，附參數檔） | `1f9d3c6` |
| — | 速度控制：除錯工具列下拉選單、`Ctrl+Alt+↑/↓` 加減速 | `9d6dc5c` |
| S4 | ISA Top 架構圖（資料驅動、即時、連接線加粗） | `33c5fd4`、`7c1fe4a` |
| S5 | 雙游標（Main／Peri 各一個，各有自己的單步：`Ctrl+F11`、`Ctrl+Shift+F11`） | `8fc6805` |
| S3 | 軌跡環形緩衝：時間軸是除錯的即時歷史，可倒回 | `463e11f` |
| S6 | 時間軸連結：把相關的事件連起來，可查詢「為什麼」 | `511dd79` |
| S7 | 搶資源建模（見 2.2） | `b69523f`、`799ba30` |

### 2.2 S7 搶資源建模（詳見 `docs/S7_SHARED_RESOURCES.md` / `.pdf`）

八個參數，**預設全部關閉＝行為和以前完全相同**（測試以「全部寫成初始值，逐週期結果相同」證明）：

* `csr.arbiter_policy`、`csr.arbiter_penalty`：Main／Peri 的 `EXEC_CSR` 共用仲裁器，同週期誰先、交接延遲。
* `datapath.contention`、`datapath.contention_cycles`：Peri 的 `EXEC_PUB` 與 Main 從結果槽的 `MOV` 共用 Data Xfer。
* `slot.copy_extra`、`slot.valid_delay`：結果槽複製變長、結果晚可見。
* `flag.sample_delay_main`、`flag.sample_delay_peri`：BR 看到的是幾個週期以前的旗標。

關鍵規則：等待發生在指令**執行之前**；資源有「占用者／空閒時刻／下一位／輪次時刻」（先前的兩個設計各造成餓死與互相等待，已修並有回歸測試）；狀態放在快照 `State`，倒回自動一致。

顯示：時間軸橘色「等共用資源」標記與統計行、ISA Top 仲裁器與 Data Xfer 方塊、計算信號 `arb.busy`、`xfer.busy`、`arb.stall_main`、`arb.stall_peri`。

**重要提醒**：這些是**模型**，尚未對照 RTL／FPGA 驗證（假設：占用時間約等於延遲減 1、仲裁器只管 `EXEC_CSR`、先到先得）。

### 2.3 自動除錯（詳見 `docs/AUTO_DEBUG.md`）

一鍵「找出並修復」或「只看不改」。修復規則：E101／E103／E104／E105／E201／E202／E203／E204／E205／E301／E303、W410／W501／W502／W504／W517；修好後在獨立模擬器全速跑一段，找出 Fault、結果槽 overrun、迴圈空轉、I2C 無回應等問題。積木程式的修復做在積木本身，整批是一個復原步驟。

### 2.4 積木編輯器

M1–M6（畫布、拖放、欄位編輯、工具箱、專案整合、效能與驗收）、B2（硬體描述抽屜）、B4 第一批（if／while／wait until、變數與運算式、級聯積木）。除錯時積木上顯示執行狀態（值、閃爍與流向、熱度與次數），按停止後回復靜止。

### 2.5 工具（md2pdf）

`AssemblyCoreIDE/tools/md2pdf.cpp`：只用 Qt 把 Markdown 轉成 A4 PDF（支援中文與表格）。用法 `md2pdf INPUT.md OUTPUT.pdf [--title 標題] [--font-size 點數] [--code-size 點數] [--chapter-pages] [--no-header] [--no-outline]`。支援圖片（`![說明](檔)`，路徑相對於 Markdown；SVG 以 1800 像素寬讀入、圖寬等於版面寬；點陣圖一個像素對一個輸出像素（144 dpi），比版面寬才縮小、絕不放大），圖下方置中印出說明文字（alt），圖與說明不分頁；標題不會單獨留在頁尾；短的程式碼區塊不被切開；`--font-size` 設定內文字級（預設 10，印出來約 7 pt；14.5 約 10 pt）。2026-12-14 起：**頁首**（標題，右邊是該頁所在的 # 章）與**頁尾頁碼**（「12 / 102」，第 1 頁不印；`--no-header` 關掉，版面同舊版）；**PDF 書籤**（# 與 ## 標題；Qt 6.5 的 QPdfWriter 沒有這個 API，md2pdf 寫完 PDF 後以「增量更新」附加 /Outlines 物件與新的 catalog）；連到標題的連結（`[文字](#錨點)`，錨點與 GitHub 相同）在 PDF 裡可點、跳到該頁；**目錄**（每項只有一個連到標題的連結的清單）自動補上靠右的頁碼與點線（`--no-outline` 關掉書籤與連結）；程式碼區塊有淺灰底色與邊框（相鄰兩個區塊是兩個框，指令與輸出分得開），長行任意處折行、續行縮排並加小箭頭，`$ ` 開頭的指令行為藍色；一般文字與表格裡的長字、長路徑也會折行，不會超出右邊界；段落或清單項目裡以「→」開頭的行照原樣換行；表格的標題列在每一頁重複；放不下的表格只有在該頁剩不到 40% 時才整張移到下一頁（上方以冒號結尾的引言或標題跟著走），否則就地分頁；修正 Qt 在部分表格第一格前多插一個空行（標題列「碼」「選項」偏低）與清單內程式碼區塊後的段落被當成程式碼（不折行）的問題；`--chapter-pages`：每個 # 標題（第一個除外）從新的一頁開始（操作手冊用）。結尾會報告頁數、加了幾個分頁、幾張表格分頁、書籤與連結數。MSVC 上需要專案已有的 `ui/msvc_stdext_compat.h`（已加進 CMake）。

### 2.6 計時器、Status Flag 與長時間執行（2026-11-04，`2bb63fa`、`f0ee607`）

* 兩個計時器共用 `clock.timer_hz`（13.5 MHz＝27 MHz／2，使用者確認）；`timer.prescaler`、`timer.count`、`timer.phase` 是待 RTL 確認的規劃值。
* Status Flag 是 Main／Peri 的 BR 共用的一個單元（使用者確認）：`flag.arbiter_policy`、`flag.access_cycles`、`flag.arbiter_penalty`，預設 `main_first`。
* CSR 仲裁器：先到先得，同週期 Main 先（使用者確認）→ `csr.arbiter_policy` 預設 `main_first`。這兩個預設是使用者明確指定的例外，不受「預設不改變舊結果」限制。
* 長時間執行的記憶體與回應問題已修（軌跡標記上限、更新回壓、快照共用事件紀錄）；浸泡測試 `DebugTests::aLongDebugRunStaysBoundedAndResponsive`（`ACIDE_SOAK_SECONDS=60` 才跑）。

### 2.7 參數就地設定（2026-11-05，`9a58396`）

模擬器頁面不再有參數表：架構圖的方塊按右鍵設定該方塊的參數，積木按右鍵設定該指令的參數，完整表格在「所有參數」對話框。

### 2.8 EEPROM 流程（2026-11-05～06，詳見 `docs/EEPROM.md`）

硬體事實（使用者說明）：程式碼、描述子表、常數池、DeviceMap 存在 I2C EEPROM（0x50，與 Peri 的 `EXEC_XFER` 共用匯流排），解碼器每道指令都去讀；各區的起始位址是暫存器。

* `asmc`／`asmdis`／`asmsim` 的 `--eeprom`；IDE 建置寫出 `.eeprom.*` 與 `PREFIX.eeprom.sym`（名稱）。
* 模擬器預設從 EEPROM 取指（`fetch.source = eeprom`）；`fetch.read_mode` 為 sequential（預設）／per_byte／instant；解碼器與 `EXEC_XFER` 共用 I2C 匯流排，先到先得，同週期 Main 先，不插隊（使用者確認）。
* 驗證燒錄檔：`asmsim --verify-eeprom`；反組譯燒錄檔：`asmdis --eeprom`（`--check`、`--strict`）。
* IDE：Build 選單的「EEPROM」視窗（建置／驗證／反組譯三頁）、「Debug from an EEPROM Image」、Decoder 面板。
* 範例 `15_eeprom_images`（正確與故意寫壞的映像）。
* 常數池的名稱在反組譯結果中以註解呈現，不還原成 `.const` 定義（使用者決定，2026-11-09）。

### 2.9 解碼問題分級與硬體偵測表（2026-11-09～10，`2bcf11b`、`a3daf44`）

* 分三類：A 不合法的編碼、B 編碼合法但違反規格規則、C 執行期狀態造成。反組譯器與模擬器的判定必須完全一致（`tests/crosscheck_tests.cpp`）。
* IDE 在問題面板（Kind 欄）、編輯器波浪線、Decoder 面板同時呈現；範例 `16_error_showcase`。
* `docs/HW_FAULT_DETECTION.md`（由 `docs/gen_hw_fault_table.py` 產生）：55 列，請硬體團隊填「哪一級偵測」。共享頁面：<https://claude.ai/artifact/2pKLgKyzHGWpXQE5iK1itR>。
* 原則（使用者）：規格文件才是依據，模擬器不是解碼器的規格。

### 2.10 積木工具箱與畫布（2026-11-18～19）

* 工具箱每個項目都是一片獨立的積木，資料插槽是空洞，選項插槽（運算種類、有無號、分支條件）保留預設值；Patterns 與 Hardware 抽屜移到最後、預設收合。
* 參照類積木以用途命名（NAME、label、procedure、CSR_NAME…），不再有多個同名的「name」。
* 接點磁吸：能接就吸過去，不能接就推開並彈回。
* 工具箱的樣本放大並以實際大小繪製；畫布預設 66%；Main／Peri 兩欄靠近；右鍵在空白處拖曳可平移畫面。

### 2.11 編輯器修復選單與即時清單（2026-11-18）

* 組合語言編輯器的波浪線按右鍵 →「Fix E###」與「Fix all」；修復時顯示進行中與結果（編輯器內提示、狀態列、輸出面板）。
* Listing 面板在除錯時顯示實際執行的程式：Main／Peri 位置、執行次數、中斷點、fault、與取指內容不同的列。

### 2.12 解碼階段、Program SRAM 與 Frontend 模型（2026-11-19，`20c0272`、`479f965`）

* Decoder 面板顯示一道指令如何形成：第一階段位元組（opcode＋index）→ 查描述子表 → 第二階段的完整指令。
* Program SRAM 面板：開機時由 ROM 載入的共用 32-bit SRAM 內容。
* Frontend 模型（選用，`fetch.source = frontend`；預設仍是 `eeprom`）：開機把 ROM 載入 SRAM，之後每道指令走規格 v31 的七個狀態；Decoder 面板可勾選、可單步一個週期。`boot.load`、`frontend.*` 參數全部是規劃值，待 RTL 提供。

### 2.13 架構圖的單元活動與範例 17（2026-11-19，`437e3a4`、`a32cc44`）

* 架構圖上指令用到的單元會一起閃（佈局檔的 `touch` 行）；ALU 回報它寫入的 out 與 status。
* 範例 `17_alu_busy`：不會結束的 MOV／ALU 迴圈，用來在模擬器頁面觀察 ALU。

### 2.14 WCET 跟隨模擬器的硬體參數，並計入取指時間（2026-11-20）

* 以前 IDE 建置時組譯器只看 profile 的延遲，模擬器另外套用硬體參數，所以清單的週期欄、WCET 與實際執行可能用不同的數字。
* 現在建置會把參數中屬於週期模型的值（`latency.*`、`clock.cpu_hz`、`clock.i2c_hz`）蓋在 profile 之上再組譯，順序與模擬器相同（profile → 參數）。映像不受影響，只有計數改變。
* 在模擬器頁面改這類參數會自動重新建置；改其他參數（速度、仲裁規則…）不會。
* 按 F7 建置時，輸出面板會列出哪些數字來自參數，例如 `latency.alu = 6 (profile: 1)`。
* **WCET 計入取指時間**（使用者決定：跟著 `fetch.source` 走；搶匯流排的等待先不納入）。每道指令除了執行週期，再加上硬體讀出它所花的週期；`.wcet` 的結果分開報「執行＋取指」，例如 `33443 cycles (10 executing + 33433 fetching the instructions)`。程序與呼叫點的 WCET、事件延遲也一併計入。清單的週期欄仍是執行週期。改 `fetch.*`、`frontend.*`、`clock.i2c_hz` 等參數會重新建置。
* 驗證：同一個程式在模擬器單獨執行到終點的週期數，與 WCET 完全相同。
* 限制：(1) **不含**等另一個 sequencer 的時間（共用 I2C 匯流排、CSR 仲裁器、Status Flag、Data Xfer），那取決於另一邊當時在做什麼，所以兩邊同時執行時實際時間仍可能比 WCET 長；(2) 只跟隨參數（`.simparams` 與模擬器頁面設定的值），環境檔裡的 `[latency]`、`[bus i2c]`、`[params]` 區段不會進到建置；(3) 命令列的 `asmc` 要加 `--params FILE`、`--param KEY=VALUE` 或 `--fetch-time` 才用同一種算法（數字與 IDE 相同）；不加時維持原本只計執行週期的行為。`sample/build_samples.py` 已照 IDE 的方式傳入（專案有 `.simparams` 用 `--params`，否則 `--fetch-time`），範例輸出資料夾的 `.map` 與 IDE 一致；(4) 取指的數值本身是算出來的規劃值（見下），尚未對照硬體。

**取指時間怎麼算**（沒有硬體時的估算依據）：不是量測，而是依協定計算，與模擬器的解碼器、Decoder 面板用同一份程式。

* 從 I2C EEPROM 取指（預設）：一次讀取 n 個位元組要傳 `2 + 位址位元組數 + n` 個位元組階段（裝置位址＋寫、記憶體位址、重新起始後的裝置位址＋讀、資料），每個階段 9 個 SCL 脈衝（8 位元＋ACK）。週期數＝`⌈9 × 階段數 × clock.cpu_hz ÷ clock.i2c_hz⌉ + 階段數 × (i2c.ack_delay + i2c.stretch) + fetch.transaction_overhead`。27 MHz／400 kHz、2 個位址位元組時：讀 1 個位元組 3,040 週期、2 個 3,647、4 個 4,862。一道指令要讀它的程式碼位元組、描述子（EXEC_XFER 另加 DeviceMap 項目）、常數，各一次讀取（`fetch.read_mode = per_byte` 時每個位元組一次）。例：`ALU ADD` 讀 1＋1 個位元組＝6,080 週期；`MOV`（4 位元組描述子）＝7,902。
* 從程式 SRAM 取指（`fetch.source = frontend`）：`frontend.*` 各狀態的週期數相加，每道指令只有幾個週期。
* `fetch.source = sram` 或 `fetch.read_mode = instant`：不計取指時間。
* 確定的部分：協定的位元數、兩個時脈（27 MHz 為使用者確認、400 kHz 為規格 14.4）。**假設的部分**：解碼器是否每個區域一次讀完、EEPROM 位址位元組數（profile `eeprom_address_bytes`）、每次交易的額外週期（預設 2）、ACK 延遲與時脈延展（預設 0）、Frontend 各狀態的長度。這些都是參數，硬體數值出來後直接改。

### 2.15 就緒等級 L0／L1／L2（2026-11-20）

規格 v31 交接文件 9.3 節的分級：建置結果可以相信到什麼程度。**等級取決於哪些數值已對照硬體確認，與程式是否建置成功無關；它不改變任何計算結果。**

| 等級 | 條件 | 可以做 | 不可宣稱 |
|---|---|---|---|
| L0 結構 | 還有編碼／擺放／開機介面的群組未確認 | 檢查程式、看版面、模擬、比較做法 | 映像能在硬體上開機或正確執行；任何週期數是保證值 |
| L1 二進位核准 | profile 的 `pc_width`、`same_region`、`placement`、`eeprom`、`layout`、`descriptor_endian`、`device_map`、`alu` 八組都已 `confirmed` | 燒錄映像 | WCET 或事件延遲是保證值 |
| L2 時序核准 | L1，加上 `latency`、`events` 已確認、取指相關的硬體參數狀態為 measured／confirmed、且 WCET 涵蓋所有等待 | 簽核時序 | 未經 RTL 驗證的架構時序 |

* **目前所有專案都是 L0**（預設 profile 沒有任何群組被確認）。
* **L2 目前無法達到**：WCET 還不能對「等另一個 sequencer」的時間定出上界（見 2.14 的限制），這一項會一直列在缺口裡，直到工具支援。
* 對應的決定（使用者同意）：移位方向 `shift_dir` 沒有自己的鍵，隨 `alu` 群組一起確認；取指相關參數屬 L2，以 `.simparams` 的 `KEY.status = measured` 判斷（`fetch.source = sram` 或 `fetch.read_mode = instant` 是觀察用的設定，本身就擋住 L2）。
* 哪裡看得到：IDE 狀態列右下的「Readiness: L0」（橘＝L0、藍＝L1、綠＝L2），點一下開啟說明視窗（可以做什麼、不可宣稱什麼、還缺哪些、各自怎麼補；不是強制回應視窗，會跟著建置更新）；F7 的輸出在有 WCET 且未達 L2 時註明「僅供規劃」；`asmc --readiness` 列出同一份清單；`validation.json` 有 `readiness` 欄。
* 說明視窗全部有中文：等級、可做／不可宣稱，以及每個缺口的標題、原因與補法（`ui/readiness_texts.cpp`；核心只說「缺什麼」——`ReadinessItem::code`、`id`、`value`——句子由介面組成）。profile 群組的標題與說明是核心原文的翻譯，測試會在核心改了文字而介面沒跟上時失敗。`asmc --readiness` 的文字仍是英文。
* 順帶修正的錯誤：`eeprom` 群組在表格中是可確認的，但 profile 的載入器不接受 `confirmed = eeprom`，所以它永遠無法被確認；已修，並加測試確保兩邊一致。

### 2.16 預設取指方式可以切換（2026-11-20）

規格 v31 寫的是開機把 ROM 載入 SRAM、執行時從 SRAM 取指；使用者 2026-11-05 口述的硬體則是每道指令經 I2C 讀 EEPROM（落差見 `docs/SIM_VS_SPEC.md` 1.2）。在確定哪一個是實際硬體之前，兩種都要能方便地使用：

* **怎麼切換**（2026-11-20）：IDE 的 **Debug → Default Fetch Model（預設取指方式）** 有兩個選項——「每道指令都從 I2C EEPROM 讀出（依硬體的口述說明）」＝`eeprom`，與「開機時把程式載入 SRAM（依規格 v31）」＝`frontend`。這是使用者層級的設定（`sim.fetch_default`，出廠為 `eeprom`，使用者決定），存在 IDE 的設定裡、不寫進專案；切換後會重新建置，週期數與 WCET 跟著變。專案的 `.simparams` 若自己設了 `fetch.source`，以專案為準（選單最下面一行會顯示目前實際使用的是哪一種）。命令列沒有這個設定，用 `--param fetch.source=frontend` 指定。
* 出廠預設為 `eeprom`（使用者決定，2026-11-20），既有的數字與範例說明不變。

### 2.17 `.simparams` 檔說明每個參數的用途（2026-11-20）

* IDE 存 `.simparams` 時，每個參數上方有兩行註解：第一行是用途，第二行是單位、初始值與範圍（或選項）；檔案開頭三行說明這個檔是什麼、量測後怎麼標記。
* 註解依當時的介面語言寫入：繁體中文介面寫中文（71 個參數都有中文用途說明），英文介面寫參數目錄的英文說明。
* 註解以 `;` 開頭，讀檔時略過；**每次存檔都重新產生**，所以手寫在檔案裡的註解不會保留，要留的說明請寫在 `KEY.note`。
* 範例 14、17 與 `profiles/fpga_params_example.simparams` 已改成這個格式（中文），原本寫在註解裡的說明移到 `.note`。
* 參數面板也用同一份文字（2026-11-20）：「所有參數」視窗、方塊與積木的參數對話框、快速參數，其說明、量測方法（67 則）與單位都依介面語言顯示；搜尋同時比對中英文。
* 「所有參數」視窗的**備註欄**一律有內容（使用者要求，2026-11-20）：使用者自己寫了備註就顯示那一則，沒寫就以較淡的顏色顯示這個參數的用途（依介面語言）。編輯這一格編的是使用者自己的備註，清空後用途會再出現。
* **用途也寫進檔案的 `KEY.note`**（使用者要求，2026-11-20）：存檔時，使用者沒寫備註的參數，`KEY.note` 寫入它的用途（依介面語言）；使用者寫了備註就寫使用者的。讀檔時，內容與用途相同（目前介面語言的用途，或目錄的英文說明）的 `KEY.note` 視為工具寫的、不算使用者的備註，所以不會讓參數顯示成「有人寫過備註」，換語言存檔時也會跟著換。限制：用另一種語言寫的用途備註（例如中文介面存的檔在英文介面開啟）會被當成使用者的備註保留下來。
* 做法：核心的 `SimParams::serialize(words)` 接受「檔頭＋每個參數的說明」；服務層以 `setSimParamsFileWords` 取得介面的用語（預設為核心的英文）；介面的用語在 `ui/param_texts.cpp`，以參數的鍵查翻譯。

### 2.18 一致性測試套件：四層都有了（編碼、行為、時間、錯誤偵測）（2026-11-20）

`conformance/`：確認「工具產生的位元組，硬體解出來是不是同一道指令」。不需要等任何問題的答覆就可以拿去 RTL 模擬跑。

* 十支短程式，各針對一類編碼：CSR 寫入與分支、MOV 與常數池、ALU 算術／比較／邏輯／移位、`ALU_STATUS` 旗標、cascade、CSR 讀回、Peri 的 XFER／PUB。
* 每支把結果寫到「結果 CSR」（預設 `0x600` 起，可用 `--res-base` 改），最後寫入完成標記。運算元特意挑過，讓每種運算的結果都不同，所以從錯的值能反推硬體實際用的編碼。
* `EXPECTED.md`：每個位址的預期值、取決於哪個假設、結果不同時怎麼判讀（中文）；另有 CSV。
* `make_conformance.py` 產生一切，並輸出各種格式的映像（邏輯映像 bin／hex、layout、SRAM 字、開機載入計畫、EEPROM 映像、清單）。
* 預期值由產生器**依規格文字獨立計算**，不是抄模擬器；模擬器跑同一批程式，160 個數值全部一致。
* 反向驗證：把燒錄映像交給「用另一組編碼」的解碼端執行（SUB／MUL 對調、LT／GE 對調、描述子大端、DeviceMap 另一種排列等九種），對應的測試都會失敗——證明測試抓得到。移位方向沒有 profile 鍵，無法這樣驗，只能靠 `c06` 在硬體上實測。
* 第 1 層對應的問題：7.4 的 D1–D6（含 `shift_dir`）。
* **第 2 層（行為）五支**：`b01_timers`（計時器是一顆還是兩顆，即 7.3 與 `SIM_VS_SPEC` 的 Q1；只看寫入的先後順序）、`b02_poll_ready`、`b03_slot_overrun`、`b04_nack_error`、`b05_done_error`。除了最後的值，還檢查「哪個位址先被寫入」與 I2C 匯流排上的交易順序；模擬器在兩種取指模式下各跑一次都要成立。三支用到板子自己的 CSR（計時器、poll、done／error），位址與位元在 `conformance/conf_board.inc`，**目前是範例值，上硬體前要改成實際的**。以環境檔模擬「一顆共用的計時器」時 `b01` 會失敗，證明它分辨得出兩種答案。
* **第 3 層（時間）八支量測程式**與 `make_timing.py`：ALU、MOV、分支、EXEC_CSR 各形式、Peri 的 CSR／分支／PUB、EXEC_XFER 的 I2C 時間、兩個計時器的 tick、有競爭的 CSR 寫入。這一層沒有「正確答案」，是量測工具：兩段不同數量的同一道指令夾在標記之間，相減得一道指令的時間；`TIMING.md` 給出模型在 EEPROM 取指、SRAM 取指、不計取指三種情形下的預測；`--measured 檔.csv` 把硬體量到的數字與預測並排，指出最接近哪種取指方式、執行週期該是多少、要改哪個參數；`--params` 可用回填後的參數重新預測。自我檢查（`ctest` 的 `timing_kit`）：關掉取指時十八個項目都等於規格 14.3／14.4 的規劃公式（產生器獨立計算）、計時器 tick 為 2、有競爭不會更快。另以「另一組參數的模型」當假想硬體量測，比對工具正確指出取指方式與每個被改的參數。**它也是回答 Q5（取指方式）最直接的方法。**
* **第 4 層（錯誤偵測）四十八份映像**與 `make_faults.py`：對應 `docs/HW_FAULT_DETECTION.md` 55 列中的 48 列（編號相同）。組譯器不會產生不合法的指令，所以每份映像是「合法的載體程式＋改掉一兩個位元組」；受測指令前後各有一個標記。`FAULTS.md` 列出每個案例改了哪個位元組（邏輯位移、EEPROM 位址、SRAM 字與 lane）、模型的錯誤碼與停止的 pc、哪些標記會出現；`faults_result_template.csv` 供硬體回報。自我檢查（`ctest` 的 `fault_kit`）：每支載體正常跑到結尾、每份改過的映像在受測指令處報出表列的錯誤碼。另外核對過三種格式（邏輯映像、EEPROM、SRAM 字）逐位元組一致。模型不是標準答案：硬體不偵測的項目請照實記錄。B6（分支目標落在指令中間）模型不檢查，最需要硬體的答案。
* `conformance/HW_TEAM_GUIDE.md` 與 `.pdf`（2026-11-23，第 2 版）：給硬體團隊的使用說明，十四章、19 頁、11 張圖。不假設讀者用過我們的工具：背景（架構、指令與描述子、映像與區段位置、測試怎麼回答）、測試平台的準備與檢查表、三種載入做法、`c01` 逐步範例、建議順序、四層各一章、回報（含範例與五個直接問的問題）、疑難排解、名詞。圖由 `conformance/figures/make_figures.py` 產生（SVG；`ctest` 的 `guide_figures` 確認一致）。圖內的標題是粗體：轉檔環境的中文字型沒有粗體字重，所以粗體文字另外以同色描邊加粗。三個產生器已在 Windows 原生的 Python 3 上執行過。順帶更正：第 4 層只有 X 開頭的案例需要 I2C 裝置 `0x2F`（先前寫成 P、R、U、X）。
* 不涵蓋：第 4 層未納入的 7 列（F1、F2、M5、M6、V6、E2、E3）；硬體事件（事件來源未知）；影像時序的條件與延遲、事件派送與結果槽取用的延遲；量測結果要人工填進 CSV（直接匯入 ILA／VCD 仍是 S8）。

### 2.19 計時器定義為兩顆獨立的（2026-11-20）

使用者把「Main 與 Peri 各有一顆獨立的計時器」定為本專案的規格（`docs/TIMERS.md`）：九條定義（獨立、歸屬、只共用時脈、不是共用資源、啟動／再次啟動／清除的行為、只設旗標不觸發事件、未啟動的情形）、模擬器的對應實作、驗證方式（`conformance/b01_timers` 的四個判定條件與不通過時的判讀）、以及這個測試本身的反向驗證。模擬器原本就是這樣做的，程式沒有改；改變的是這一點從「假設」變成「定義」，`timer.shared` 實驗因此取消。硬體驗證尚未執行。

---

### 2.20 模擬器頁面：架構圖上緣不再被遮住、時間軸可以收起（2026-11-23）

使用者回報的三個問題，都在模擬器頁面的 ISA Top 架構圖：

* **最上面那條 EXEC_CSR 連接線的名稱被標題列遮住**：那條線離圖的上緣只有 8 個單位，名稱寫在線的上方，落在畫布之外。畫布上方現在留 16 個單位（`isa_top_view.cpp` 的 `kTopRoom`；繪圖、點擊判定、`boxRect`、畫布大小與「符合視窗」都算進去）。換別的配置檔（`isatop.layout`）也適用。
* **「開始除錯 (F5) 才能即時看到這張圖…」這行字和同一條線疊在一起**：它原本直接寫在圖上，現在是標題列裡的一個標籤（`isaTopHint`），除錯開始後隱藏；頁面窄時它被截短，不會把按鈕擠出去。
* **時間軸開關**：標題列新增可切換的「時間軸」按鈕（`isaTopTimeline`），關掉時下方整塊（執行控制、勾選列、週期滑動顯示區、定序器列表）隱藏，架構圖用掉整頁；設定存在 `simulator.timeline`。

測試：`theSimulatorPageHoldsTheParametersAndTheExecutionTogether` 增加這三項的檢查（Linux offscreen）；Windows 上的實際畫面未以測試執行。

**時間軸重新顯示時會卡一下**（使用者回報，同日）：在 Linux 上量測，切換本身只要幾毫秒，時間花在時間軸的重畫——十萬週期的執行縮到一個畫面寬時有幾萬道指令，每一道（以及基準列的每一道、每一個標記）都各畫一次，即使它們落在同一個像素。一塊 1756×134 的區域重畫一次 29 ms，而顯示時會畫兩次。
現在每個像素只畫一道指令、每種標記一個（被選取或游標所在的那一道一定畫）；基準列也只從畫面內的第一道開始。重畫 29 ms → 5 ms，重新顯示 70–88 ms → 約 22 ms（Linux offscreen）。平常的重畫（游標移動、拖曳、即時更新）同樣受惠。
另外，時間軸隱藏期間不再跟著除錯更新（每次更新要統計整段歷史），重新顯示時補讀一次。
測試 `aLongRunIsDrawnOnePerPixel`：十萬週期的執行畫出來的指令數不超過寬度的兩倍。**這個卡頓沒有在 Windows 上重現與量測**（依規定不從 WSL 執行 Windows 介面），修正是依 Linux 上量到的成本做的，要請使用者在實機上確認。

### 2.21 積木：每一個選單都查過，修正四個問題（2026-11-23）

使用者要求逐一確認積木上的下拉選單。做法：把每一種積木放進編輯器，找出它每一個帶選單的部位，對每個選項實際點選一次，檢查選單內容、程式持有的值、積木顯示的值、產生的組譯文字能否組譯、復原。對象是一致性套件的 23 支程式轉成的積木、工具箱做出的每一種帶選單的積木、以及插在指令裡的選項元件。共 31 個部位、319 次點選。

找到並修正：

1. **選單裡有一列空白**：代表「不指定」的選項沒有文字（ALU 的正負號、數字的位元數等）。現在顯示「（不指定）」。
2. **有些選單叫不出來**：元件上可有可無的選項（數字的種類／正負號／位元數、計算與比較的「以…方式」、十個區域的「寫法」）在空白時不畫出來，所以沒有地方可以點；選回空白後整個消失，無法再設定。現在該元件的右鍵選單有「設定「…」」子選單（`BlockEditor::addHiddenChoices`）。
3. **插在指令裡的選項元件改了值，外層指令不跟著變**：指令的文字鏡像（mirror）停在舊值，而其他部位的顯示條件與檢查都讀它。例：插著的運算元件改成 SHL，文字變成 `ALU SHL`，但外層不出現「移幾位」、也不提示，組譯失敗；而且鏡像與元件不一致的檔案在讀入時會丟掉元件、退回舊值。現在每次編輯後鏡像都跟著元件（`blocks_edit.cpp` 的 `settle`）。
4. **被選項隱藏的部位仍寫進程式**：ADD 改成 AND 之後正負號那一格被隱藏，但 `ALU AND unsigned` 照樣產生並出現警告，看不到也清不掉。現在：一次編輯讓某個部位隱藏時，它一併清空（一步復原）；原本就不該有卻有值的部位（手寫的文字）會畫在積木上，讓人看得到、拿得掉；一次編輯讓某個部位出現時，若定義有起始值就填上（`FieldDef::fill`：移位的位數＝1）。I2C 傳輸這種由多個部位組成一段文字的積木不清空（`len=`、`ext=` 決定它是哪一種形式）。

沒有改、屬於合理行為的：I2C 傳輸改成 WRITE 後需要再填「資料」（積木上出現空格並有提示）；多位元組的 WRITE 硬體不支援（有提示）。

測試（`ui_tests.cpp`，三項）：`everyListOfEveryBlockWorks`、`anInstructionFollowsTheListOfAComponentPluggedIntoIt`、`theOptionalListsOfAComponentAreInItsContextMenu`。

### 2.22 積木：可輸入的下拉清單一展開就消失（2026-11-23）

使用者回報：積木上的清單有兩種——彈出式選單可以正常選；另一種真正的下拉清單一展開就消失，無法選。

後者是 `FieldEditor`（可以打字的方框，附一個下拉清單，列出合適的名稱：標籤、CSR、裝置、常數…）。原因：**方框裡的文字剛好是清單中的一項時**（例如跳到 `start`，而程式裡有 `start` 這個標籤），按箭頭展開清單會讓輸入框失去焦點，Qt 的下拉方塊此時自己發出 `activated`（文字等於某一項），程式把它當成「使用者選好了」而關閉整個編輯框。文字不在清單裡的部位（例如數字）不受影響，所以看起來是「有些可以、有些不行」。

修正（`ui/field_editor.cpp`）：只有清單剛被關上（`hidePopup`，同一次呼叫內）之後的 `activated` 才算選取。

順帶（`ui/block_editor.cpp`，`choiceMenuPosition`）：彈出式選單放不下時原本會被系統往上推、蓋在游標上；現在依序放在部位的下方、上方、旁邊，不會蓋住部位本身。

測試：`theDropDownOfATypedPartStaysOpenAndPicks`（每個有清單的可輸入部位：箭頭展開後留著；從清單點一項會成為該部位的值）、`theMenuOfAPartIsNeverUnderThePointer`（定位規則，以及五個範式裡每個選單）。

### 2.23 虛擬 I2C 模組（2026-12-08，`docs/EDGE_SENSORS.md` W-2）

模擬器新增第二種內建 I2C 裝置 `kind = virtual`（`core/src/sim/virtual_device.cpp`，語法見 `docs/SIM.md` 第 4b 節）：完全模擬的假資料，但行為像一顆真的 sensor——寫入有效果（含唯讀、寫 1 清除）、暫存器指標與自動遞增、欄位編碼（u8～s32、大小端、倍率與偏移，超出範圍截斷）、六種產生器（固定、斜坡、正弦、雜訊、亂數、表格，可相加）、連續或命令觸發的量測與 ready bit、錯誤注入（每 N 筆 NACK、數值卡住、跳值）。所有會變的東西都在模擬器的裝置狀態（快照）裡，雜訊與亂數由「種子＋樣本編號」算出，所以倒轉後結果相同。

* `scripted` 與 `I2cDevice` 介面沒有改，既有範例與測試結果不變。
* `.achw` 的 `kind = virtual` 由同一個解析程式檢查（`asmhw check`、設計器問題清單），產生器可能超出欄位格式時警告。
* 硬體設計器：暫存器表的列類型跟著裝置種類切換，說明文字也跟著換；不屬於該種類的列原樣保留（以前遇到不認得的類型會被改成第一項）。
* 尚未做：從 CSV 檔讀數值（W-9a；現在用 `table`）、元件範本（W-1）、ISA Top 卡片（W-9h）。

測試：模擬器 `t_virtual_device`（27 項，含端到端的快照還原）、硬體描述（5 項）、介面 `aVirtualDeviceGetsItsOwnRowTypesAndKeepsThem`。

### 2.24 Sensor 定義（2026-12-08，`docs/EDGE_SENSORS.md` W-1）

使用者自己定義 sensor（沒有內建清單）：`.achw` 新增 `[sensor 名稱]`（類型、輸出單位、預設位址、識別暫存器、欄位、虛擬模組的預設產生器與其他鍵），裝置用 `sensor = 名稱` 選用（語法見 `docs/HARDWARE.md`「Sensor 定義」）。

* `kind = virtual` 的裝置在產生環境檔時展開定義（裝置自己的鍵優先），所以模擬器核心沒有改。
* 選用定義的裝置在產生的定義檔得到 `.equ 裝置_欄位` 與 `裝置_ID`，Peri 程式可以寫 `ext=[IMU_GYRO_X]`。
* 檢查：同一個解析程式確認定義能組成虛擬模組；欄位或識別暫存器共用 byte、暫存器大於 0x3FF 時警告。
* 硬體設計器：「Sensor 定義」群組與表單（欄位表、類型可輸入的下拉）、裝置的「Sensor 定義」選單（帶入預設位址）、改名時裝置跟著改、匯出到 `lib/sensors`、從檔案匯入（同名先問再取代）。
* `lib/sensors/`：MPU6050（陀螺儀）、TMP102（溫度）、HDC1080（濕度）各一份 `.achw` + `.inc`，以及 README（虛擬模組與真實元件的差異）。SHT31 因 CRC 沒有附。
* 沒有 `[sensor]` 的舊描述，產生的檔案不變；但用了 `[sensor]` 的描述，舊版工具讀不了。

測試：硬體描述 `t_sensors`（45 項，含三份範例的讀寫、產生、組譯、模擬器端到端讀識別暫存器）、服務層 `t_sensor_library`（7 項）、介面 `aSensorDefinitionFillsAVirtualDeviceAndGoesToTheLibrary`。

### 2.25 Sensor 範例 18–20（2026-12-08，`docs/EDGE_SENSORS.md` W-3）

三個新範例，都用硬體設計器的 `board.achw`，裝置是用 `lib/sensors` 的 sensor 定義做成的虛擬 I2C 模組；裝置把產生器覆蓋成固定值，情境檔檢查手算的值。

* `18_tmp102_temperature`（樣式 P-A）：讀溫度暫存器，Main 交換位元組並 `SHR 4 signed`，25 °C → 400（0.0625 °C 一格）。
* `19_hdc1080_humidity`（樣式 P-C）：寫指標觸發量測、計時器分 4 段等 15 ms（L-5、L-6）、讀 4 bytes；Main 寫原始值（換算交給主機，L-7）。
* `20_multi_sensor`：MPU6050、TMP102、HDC1080 三顆、三個 service id，Main 依 id 分派；Peri 每次發佈後休息一個計時器週期，避免結果槽「留舊丟新」掉資料（情境檢查 `slot.overrun == 0`）。
* 原規劃的 SHT31（資料帶 CRC）改成 HDC1080：虛擬 I2C 模組產生不了正確的 CRC（使用者決定）。
* 範例 README 的「試試看」都實際跑過：少等時讀到 0、拿掉休息時掉資料、W510、W517、−10 °C 的負數換算。

`check_samples.py` 沒有改：它自動掃到新專案（每個 8 項：描述有效、產生檔最新、建置、反組譯、EEPROM、情境）。

### 2.26 ISA Top 虛擬裝置卡片（2026-12-08，`docs/EDGE_SENSORS.md` W-9h 虛擬部分，10.13.6）

* 模擬器每顆 I2C 裝置記錄 XFER 次數、NACK 次數、最近一筆交易，跟快照一起倒轉；`Simulator::deviceStatus()` 列出裝置與虛擬欄位「現在這一刻」的產生值（`docs/SIM.md` 4c）。
* ISA Top 佈局格式新增 `devslot`；內建佈局把卡片放在架構圖下方（每列 4 張、最多 8 張）。只有 `kind = virtual` 裝置有卡片；沒有時畫面不變。
* 卡片：名稱、位址、sensor 定義與類型、最近交易、各欄位值與單位、統計；交易時只有那張閃；點擊開硬體設計器並選到該裝置；倒轉時顯示當時的內容。
* 範例 `20_multi_sensor` 的 README 加上「在 ISA Top 看三張裝置卡片」。
* 追加（同日）：卡片用連線接到 i2cm_top（`devslot from=`），交易完成時只亮被讀寫那張卡片的支線，NACK 為紅色；沒在 Debug 時卡片也跟著環境檔顯示，新增／刪除 virtual 裝置馬上反映，Debug 中改了會提示重新開始。閃爍改用每顆裝置的交易次數判斷，高速執行時也不漏。卡片內「last」、統計與該次交易讀到的欄位列閃淡黃色（模擬器在交易前算出碰到的欄位，`DeviceTransaction::touched`）。
* 未做：④ 真實 sensor 的卡片（等 W-9g／W-9b）、右鍵開產生器設定。

### 2.27 範例 21：看得到 sensor 在動（2026-12-08）

* `sample/21_sensor_watch`：範例 20 的程式與三顆 sensor，產生器改成會變化的值（陀螺儀正弦／斜坡／雜訊、TMP102 斜坡 20→35 °C、HDC1080 溫度與濕度正弦），`sensor_watch.simparams` 把 `sim.speed` 設成每秒 100,000 週期（範例 20 用預設 1000 時，第一次讀 sensor 要等約 2 分鐘、一輪約 25 分鐘，看起來像沒在讀）。
* 情境檔不比對精確值，檢查兩輪的 service 順序、結果槽與 CSR 的原始值在產生器範圍內、`slot.overrun == 0`、`peri.error == 0`。
* 程式碼與工具沒有改；`check_samples.py` 自動掃到（8 項全過）。

### 2.28 CH341 即時轉送：模擬時讀真實 sensor（2026-12-09，`docs/EDGE_SENSORS.md` W-9g＋最小 W-9b，10.15）

* `.achw` 新增 `[connection 名稱]`（`type = ch341`、`speed`）與 `[datasource]`（`裝置 = live 連線 [addr=]`）；檢查連線、類型、速度、同一條連線位址不重複（M-4）；不進產生的檔案（`docs/HARDWARE.md`）。
* 核心：`SimConfig::deviceKinds`（裝置改用別的種類，環境檔不變）、`I2cReply::linkError` → NACK＋`StopReason::DeviceLink`、`I2cDevice` 的卡片介面（`source`、`reportsNack`、`fieldsNow`、`touchedBy`）、`decodeDeviceFields`（`docs/SIM.md` 4c、4d）。
* IDE：`services/live_relay.*`（`I2cLink`、CH341 驅動〔動態載入 `CH341DLLA64.DLL`，Windows〕、`FakeLink`、`LiveRelay`）；`Debugger::start` 開啟連線，失敗時彈出「改用虛擬 I2C 模組／停止模擬」；模擬中途失敗時停下並詢問，改用虛擬後自動繼續；有裝置由真實 sensor 回答時，重新開始與倒轉先確認。硬體設計器新增「裝置資料來源」頁（連線表、本機 index、[測試連線]、裝置來源表）。ISA Top 卡片：真實 sensor 綠色 `CH341 #0`、改用虛擬後琥珀色、`NACK -`、欄位值是讀到的 byte 換算。
* 範例 `sample/22_ch341_mpu6050`（接線與實機檢查清單在 README）。**尚未接實機**：CH341 驅動只在沒有硬體的情況下建置與測試（假連線）。
### 2.29 範例 23：ISA Top 每個時序方塊都會動（2026-12-10）

* `sample/23_timing_watch`：範例 21 的三顆 sensor，加上畫面時序（`[timing]` 一幀 20,000 週期、消隱 4,000）、Main Timer（`MAIN_TPER`、`MAIN_CTRL`）與 PGL 提交流程：Main 收到結果 → 設 `PGL_PENDING`（`set:pgl_pending`）→ Main Timer → 等 `PGL_COMMIT_ELIGIBLE` → 一次提交四個值（`.wcet commit_write`，22 週期）→ 清 `PGL_PENDING` 與 `FRAME_END_EVT`（`clr:pgl_pending`、`frame_end_clear`）→ 等下一幀。Frame Timing、Main Timer、Main Status Flag 的列都會動；只有 `wcet_pgl`、`wcet_ae`（固定參數）與 Main Timer 的 `period` 不動。
* `timing_watch.simparams`：`fetch.source = frontend`（經 EEPROM 抓指令一條約 7,000 週期，提交會落到 4,000 週期的視窗外）、`frame.wcet_pgl = 22`。
* `check_samples.py` 跑情境時改為套用專案的 `.simparams`（`--params`，和 IDE 一致）；範例 14、17、21 結果不變。

### 2.30 範例 24：CSR 讀回 MAIN_CSR_DATA_BUF（2026-12-10）

* `sample/24_csr_readback`：示範 `MAIN_CSR_DATA_BUF` 怎麼讀、怎麼寫。
  * 第一個會走到 ISA Top READ／MOV 線的範例。之前只有範例 08 的錯誤示範用到 `READ8`。
  * 流程：`WRITE_SP`／`WRITE8` 寫兩個 CSR → `READ_BUF`／`READ8` 讀回 buffer → `MOV` 搬進 ALU 比對 → 讀出、加 1、寫回 5 次。
  * 情境 7 項檢查，零警告。
* `docs/ASM_SYNTAX.md` 的 CSR 讀回說明指向這個範例。

### 2.31 ISA Top 編輯版面：拖曳方塊、自動繞線、保存與匯出入（2026-12-10）

* 新增 `AssemblyCoreIDE/services/isa_route.h/.cpp`，負責移動方塊、自動繞線、擺放規則、位置設定、匯出版面檔和標籤位置。細節見 `docs/SIM_VISUAL_DESIGN.md` S4 的「編輯版面」。
* 版面格式：`devslot` 多一個 `trunk=` 選項。
* services 測試新增 42 項，總共 587 項。
* 第 2 段已完成：IDE 的「編輯版面」開關、拖曳（對齊格線、紅綠預覽框、`Esc` 取消）、`Ctrl+Z` 復原、全部重新繞線、標籤避開線段、滑鼠停在線上顯示名稱。新增 9 段介面文字的繁中翻譯。UI 測試新增 `theIsaTopLayoutIsEditedByDraggingTheBoxes`。
* 第 3 段已完成：
  * 修改存在本機設定 `isatop.edits.*`，重新開啟 IDE 會還原；新版 IDE 改了內建版面時，對不上的線會重新繞。
  * 「版面」選單新增重設版面、匯出版面檔、匯入版面檔、改用內建版面。
  * 新增 10 段繁中翻譯；services 測試新增 5 項，總共 592 項；UI 測試新增 `theIsaTopKeepsItsLayoutEditsAndExportsThem`。
* 編輯時的擺放空間：使用者回報「整張」或「100%」時拖不出原版面範圍。改為編輯時右邊、下面多留 400／300 單位的空白，方塊放進去後空白再往外推；三個縮放按鈕都算進空白；拖到視窗邊緣會自動捲動。新增 UI 測試 `theIsaTopGivesRoomToDragInto`。
* 還沒有人實際在 Windows 上用滑鼠操作過（第 3.4 節）。

### 2.32 錄製與重播、倒轉用錄製（W-9a／W-9f，2026-12-10）

* 錄製檔 `.rec`（文字，一行一筆交易）；core 的重播裝置（`SimConfig::replays`，讀到第幾筆存在模擬器狀態裡），交易對不上時可設定，預設停止（`StopReason::ReplayMismatch`）。細節見 `docs/SIM.md` 4e。
* asmsim：`--record`、`--replay DEV=FILE`、`--replay-mismatch`，對不上時結束碼 3；順便修正停止原因名稱表缺 3 個名稱的問題（遇到取消、時間到、連線失敗會讀到表外）。
* `.achw`：`裝置 = replay 檔案 [on_mismatch=stop|virtual]`；live 可加 `on_mismatch=stop|virtual|live`（`docs/HARDWARE.md`）。
* IDE：即時轉送時真實 sensor 的回答存進這次除錯的錄製，每次停下寫到輸出資料夾的 `.rec`（本機設定 `live.record`，預設開）。倒轉、重新開始時已發生的交易由錄製回答，不再送給 sensor，原本的確認視窗改成輸出面板的一行說明。硬體設計器新增「重播」來源、「對不上時」欄、「錄製」勾選；ISA Top 重播卡片是紫色。
* 範例 25 `25_replay_mpu6050`（錄製檔是 asmsim 從虛擬模組錄的範例資料，陀螺儀數值手改，已在檔頭與 README 註明）；`check_samples.py` 會讀 `[datasource]` 的 replay。
* 測試：模擬器測試新增 1 組（總共 402 項）、services 新增（總共 603 項）、UI 測試新增 `aReplayedDeviceAnswersFromItsRecording` 並擴充 `theLiveRelayTalksToARealSensor`；新增 20 段繁中翻譯。
* 尚未做：從 CSV 讀資料；實機錄製要等 CH341 實測。

### 2.33 掃描匯流排與指定裝置（W-9e，2026-12-10）

* 硬體設計器「裝置資料來源」頁新增 [掃描匯流排]：逐一試選定連線的 0x08～0x77。能回報 NACK 的轉接器看 ACK；CH341 從暫存器 0x00 讀 2 byte，不是全 0xFF 才算有裝置，並讀各 sensor 定義的識別暫存器比對。結果表可以把位址「指定給」模擬中的裝置。細節見 `docs/EDGE_SENSORS.md` 10.4.1。
* 服務層 `scanConnection`、`scanProbesOf`（`AssemblyCoreIDE/services/live_relay.*`）；掃描只寫暫存器指標。
* 測試：services 新增掃描測試；UI 測試 `theLiveRelayTalksToARealSensor` 加上掃描與指定。
* 順便修正 MSVC 警告 C4996（錄製檔名用的 `localtime` 改成 `localtime_s`／`localtime_r`）。
* 尚未做：實機掃描（等 CH341）、COM port 列舉與交握、CH347。

### 2.34 發佈資料夾附上 VC++ 執行階段（A17，2026-12-11）

* 以前 `dist\msvc2026` 沒有附 VC++ 執行階段，沒裝 Visual Studio 或 VC++ 可轉散發套件的電腦連 IDE 都開不起來。
* 新增 `tools/check_dist.py`：只讀 PE 檔頭（一般與延遲載入的匯入表，結果與 `objdump -p` 對照一致），列出資料夾裡每個 exe／dll 需要的 DLL，分成「在資料夾」「Windows 本身（`api-ms-win-*` 與系統資料夾）」「缺少」。VC++ 執行階段一律要在資料夾裡，就算這台電腦的系統資料夾有也不算。`--fix` 從本機 VS redist 複製缺的檔案；結束碼 0 = 齊全、1 = 有缺、2 = 參數錯誤。
* 實際缺的是 5 個：`msvcp140.dll`、`msvcp140_1.dll`、`msvcp140_2.dll`（`Qt6Gui.dll` 需要）、`vcruntime140.dll`、`vcruntime140_1.dll`，已從 VS 2026 Community 的 `Microsoft.VC145.CRT` 14.52.36815 複製到 dist（約 1.2 MB）。
* `CH341DLLA64.DLL` 是執行時才載入，隨沁恆驅動安裝，不附；腳本列成 NOTE。
* 尚未做：在沒裝 Visual Studio 的電腦上實際開啟（這台電腦裝了 VS，無法模擬）；安裝程式（要另外安裝 Inno Setup 或 NSIS，未做）。

### 2.35 建置摘要（A6／U7，2026-12-11）

* 新增 `asmc --summary` 與 IDE「建置摘要」面板（下方，和「問題」「輸出」並排），內容一樣：映像、程式碼、SRAM、EEPROM 和每張描述子表對照上限的用量（最滿的排前面），WCET（標明規劃值），事件反應時間，呼叫模型與 softret 保留的 scratchpad byte，就緒等級。細節見 `docs/ASM_SYNTAX.md` 8.1。
* 90% 以上標「接近上限」（IDE 黃色），超過標「超過上限」（紅色）；建置失敗時不會顯示「全部放得下」。IDE 每一列的滑鼠提示說明數字的意義、上限的 profile 鍵、超過時的錯誤碼。
* 計算在 core（`core/include/asmcore/summary.h`、`core/src/summary.cpp`），命令列和 IDE 共用；介面在 `AssemblyCoreIDE/ui/build_summary_panel.cpp`。
* 測試：核心 12 項（門檻、排序、softret 保留區、WCET、建置失敗）；UI 測試 `theBuildSummaryShowsWhatFits`。新增 63 段繁中翻譯。
* 尚未做：各產物檔案的用途清單（U7 的另一半）、呼叫模型比較（P2）。

### 2.36 專案樹的右鍵選單（A4，2026-12-11）

* 專案面板新增右鍵選單：
  - 專案名稱：新增原始碼／情境／積木程式、加入現有檔案、設定硬體描述／模擬器參數／profile／環境、開啟專案資料夾。
  - 群組：新增、加入現有檔案；一個檔案的群組可以更換。
  - 檔案：開啟、重新命名、從專案移除（檔案留在硬碟上，先確認；有未存檔的修改時會提醒）、原始碼上移／下移、複製路徑、開啟所在資料夾。
* 原始碼可以拖曳排序（原始碼的順序就是組譯順序）。
* 重新命名：硬碟上的檔名、專案設定、開啟中的分頁一起改；文字編輯器的未存檔內容跟著搬，其他分頁（硬體設計器等）會先關閉、詢問存檔，再用新名稱開啟。其他檔案裡仍引用舊檔名的 `.include` **不自動修改**，列在「輸出」面板並跳出提示。
* 限制：積木產生的原始碼不能改名或移除（選單會說明原因）；積木檔（`.acblk`）不能在 IDE 內改名；不提供搬到其他資料夾與刪除檔案。
* 程式：`AssemblyCoreIDE/services/project_edit.*`（不含 Qt）、`Workspace::renameFile`、`IFileSystem::rename`、`ui/project_panel.cpp`（專案面板從 `panels.cpp` 移出）。
* 測試：services 新增 16 項（加入、移除、排序、改名、找 `.include`、檔案系統改名）；UI 測試 `theProjectTreeEditsTheProject`。新增 50 段繁中翻譯。
* 尚未確認：實際用滑鼠拖曳（測試直接呼叫拖放的處理函式，Qt 的拖放事件在 offscreen 測試送不到）。

### 2.47 Edge 自動偵測 P5：實機驗證工具（軟體部分完成，實機測試暫緩，2026-12-15）

* 使用者決定：硬體不足，V-1～V-11 的實機測試延後；P5 先交付驗證工具，硬體到了照文件做。狀態：軟體部分完成（驗證工具、診斷報告、自動測試），實機測試暫緩（硬體不足）。
* 命令列工具 `acide_hwcheck`（`AssemblyCoreIDE/tools/hwcheck/`，不用 Qt，隨發佈資料夾）：`list`（轉接器與列不出來的類型，V-1）、`watch [--seconds N]`（插拔事件附時間，V-2）、`scan --type T [--serial S|--index N] [--khz K] [--project X.acproj] [--sensors DIR]`（每個位址讀到的 byte、對上的 sensor、P4 的規劃，不寫任何檔案；V-5、V-6、V-11）、`report`；`--out FILE`、`--ch341-driver library|sdk`；結束碼 0／2／3／4。
* 診斷報告 `services/hw_report.*`（英文、格式固定）；IDE 的 說明 > 轉接器診斷...（`ui/hw_diagnostics.*`：[重新整理]、[複製]、[儲存...]），含轉接器狀態、`live.*` 設定、專案連線的綁定、最近 5 次掃描。
* 測試：services `t_edge_p5`（V-2、V-3、V-11 的軟體部分）、`acide_hwcheck_tests`（`t_usage`、`t_list`、`t_watch`、`t_scan`、`t_report`）；每個 V 項目對應的測試列在 `AssemblyCoreIDE/docs/IDE_PLAN.md` P5 清單的「自動測試」欄。
* 修正（補測試時發現）：(1) 除錯中拔掉轉接器再插回，下一個除錯工作階段會拿到連線池裡已失效的連線（`LiveRelay::adapterRemoved` 現在把它從連線池移除，`live_relay.cpp`）；(2) 除錯暫停中拔掉轉接器，卡片要等下一個畫面才變紅（`Debugger` 收到拔除後立即重送畫面，`debugger.cpp`）。UI 新增 `theEdgeScanStopsFromTheBar`（V-4）、`theEdgeScanStartsAtOnceWhenAutodetectIsAuto`（V-10 auto）、`theCardOfAnAddedDeviceFollowsItsAdapter`（V-7、V-3）、`theAdapterDiagnosticsReportWhatThePcSees`、`theAdapterReportKeepsTheLastFiveScans`。
* 文件：`docs/EDGE_HW_VERIFICATION.md`（準備、V-1～V-11 步驟、應有的畫面與輸出、先用的指令、要記錄什麼）、`docs/EDGE_HW_RECORD.md`（紀錄表，全部「未測」）；手冊新增 6.6「實機驗證與診斷」（原 6.6～6.8 改為 6.7～6.9）與 10.6 `acide_hwcheck`（原 10.6、10.7 改為 10.7、10.8）。
* 細節：`docs/EDGE_SENSORS.md` 10.20。

### 2.46 Edge 自動偵測 P4：插上轉接器時加入 Edge 裝置（2026-12-15）

* 使用者決定：(1a) 插上專案沒用到的轉接器時，編輯器上方提示列「[Scan and add devices] [Not now]」，按了才掃描；(2b) 一律新增裝置，即使已有同一種 sensor 的模擬裝置；(3a) 有回應但對不上 sensor 定義的位址只列出、不加入；(4a) 除錯中不提示，除錯結束後才提示；(5a) 專案沒有 `.achw` 時提示列是「Create and add devices」，先建立新的 `.achw` 再套用。
* `services/`：`edge_plan`（純 C++17：`edgeAdapterUsed`、`edgeProbes`（專案的 sensor 定義＋`lib/sensors/` 函式庫）、`planEdge`、`applyEdgePlan`（先過 `validateHardware`）、`edgePick`）、`edge_scan`（`EdgeScan`：背景執行緒掃描、可取消，結果經 dispatcher 回 UI 執行緒）。
* 加入的內容：一個 `[connection]`（類型＋序號或 index 為名，綁這台轉接器）；每個對上的 sensor 一個新 `[device]`（`kind = virtual`、DeviceMap 第一個空的 index、模擬位址被占用時改用下一個空的並寫 `addr=`）與 `[datasource] live`；定義來自函式庫時連同 `[sensor]`。DeviceMap 已滿、沒有空位址、沒有定義的略過並說明。
* 畫面：提示列（掃描進度、[Stop]）；確認視窗列出連線、裝置（每個可取消勾選）、不明位址、略過的；[Add] 存 `.achw` 與產生的 `.inc`／環境檔、綁定轉接器、輸出面板逐項記錄 `[adapters] added to …`、重新建置；使用者的程式不改。ISA Top：真實 Edge 裝置的卡片（live 綠、已拔除紅）有自己的粗外框，分支線同色；虛擬裝置維持細外框、灰色分支線（`IsaTopView::cardColour`）。設定 `live.autodetect`（`ask`／`auto`／`off`）。
* 測試：services `t_edge_plan`、`t_edge_scan`（31 項）；UI `theEdgeBarOffersToScanAPluggedInAdapter`、`theEdgeOfferCreatesAHardwareDescription`、`theEdgeOfferWaitsForTheDebugSessionToEnd`、`theRealDeviceCardsHaveTheirOwnColours`，並在 `theLiveRelayTalksToARealSensor` 檢查卡片來源。
* 手冊第 6 章新增 6.5 節操作步驟；`AssemblyCoreIDE/docs/IDE_PLAN.md` P4 完成，P5 改為實機驗證清單。沒有接硬體實測。
* 細節：`docs/EDGE_SENSORS.md` 10.19。

### 2.45 Edge 自動偵測 P3：插拔偵測、轉接器清單與使用權（2026-12-15）

* 使用者決定：(1b) 有序號綁序號；(2a) 除錯中被拔除→卡片「已拔除」、下一筆交易照 10.6.1；(3a) 插回不自動接回；(4a) 已確認 AutoDetectDevice 0.3.1 含 CH341 列舉修正（`bff92f4` 是 `7e13e0c` 的祖先）。
* `services/adapters/`：`adm/adm_hotplug`（函式庫的 `HotplugWatcher`）、`adapter_watch`（清單、`arrived`／`removed`／`changed`、狀態可用／使用中／使用中被拔除）、`lease_book`（連線附 lease：`debug`／`test`／`scan`）。`live_relay` 連線池改以轉接器 id（序號或 index）為鍵並附 lease；`LiveRelay::adapterRemoved()`；`Debugger::livePick`／`setLivePick`／`setAdapterWatch`／`liveUnplugged`。
* 畫面：狀態列「USB-I2C：n」（按一下重新列出）；硬體設計器第 2 欄「轉接器（本機）」選單、第 5 欄「狀態」、速度依類型；ISA Top 卡片紅色「（已拔除）」；輸出面板 `[adapters]`／`[live]` 訊息。設定 `live.hotplug`、本機設定 `live.serial.*`。
* Linux 版需要 .ko 驅動的 USB-I2C 模組：延後到廠商提供官方驅動並整合後的新版（使用者決定 2026-12-15）。
* 細節：`docs/EDGE_SENSORS.md` 10.18。

### 2.44 Edge 自動偵測 P2：經 AutoDetectDevice 的 7 種轉接器（2026-12-14）

* 使用者決定：方法 1（AutoDetectDevice 0.3.1 發佈包原樣使用、不修改）；只設指標的寫入回報不支援；CH341 預設走函式庫、設定可切回 SDK；廠商 DLL 隨 dist 發佈。函式庫是私有、專有授權，本 repo 公開，所以**不放進 repo**（`.gitignore` 排除 `third_party/AutoDetectDevice-*/`），以 `ACIDE_ADM_ROOT` 指向本機發佈包（`third_party/README.md`）。
* 新增連線類型 `ch347`、`ftdi`、`ft4222`、`cp2112`、`mcp2221`、`ft260`（核心 `hwConnectionTypes()`；未知類型的錯誤訊息改為列出全部類型）。硬體設計器的類型選單、[測試連線]、[掃描] 與除錯時的即時轉送都可用。
* `AssemblyCoreIDE/cmake/AutoDetectDevice.cmake`：Windows／64-bit MSVC／非 Debug 且每個檔案與 `MANIFEST.txt` 的 SHA256 相符才連結；建置後複製 10 個廠商 DLL。`services/adapters/`：`xfer_plan`（交易對應）、`adm/adm_link`（防腐層：7→8 bit 位址、`AckError` 再問 `isConnected` 分 NACK／斷線、catch-all）、`adm/adm_provider`（7 種 provider，共用一個 `DeviceManager`）。
* 設定 `live.ch341_driver`（`library`／`sdk`）；IDE 啟動時 `SetDllDirectoryW(L"")`；`tools/check_dist.py` 要求 9 個廠商 DLL 都在。
* 細節與送不出去的交易：`docs/EDGE_SENSORS.md` 10.17。CH341 以外的轉接器沒有實機驗證。

### 2.43 Edge 自動偵測 P1：轉接器層（2026-12-14）

* 目標（`AssemblyCoreIDE/docs/IDE_PLAN.md`「Edge 自動偵測」）：插上 USB-I2C 轉接器就自動產生真實 I2C Edge 裝置。P1 只做架構，行為不變。
* `AssemblyCoreIDE/services/adapters/`：連線介面 `I2cLink` 移到 `i2c_link.h`；一種轉接器的埠 `IAdapterProvider` 與 `NullProvider`；插拔偵測的埠 `IHotplugSource`（與 provider 分開）與 `NullHotplug`、`ManualHotplug`；登錄表 `LinkRegistry`（連線類型 → provider）；CH341 驅動原封不動移到 `Ch341SdkProvider`。`LiveRelay`、匯流排掃描、測試讀取改經登錄表取得連線，不再寫死 `ch341`。
* 核心新增連線類型表 `hwConnectionTypes()`／`findHwConnectionType()`（名稱、顯示名、速度、能否看到 NACK、index 上限）；`.achw` 檢查與硬體設計器的類型選單、index 範圍、NACK 說明改查表。檢查訊息一字未改。
* 依賴規則（`ARCHITECTURE.md`）：只有 provider 的實作檔可以 include 廠商 SDK 或偵測函式庫；AutoDetectDevice 函式庫若採用，只用其發佈包、不修改。
* 測試：services 新增轉接器層測試（登錄表與核心類型表一致、未知類型、provider 的替換與移除、`AdapterId`、測試讀取經由登錄表、插拔埠、檢查訊息不變）。
* 同一分支一併處理（使用者 2026-12-14 指示）：
  - 換行：Windows 的 git（`core.autocrlf=true`）checkout 時把 `guide/` 的檔案轉成 CRLF，手冊重播與指令比對測試因此失敗（`acide_guide_a` 甚至當掉）。`.gitattributes` 加上 `guide/** -text`、`Guide_Manual.md -text`，照 repo 內容（LF）取出。
  - 手冊 PDF 字太小：`md2pdf` 新增 `--code-size`（程式碼框的字級，預設仍是內文的 0.92 倍）；`guide/build_manual.py` 改用 `--font-size 16 --code-size 13` 產生 `Guide_Manual.pdf`（md2pdf 的字級印出來約為設定值的 2/3：內文約 10.7 pt、程式碼約 8.7 pt；原本 10／9.2，約 6.7／6.1 pt），共 191 頁。

### 2.42 操作手冊 Guide_Manual（2026-12-14）

* `Guide_Manual.md`／`Guide_Manual.pdf`（repo 根目錄）：繁體中文的 step by step 操作手冊，第 0～11 章與附錄：安裝、畫面導覽、第一個專案（手敲代碼）、完整專案從無到有（Peri 讀 I2C 溫度感測器 → Main 換算 → CSR，含硬體設計器、虛擬 TMP102、雙核除錯、EEPROM 燒錄檔）、積木拼接、虛擬 I2C Edge 裝置（建立方法、檔案格式、數值產生器、錯誤注入）、真實 I2C（CH341、錄製與重播；實機步驟標【未實機驗證】）、模擬器分頁與 ISA Top（所有參數）、進階功能、範例導覽、命令列工具、疑難排解、名詞解釋。
* 來源在 `guide/chapters/*.md`，由 `guide/build_manual.py` 產生手冊與 PDF（`--pdf <md2pdf>`）；不要直接改 `Guide_Manual.md`。手冊用到的範例在 `guide/example*/`，截圖在 `guide/figures/`（由重播測試產生）。
* 「照著做就會得到一樣的結果」由自動測試保證：`acide_guide_a`（第 0～3 章）、`acide_guide_b`（第 4、5、7、8 章）照手冊順序 offscreen 操作真正的 IDE 並逐步比對畫面、數值與檔案（`ACIDE_GUIDE_FIGURES=<資料夾>` 時同時寫出截圖）；`manual_commands`（`guide/check_guide.py`）重跑手冊裡所有指令範例並比對輸出；`manual_example`（`guide/check_example.py`）建置第 3 章專案、跑情境腳本並確認手冊裡的檔案與 `guide/example` 相同；`manual_sync` 確認手冊是各章產生的最新版。另請一個未參與撰寫的 agent 只看手冊照做一遍，依其意見修正。
* 同時修正：情境腳本停止原因名稱表太短（`scenario.cpp` 讀到陣列外，`replay_mismatch` 等 4 種印成亂碼；新增 `scenarioStopName()` 與測試）；`asmc` 等工具自動建立輸出資料夾，寫入失敗時印出檔名與原因、不再印出沒寫成的「->」；腳本的 `--bin-dir` 接受相對路徑；沒開專案時切換語言，重建的視窗也顯示歡迎頁；翻譯統一為「除錯」並補上「模擬器速度」「程式儲存」兩個參數群組；`md2pdf` 支援程式碼換行與底色、頁首頁尾與頁碼、PDF 書籤與可點的目錄、每章新頁、圖說、長表格重複表頭（`--chapter-pages`、`--no-header`、`--no-outline`）；環境變數 `ACIDE_HOME` 指定安裝根目錄（IDE 先在那裡找 `sample/`、`docs/`、`lib/sensors`，給 repo 以外的建置資料夾與測試用）；RPM 與發佈資料夾附上 `guide/`、手冊與 `lib/sensors`；`docs/BLOCKS_EDITOR.md`、`sample/22` README 與程式不一致處。
* 未驗證：手冊的 CH341 實機步驟、Rocky 8.10 真實桌面、沒裝 VC++ 執行階段的 Windows。

### 2.41 Rocky Linux 8 套件（RPM，2026-12-14）

* `packaging/rocky8/`：在 WSL 的 `Rocky8Build`（Rocky 8.10、gcc-toolset-12）從原始碼編譯，產生單一 RPM `dist/rocky8/assemblycore-ide-<版本>.el8.x86_64.rpm`（約 21 MB），內含 IDE、5 個命令列工具、範例、文件，以及 Qt 6.5.3 執行環境（官方 linux 版，最高只需 glibc 2.28）、`libxcb-cursor`（EPEL 8，驗過簽章）與 xcb-util 函式庫。目標是 OSD 工具那台 Rocky 8.10（離線、使用者沒有管理權限，由同事安裝）。說明在 `packaging/rocky8/README.md`。
* 驗證（Rocky8Build）：打包時 11 組測試通過；離線安裝成功；所有程式與外掛的相依函式庫都找得到；IDE offscreen 啟動正常；xcb 外掛能載入；解除安裝乾淨；用 RPM 內的工具跑範例檢查 0 個失敗。未在真正的 Rocky 桌面上開過視窗。
* 修正 services 測試的時序問題：`runToPc` 那一段先呼叫再清除收到的更新，最佳化建置下模擬器在清除前就停了，停止通知被清掉而逾時；改成先清除再呼叫。

### 2.40 設定對話框（A7，v31 U8，2026-12-11）

* 「工具 > 設定…」（Ctrl+,）：一個對話框集中所有使用者設定，分四頁：
  - 一般：語言、色彩主題、啟動時顯示歡迎頁、輸入後多久重新建置、復原草稿的儲存間隔。
  - 編輯器與積木：畫布縮放、動畫、執行時顯示數值／閃動／熱度。
  - 模擬與除錯：預設取指方式、「執行 N 個週期」預設值、即時執行時序、時間軸、自動除錯與它的週期數。
  - 目前專案（寫入 `.acproj`，沒開專案時停用）：Call model、資料流檢查、警告視為錯誤、隱藏的警告、輸出資料夾。
* 每個選項下方有說明與預設值；每頁有「還原預設值」；確定／取消／套用，取消不寫入任何東西；數值超出範圍時顯示錯誤、不寫入。
* 危險值以紅字說明並在套用時再確認：資料流檢查 off、復原草稿間隔 0。「建置 > 資料流檢查 > off」選單也會先確認。
* 色彩主題只套用到之後新開的分頁（對話框有註明），不做即時切換。語言由對話框關閉後才切換（切換語言會重建主視窗）。
* 所有設定的類型、預設值、範圍與說明集中在 `services/settings_catalog.*`，程式各處改由它取預設值（預設值只有一份）。整數設定超出範圍時改為夾在範圍內；不是整數的值、不認得的選項改用預設值。新增 `Settings::remove`。
* 設定一覽：`AssemblyCoreIDE/docs/SETTINGS.md`。設定表的英文說明以 `QT_TRANSLATE_NOOP` 標記，lupdate 與翻譯檢查也讀 `services/settings_catalog.cpp`。
* 測試：services 新增 22 項；UI 新增 11 項（對話框 10、主視窗選單與資料流確認 1）。新增 77 段繁中翻譯。
* 本次以 2 個 agent 平行實作（設定表與服務層、對話框），整合、說明文字校正與翻譯由主流程完成。

### 2.39 新專案精靈、歡迎頁、內建說明（A5，2026-12-11）

* 「檔案 > 新增專案…」改為三頁精靈：
  - 起點：3 個範本（最小程式、Peri 讀取＋Main 使用、硬體事件），或複製一個範例專案（清單附說明，取自各範例 README；07 的 4 個專案分開列出）。
  - 名稱與位置：預設位置是最近一個專案所在資料夾的上一層；沒有最近專案時留空、請使用者選，不會預設到系統磁碟。
  - 摘要：列出會寫入的所有檔案；按「建立」才寫入，完成後自動開啟專案。目標資料夾已存在且不是空的就拒絕，錯誤顯示在頁面上。
* 3 個範本都能組譯且零警告。從範例建立時複製整個範例資料夾，不含建置輸出（`out*`）、`.bak` 與 `.acide`；範例的 `include_dir = ../common` 會把 `sample/common` 一起複製進新專案並改成 `include_dir = common`，副本在任何位置都能獨立建置（測試：範例 01 複製到暫存資料夾後實際組譯成功）。原範例不會被修改。
* 歡迎頁（分頁）：新增／開啟專案、最近的專案、範例專案（按兩下＝從範例建立）、文件連結、「啟動時顯示這一頁」。啟動時沒有開專案就顯示，關閉專案後、以及沒有開專案時切換介面語言（重建視窗）後也會顯示（設定 `welcome.show`；重建後顯示是 2026-12-14 的修正，`AppShell::setLanguage`，UI 測試 `theRebuiltWindowShowsTheWelcomePageWithoutAProject`）。
* 「說明」選單：歡迎頁、指令速查（F1；由組譯器的語言表產生，滑鼠提示與編輯器的懸停說明相同）、快捷鍵表（由選單實際的快捷鍵產生）、規格 v24／v31 差異、從 v24 升級、文件資料夾。
* IDE 從執行檔旁邊（dist）或原始碼目錄（開發時）找 `sample/` 與 `docs/`。
* 修正：關閉專案或分頁時，原本假設每個分頁都是編輯器，非文件分頁（歡迎頁）會造成當機；從歡迎頁開專案時延後刪除歡迎頁，避免在它自己的按鈕處理中被刪除。
* 程式：`services/new_project.*`（不含 Qt）、`IFileSystem::isDir`、`ui/new_project_wizard.*`、`ui/welcome_page.*`、`ui/help_windows.*`、`ui/resource_dirs.*`。`newProgramText()` 改由 `templateProgramText("peri_main")` 提供，只有一份。
* 測試：services 新增 49 項；UI 新增 9 項（精靈 4、歡迎頁與說明 4、主視窗整合 1）。新增 84 段繁中翻譯。
* Windows UI 測試（2026-11-18 後第一次重跑）：offscreen 下缺字型造成 5 項失敗（積木畫布間距、零件黑洞顏色、1000 積木編輯速度、架構圖拖曳捲動、時序圖顏色），並非程式錯誤；測試程式改為自動使用系統字型後 168 項全部通過。`uitest.bat` 改為 offscreen（原本會在桌面開出視窗）。
* 同時處理：D1 文件同步（V31_MIGRATION U2、U9）；D2 修正偶發逾時的除錯器 UI 測試 `theFrontendGoesThroughItsStatesOneCycleAtATime`（按鈕要等畫面刷新後才可用，測試先等按鈕可用再按；修正後連跑 6 次皆通過）。
* 本次以 3 個 agent 平行實作（服務層、精靈、歡迎頁＋說明），整合與修正由主流程完成。

### 2.38 從規格 v24 升級（A9，2026-12-11）

* 把用 v24 寫的 `.asm` 轉成 v31：MOV 寫進 csrbuf 的資料搬到 scratchpad、`WRITE_BUF` 改為 `WRITE_SP`、相關讀取跟著改；讀回再寫出的情況自動加一行複製。
* **盡量自動轉換，需要人確認的地方加標註**：`[V31-AUTO]` 機械轉換、`[V31-CHECK]` 工具做了選擇需確認、`[V31-TODO]` 未轉換需手改。每個標註附規則編號（U01～U06）與「v24 was:」原行；檔案開頭有說明與搬移對照表；新加的指令行尾註明。
* 使用方式：`asmc --upgrade-v24 <資料夾> <.acproj 或 .asm>`；IDE「工具 > 從 v24 升級…」。寫到另一個資料夾，原專案不動；轉完自動組譯，產生 `V24_UPGRADE_REPORT.txt`。
* 規則與依據（[推導]／[設計]）在 `docs/V24_UPGRADE.md`，並註明：規則是依目前規格的判斷，規格更明確（例如 scratchpad 固定配置）時可以定義得更好（第 6 節）。
* 程式：`core/src/upgrade.cpp`（`asmcore::upgradeV24`）、`cli/main.cpp`、`AssemblyCoreIDE/services/v24_upgrade.*`、`MainWindow::upgradeFromV24`（新增「工具」選單）。
* 測試：組譯器 `t_upgrade`（18 項，位置相同時與手寫 v31 版映像逐位元組相同）、模擬器 `t_upgraded_runs`（5 項，轉換後實際執行 CSR 值正確）、services 9 項、UI `upgradesAProjectFromSpecV24`。
* 尚未確認：repo 從第一版就是 v31，找不到真正的 v24 程式；測試輸入是依規格手寫的 v24 寫法。**拿到真實的 v24 程式後應再驗證。**

### 2.37 當機復原（2026-12-11）

* 有未存檔修改的檔案，每 30 秒把內容存成草稿，放在 `<專案資料夾>/.acide/drafts/`。
  - 間隔由設定檔 `recovery.draftSeconds` 決定，0 = 關閉。
  - 草稿不放在使用者設定資料夾（Windows 上在 C:），而是跟著專案。
  - 建立新專案時就建好 `.acide/drafts/`；既有專案（例如範例）只在第一次要存草稿時才建，只開啟不會多出資料夾。
  - 只存專案資料夾內的檔案；積木產生的原始碼不存（由積木重新產生）。硬體設計器、積木編輯器的內容先寫回工作區再存。
  - 內容沒變的草稿不重寫。
* 草稿什麼時候刪：檔案存檔；正常關閉專案或 IDE（不論選存檔或不存）。所以開專案時還有草稿，就代表上次沒有正常關閉。
* 開專案時發現草稿，跳出「復原未存檔的修改」：列出檔案、草稿時間、說明。
  - 勾選的檔案取回草稿內容，放進編輯器、標為未存檔，硬碟上的檔案不動，檢查後再存。
  - 存草稿之後硬碟上的檔案又被修改過的，會註明並預設不勾，避免蓋掉較新的內容。
  - 沒勾的草稿刪除；「全部捨棄」會再確認一次。直接關掉對話框等於「復原勾選的檔案」，不會遺失內容。
  - 草稿內容與目前檔案相同的（存檔後才當機）不列出，直接刪除。
* repo 的 `.gitignore` 加上 `.acide/`。
* 不做：undo 記錄、游標位置、除錯中的模擬狀態。
* 程式：`AssemblyCoreIDE/services/drafts.*`（不含 Qt）、`IFileSystem::makeDir/remove`、`MainWindow::saveDraftsNow/offerDrafts`。
* 測試：services 新增 25 項（草稿格式、存、不重寫、略過、找回、偵測檔案已改、復原、刪除、檔案系統建目錄與刪檔）；UI 測試 `draftsBringBackUnsavedWorkAfterACrash`（新專案建資料夾、存檔刪草稿、正常關閉清空、當機後復原與拒絕、和還原上次開啟的分頁一起運作）。新增 12 段繁中翻譯。
* 尚未確認：真正讓 IDE 當掉（強制結束）後重開的流程只在測試中模擬。

## 3. 後續計畫與未完成項目

### 3.1 等硬體答覆（阻塞模擬結果的可信度）

依影響大小排列，問題表在第 7 節：

1. **編碼假設**（7.4）——**可以直接用 `conformance/` 套件在 RTL 模擬上驗證，不必等人回答**（2.18）：ALU 子運算碼的數值、移位方向位元（D6，兩份規格說法不一致）、描述子位元組序、DeviceMap 位元排列、ALU_STATUS 旗標位置。這是唯一會讓燒錄映像本身出錯的一類。
2. **硬體錯誤偵測表**（2.9）：55 列，共享頁面至 2026-11-20 為止 0 筆答覆。**其中 48 列現在有可以實際執行的映像**（`conformance/FAULTS.md`，2.18），不必只憑設計回答。答覆後調整模擬器的 fault 時機（B5／R4 分支目標、B6 指令中間的目標）。
3. **S7 的硬體規則**（7.2 的 B3–B9）。
4. **Frontend 與計時器的 RTL 數值**（7.5）。
5. **範例 14 的提交視窗**（7.6）：400 kHz 共用匯流排下無法保證落在消隱視窗內，等硬體方向。
6. **取指方式與規格不一致**（`docs/SIM_VS_SPEC.md` 1.2、Q5a）——**可以用 `conformance/t01_alu` 在硬體上量一道 ALU 的時間直接看出來**（幾個週期＝SRAM，幾千個週期＝EEPROM）：模擬器預設每道指令讀 EEPROM，規格寫的是開機載入 SRAM。這一項的答案會推翻或確認第 4、5 項與所有含取指時間的 WCET，**建議最先問**。

### 3.2 S8：校準套件與 FPGA 擷取比對 —— 需要使用者回答（7.1）

目標：把 FPGA 量到的資料匯入，和模擬的時間軸疊起來比，找出該調哪個參數、填多少。尚未開始。

### 3.3 尚未實作的功能

| 範圍 | 項目 |
|---|---|
| 模擬器 | SPI；FIFO 結果槽（非 I2C 的 `bus_type` 目前直接 fault）；Listing 的實測週期欄；SRAM 面板標示已讀／未讀；Frontend 的 `CMD_EXEC` 細分 |
| v31 遷移 | 易用性 U11、U12（見 `docs/V31_MIGRATION.md`；v24 升級與設定對話框已在 2026-12-11 完成，2.38、2.40） |
| IDE | P2 分析視圖的呼叫模型比較（表用量與 WCET 已由建置摘要提供，2.35）；情境腳本介面與剖析；格式化；事件中斷點；環境檔表單編輯；折疊與書籤（專案樹的右鍵選單、歡迎頁與新專案精靈已在 2026-12-11 完成，2.36、2.39） |
| WCET | 不含等另一個 sequencer 的時間（共用匯流排、仲裁器）；不跟隨環境檔的 `[latency]`／`[params]`；`asmc` 不加選項時只計執行週期（見 2.14） |
| 積木 | B4 的多段常數（64-bit／double）、程序（procedure）圖形介面 |
| 反組譯器 | 把 softret 序列還原成 `CALL`／`RET` |
| 語言 | 組譯器診斷、模擬器停止原因、範本註解仍是英文 |
| 波形（2026-12-10 記錄，未排程） | 擴充 VCD 訊號（I2C 交易、暫存器、CSR、資料槽）、由交易推算 SCL/SDA、IDE 內建波形面板、ALU／管線訊號（`docs/SIM_VISUAL_DESIGN.md`「波形檢視」WV-1～WV-4） |
| 裝置資料來源 | COM port 列舉與交握（W-9c／W-9d）；CH347；CH341 實機測試（範例 22，含掃描）；從 CSV 讀資料（錄製與重播 W-9a／W-9f、掃描與指定 W-9e 已在 2026-12-10 完成，2.32、2.33） |
| 發佈 | Windows 沒有安裝程式（解壓即用）；macOS 未驗證（VC++ 執行階段已在 2026-12-11 附上，2.34；Rocky Linux 8 的 RPM 已在 2026-12-14 完成，2.41） |

### 3.4 尚未在實機上確認的介面改動

以下都有自動測試，但沒有人實際開 IDE 用滑鼠試過；數值是初估：

* Edge 自動偵測（2.43～2.47）：沒有接任何 USB-I2C 轉接器實測；照 `docs/EDGE_HW_VERIFICATION.md` 做 V-1～V-11，結果填 `docs/EDGE_HW_RECORD.md`。
* 設定對話框（2.40）：版面與說明文字是否好懂、深色主題下紅字警示是否清楚、改語言後主視窗重建是否正常。
* 新專案精靈與歡迎頁（2.39）：精靈三頁的版面與文字、在 dist 中能否找到範例和文件、從範例建立後直接建置、歡迎頁在深色主題下是否清楚、按 F1 開指令速查。
* v24 升級（2.38）：用真實的 v24 程式轉換一次，逐一檢查 CHECK 標註是否合理；IDE「工具 > 從 v24 升級…」的對話框與結果視窗。
* 當機復原（2.37）：編輯後在工作管理員強制結束 IDE，重開專案確認出現復原對話框、內容正確。
* 專案樹（2.36）：右鍵選單、用滑鼠拖曳原始碼排序、改名後分頁是否正確換成新檔名。
* 建置摘要面板（2.35）：面板位置、顏色在深色主題下是否清楚、滑鼠提示的說明是否好懂。
* Rocky Linux 8 RPM（2.41）：在真正的 Rocky 8.10 桌面上安裝後開啟 IDE（視窗、中文字型、輸入法）、從應用程式選單啟動。
* 發佈資料夾（2.34）：在沒裝 Visual Studio、也沒裝 VC++ 可轉散發套件的電腦上解壓後，IDE 與命令列工具能不能直接開啟。

* 接點磁吸的距離與彈簧常數、被拒絕時的落點。
* 右鍵拖曳平移（Windows 實際滑鼠行為）。
* 單片工具箱、放大的樣本、66% 的畫布。
* 架構圖方塊的位置（依使用者對圖的描述排的）與閃爍節奏（範例 17 的 `sim.speed = 40`）。
* Windows 上的 UI 測試是 offscreen 執行（不開視窗）；在真實視窗中的手動操作仍以 Linux 截圖與使用者回報為主。
* ISA Top 編輯版面（2.31）：拖曳的手感、格線和預覽框的顏色、繞線結果是否好看、匯出入的檔案對話框。
* 錄製與重播（2.32）：硬體設計器的重播欄位與選檔對話框、紫色卡片；接 CH341 時的錄製檔內容與倒轉行為。
* 掃描匯流排（2.33）：接 CH341 實際掃描的結果是否準確、掃描時間、結果表的操作。

### 3.5 使用者指定順序、留到後面的三件事

1. **討論 Main／Peri 切換與狀態交換**：先討論、決定，再實作；在使用者同意之前不要動手。
2. **一次性修復「其他下拉選單」的問題**：屆時先問清楚是哪個欄位仍有異常（已修過的：封閉選項改用選單、下拉清單等滑鼠放開才關閉、選完即結束編輯）。
3. ~~最後：`timer.shared` 實驗~~ **取消**（2026-11-20）：使用者已把計時器定義為兩顆獨立的（`docs/TIMERS.md`），不需要共用計時器的實驗。只有在硬體驗證（`conformance/b01_timers`）顯示只有一顆時才重新開啟。

---

## 4. 工作約定（持續有效）

* **回覆一律用繁體中文。**
* **每一次實作都要搭配一次文件更新**（使用者要求，2026-11-20；起因是多份文件落後程式碼二到四週）。程式與受影響的文件在同一個提交裡更新，提交訊息的「修改項目」寫明更新了哪些文件；確實不需要更新時也要寫明。至少檢查：本文（狀態表、第 2、3、7 節、測試數量）、`AssemblyCoreIDE/docs/IDE_PLAN.md`、`docs/V31_MIGRATION.md` 的勾選、`docs/EXTENDING.md`（檔案、鍵、擴充點有搬動時）、`docs/DEBUG_INFO.md` 與 `docs/LANG_SERVICE.md`（介面有變時）、`README.md` 的現況摘要、`sample/README.md`（新增範例時）、`ui/param_texts.cpp` 與其翻譯（新增或改寫硬體參數時：UI 測試會檢查每個參數都有中文用途）、`docs/SIM_VS_SPEC.md`（模擬器的行為、預設值或 fault 有任何改變時）、該功能自己的說明文件。
* 每完成一個階段，更新 `D:\swork\AssemblyCore\dist\msvc2026`；若 `AssemblyCoreIDE.exe` 被占用（IDE 開著），不要強制結束，請使用者關閉。
* **相容是硬性要求**：舊檔案與舊 IDE 必須能照常運作；新的模擬行為預設關閉。
* 大階段開始前先列出工作項目請使用者確認；錯誤訊息要能讓人知道怎麼修。
* 下載或安裝任何東西前先說明理由並詢問；不要把新東西放 C 槽；注意 D 槽剩餘空間（用 Windows 端的數字）。
* GUI 程序只能用 PID 結束，禁止 `pkill -f`；不要從 WSL 開真實視窗做冒煙測試（用 offscreen／QTest）；會跳對話框的測試要用 `MainWindow::setQuiet(true)`。
* 大量或正規表達式修改前先備份；優先用精確字串替換並加斷言，替換後必須重新檢查。
* Windows 建置必須 **0 個 `warning C`**。
* Git：每個提交訊息都要有日期（年月日）、修改人、作者、修改項目、剩餘問題（沒有就留空）、驗證，並以當時模型的 `Co-Authored-By` 行結尾；在工作分支提交並推送，功能穩定前不開 PR；合併過的分支不刪；不要把 GitHub token 寫進檔案或日誌；三份廠商規格（`docs/MicroISA_Spec_v31.pdf`、`docs/MicroISA_v31_assembly_compiler_handoff.md`、`docs/isa_seq_v1.6_r10_detailed_spec_v24_zhTW.docx`）已在 `.gitignore`，**不可公開**；不要擅自改使用者本機的修改（例如 `sample/common/defs.inc`）。

---

## 5. 常用指令

```bash
# Linux 建置與測試（WSL）
cd /mnt/d/swork/AssemblyCore/build && cmake .. && ulimit -v 6000000 && timeout 580 make -j2
ctest                                     # 19 項
./asmcore_sim_tests                       # 核心模擬器
./AssemblyCoreIDE/acide_services_tests    # IDE 服務層

# UI 測試（offscreen）
QT_QPA_PLATFORM=offscreen LD_LIBRARY_PATH=$HOME/Qt/6.5.3/gcc_64/lib:$HOME/sysroot/usr/lib/x86_64-linux-gnu \
  ACIDE_TEST_OUT=/tmp ./AssemblyCoreIDE/ui/acide_ui_tests

# 模擬實驗（例）
./asmsim prog.asm --param latency.csr_access=6 --param csr.arbiter_policy=main_first --cycles 4000 --events ev.csv --dump

# Markdown → PDF
./AssemblyCoreIDE/md2pdf docs/FOO.md docs/FOO.pdf --title "標題"

# 重新產生參數文件
./gen_sim_params_doc > ../docs/SIM_PARAMS.md
```

Windows 建置在 `/mnt/d/WSL/acbuild_msvc`（`build.bat`、`uitest.bat`），警告檢查：`iconv -f cp950 -t utf-8 -c build.log | grep -c "warning C"`。

操作手冊：改 `guide/chapters/*.md` 後執行 `python3 guide/build_manual.py --pdf build/AssemblyCoreIDE/md2pdf`（offscreen）；截圖用 `ACIDE_GUIDE_FIGURES=guide/figures` 跑 `acide_guide_a`、`acide_guide_b`。

Rocky Linux 8 的 RPM：見 `packaging/rocky8/README.md`（在 `Rocky8Build` 執行 `packaging/rocky8/build_rpm.sh <Qt 資料夾> <xcb-util-cursor RPM>`）。

Windows 的 UI 測試：`cmd.exe /c 'D:\WSL\acbuild_msvc\uitest.bat' [測試名稱…]`，結果在 `D:\WSL\acbuild_msvc\uiout\*.txt`（測試程式是 GUI 程式，沒有主控台輸出）。
* 一律用 offscreen（`QT_QPA_PLATFORM=offscreen`），不會在桌面開出視窗。
* Windows 的 offscreen 平台自己找不到字型，文字會畫成方框，寬度與版面隨之改變（2026-12-11 因此有 5 項失敗）。測試程式在 Windows offscreen 且沒設 `QT_QPA_FONTDIR` 時，自動指到 `%WINDIR%\Fonts`。
* 在 bat 或 `cmd /c` 裡用 `set "X=值"`（加引號）。`set X=值 && 下一個指令` 會把 `&&` 前的空白留在值裡：平台名稱變成 `"offscreen "`，程式以 exit 9 結束、不寫任何結果。

---

## 6. 文件索引

| 文件 | 內容 |
|---|---|
| `docs/PROJECT_STATUS.md` | 本文：進度與後續計畫 |
| `docs/S7_SHARED_RESOURCES.md` / `.pdf` | S7 功能與建置邏輯 |
| `docs/SIM_VISUAL_DESIGN.md` | S3–S6 視覺化設計 |
| `docs/SIM_PARAMS.md` | 硬體參數目錄（自動產生） |
| `conformance/HW_TEAM_GUIDE.md` | **給硬體團隊的使用說明**：四層驗證怎麼跑、測試平台的需求（I2C 裝置、結果 CSR、板子的 CSR）、載入格式、建議順序、回報什麼、直接要問的五個問題 |
| `conformance/README.md`、`EXPECTED.md`、`TIMING.md`、`FAULTS.md` | 一致性套件的設計與自我檢查；第 1–2 層的預期值、第 3 層的預測值、第 4 層各映像的改動 |
| `docs/TIMERS.md` | **計時器規格**：Main 與 Peri 各有一顆獨立的計時器（定義 T-1～T-9）、模擬器如何實作、如何在硬體上驗證（`conformance/b01_timers` 的判定準則） |
| `docs/SIM_VS_SPEC.md` | **模擬器實作與規格對照**：待確認的問題（Timer 一組或兩組、PC、取指方式…）、模擬器現在逐項怎麼做（附規格章節、依據、程式位置）、全部參數預設值、如何確認與硬體一致 |
| `docs/SIM.md` | 模擬器 |
| `docs/AUTO_DEBUG.md` | 自動除錯 |
| `docs/BLOCKS_EDITOR.md`、`docs/BLOCKS.md` | 積木編輯器 |
| `docs/ASM_SYNTAX.md`、`docs/HARDWARE.md`、`docs/DEBUG_INFO.md`、`docs/DISASM.md` | 語法、硬體描述、除錯資訊、反組譯 |
| `AssemblyCoreIDE/docs/IDE_PLAN.md` | IDE 各階段計畫與狀態 |
| `AssemblyCoreIDE/docs/DEBUGGING.md`、`ARCHITECTURE.md` | 除錯；架構（分層、服務層與 UI 元件、擴充點；2026-11-20 更新） |
| `docs/EEPROM.md` | EEPROM 映像：建置、驗證、反組譯、從映像除錯 |
| `docs/EDGE_HW_VERIFICATION.md`、`docs/EDGE_HW_RECORD.md` | Edge 自動偵測的實機驗證步驟（V-1～V-11、`acide_hwcheck`、診斷報告）與紀錄表 |
| `docs/HW_FAULT_DETECTION.md` | 給硬體團隊的錯誤偵測對照表（由 `gen_hw_fault_table.py` 產生） |
| `docs/V31_MIGRATION.md`、`docs/SPEC_V24_VS_V31.md` | v31 遷移檢查清單、v24 與 v31 的差異 |
| `docs/EXTENDING.md`、`docs/LANG_SERVICE.md` | 規格變動時改哪裡、語言服務層 |
| `sample/README.md` | 範例專案（01–25） |

---

## 7. 待使用者／硬體團隊回答的問題

這次討論新增的問題（Timer 是一組還是兩組、PC、事件與 Timer 的關係等）連同模擬器目前的做法，整理在 `docs/SIM_VS_SPEC.md` 第 1 節。

回答之前，對應的工作只做到「機制可選」，預設值不採用猜測（使用者已明確指定的除外，見 2.6）。回答後請直接填在「答覆」欄，我再據此實作或調整預設。

### 7.1 S8：FPGA 量測資料的格式（阻塞 S8）

| # | 問題 | 選項／說明 | 答覆 |
|---|---|---|---|
| A1 | 量測來源是什麼？ | ILA、邏輯分析儀、CSR 週期計數器（可多選） | |
| A2 | 匯出格式？欄位長什麼樣？ | CSV（欄位：時間、信號名、值？）或 VCD；請給一小段範例檔 | |
| A3 | 量測時脈和 ISA 週期怎麼對應？ | 例：1 ISA 週期＝N 個取樣點；有沒有固定偏移 | |
| A4 | 要比對哪些信號？ | 例：兩個 decoder 的 pc、CSR 寫入、`PERI_RESULT_VALID`、計時器 done | |

影響：S8 的匯入器、時間軸疊圖、以及「差在哪一類就建議打開哪個 S7 參數」的判斷。

### 7.2 S7：硬體規則（決定預設值與模型形狀）

| # | 問題 | 目前模型的假設 | 答覆 |
|---|---|---|---|
| B1 | CSR Arbiter 在硬體上是否真的存在 Main／Peri 競爭？ | 是（可選，預設關） | 是（2026-11-05）：預設改為打開 |
| B2 | 裁決規則：先到先得、固定優先（誰優先）、還是輪流？ | 先到先得；同週期撞上才用 `csr.arbiter_policy` | 先到先得；同時抵達 Main 先、Peri 等（2026-11-05）→ 預設 `main_first` |
| B3 | 一次 `EXEC_CSR` 占用仲裁器多久？ | `max(1, 延遲 − 1)` 週期（只含存取段） | |
| B4 | 交接有沒有額外延遲？幾週期？ | 0（`csr.arbiter_penalty`） | |
| B5 | `EXEC_XFER` 的 I2C 路徑是否也要經過 Arbiter？ | 否 | |
| B6 | Data Xfer 的使用者還有哪些？ | 只有 Peri `EXEC_PUB` 和 Main 從結果槽的 `MOV` | |
| B7 | 結果槽的 `valid` 在複製完成前 Main 能否看到？複製要幾週期？ | 發佈當下立即可見（`slot.copy_extra`、`slot.valid_delay` 為 0） | |
| B8 | 條件旗標到 BR 之間有幾個週期延遲？ALU 旗標也有嗎？ | 0；不含 ALU 旗標（`flag.sample_delay_*`） | |
| B9 | Main 的觸發語意：Frame Timing WCET＋一個 Timer？ | 尚未定 | |

### 7.3 `timer.shared` 實驗的硬體問題 —— 已不適用

**2026-11-20：使用者定義 Main 與 Peri 各有一顆獨立的計時器**（`docs/TIMERS.md`，定義 T-1～T-9）。下面三個問題是「若只有一顆共用計時器」才需要回答的，現在不適用；`timer.shared` 實驗取消。硬體是否符合這個定義，以 `conformance/b01_timers` 驗證（方法與判定準則在 `docs/TIMERS.md` 第 3 節），尚未執行。

| # | 問題 | 說明 | 答覆 |
|---|---|---|---|
| C1 | 誰可以啟動這個共用計時器？ | 只有 Main？只有 Peri？兩邊都可以？ | |
| C2 | 完成時是否同時通知兩邊？ | 即 `MAIN_TIMER_DONE` 與 `IF_TIMER_DONE` 是否同一個 done 旗標 | |
| C3 | 兩邊同時啟動怎麼辦？ | 後者覆蓋、前者優先、或視為錯誤？ | |

實驗內容（待問題回答後才做）：新參數 `timer.shared`（預設關）、`main_timer.*` 對應到 `timer.*`、自動除錯新增「計時器被另一邊搶走」、ISA Top 共用計時器版本、用執行面板基準線比較「共用」與「各自一個」。

### 7.4 編碼假設（影響燒錄映像是否正確）

規格只列名稱或寬度、沒有給數值或排列；目前的值在 profile 中，`asmc --profile-gaps` 會列出未確認的群組。

| # | 問題 | 目前的假設 | 答覆 |
|---|---|---|---|
| D1 | ALU 子運算碼的數值（arith／cmp／logic） | 依規格列出名稱的順序：ADD=0、SUB=1、MUL=2、INC=3、DEC=4；EQ=0、NE=1、LT=2、GE=3；AND=0、OR=1、XOR=2、NOT=3。可由 profile 的 `alu_*` 鍵改，不必改程式 | |
| D2 | 多位元組描述子在映像中的位元組序 | 小端 | |
| D3 | DeviceMap 每筆的位元排列 | 1 位元組：bit 7＝bus_type、bits 6:0＝I2C 位址 | |
| D4 | ALU_STATUS 各旗標的位元位置 | bit0 cmp_true、1 zero、2 negative、3 carry_u、4 borrow_u、5 overflow_s、6 ov16 | |
| D5 | negative 旗標取哪一位 | 低 16 位元的符號位 | |
| D6 | 移位方向位元 `shift_dir`（SHIFT 描述子的 bit 4）：0 是 SHL 還是 SHR？ | SHL=0、SHR=1（依名稱列出的順序）。**寫死在 `core/src/isa.h`，沒有 profile 鍵**，數值不同時要改程式 | |

D6 單獨列出的原因：兩份規格的說法不一致（2026-11-20 查證）。

* 交接文件（`MicroISA_v31_assembly_compiler_handoff.md` 第 556 行）點名缺數值的只有 ARITH／CMP／LOGIC，並寫「SHIFT 欄位與規則已明確，可依定義 encode」。v31 遷移只把那三組做成 profile 鍵，依據就是這句。
* 規格 PDF（`MicroISA_Spec_v31.pdf` 6.3、6.7 節，第 28、31 頁）給了欄位位置 `[4]=shift_dir`，6.7 的表格以 `SHL`／`SHR` 配 `signed_mode` 0／1 說明語意；從 PDF 抽出的文字裡找不到「SHL 是 0 還是 1」的數值（表格轉文字可能有遺漏，請以原文件為準）。

處理方式：先問 RTL 負責人。答 SHL=0 → 不必改，只把「假設」改成「已確認」；答相反 → 改 `isa.h` 的 `ShiftDir` 一行；答「依目標而定」→ 才做成 profile 鍵。

### 7.5 Frontend、開機載入與計時器的 RTL 數值

| # | 問題 | 目前的規劃值 | 答覆 |
|---|---|---|---|
| E1 | SRAM 讀取延遲、兩個 Frontend 如何共用一個讀取埠 | `frontend.sram_latency = 1`、`frontend.sram_policy = shared`（先到先得，同時 Main 先） | |
| E2 | `CMD_HOLD`、`CMD_DEC`、`CMD_FIRE` 各幾個週期 | 0、1、1 | |
| E3 | 開機載入 ROM→SRAM 的方式與時間 | `boot.load = i2c` | |
| E4 | PC 何時前進；`CMD_EXEC` 是否要再細分 | 執行開始時前進；不細分 | |
| E5 | 計時器的預除器是否自由運轉、計數是 n 還是 n+1、相位 | `timer.prescaler`、`timer.count`、`timer.phase` 的預設值 | |

### 7.6 範例 14：提交能否保證落在消隱視窗內

**前提有疑問（2026-11-20）**：下面的結論建立在「每道指令都經 I2C 讀 EEPROM」上，這是使用者 2026-11-05 的說明，也是模擬器的預設。但規格 v31（第 8–10 頁）寫的是**開機一次把外部 ROM 載入 SRAM，執行時從 SRAM 取指**，全文沒有 EEPROM 與 I2C 取指。照規格的做法，取指只要幾個週期，這一節的問題不存在。兩者哪一個是實際硬體，見 `docs/SIM_VS_SPEC.md` 1.2 與 Q5／Q5a／Q5b。

量測結果（`10b5fda`）：計算已移到視窗之前，視窗內只剩一道 `WRITE_SP`。在 400 kHz 共用匯流排下，檢查之後的最壞情況是 17,634 週期（等 Peri 的 XFER 取指 10,334＋`WRITE_SP` 取指 7,294＋6），大於視窗的 14,362 週期，**無法保證**；1 MHz 時 WCET 7,063，可落在視窗內。

其中「`WRITE_SP` 取指＋執行」這一段（400 kHz 為 7,300、1 MHz 為 2,926）現在由建置直接算出：範例的程式裡有 `.wcet commit_write, commit, committed`（2026-11-20）。等 Peri 用完匯流排的 10,334 不在 WCET 內，仍要另外加。

| # | 問題 | 選項 | 答覆 |
|---|---|---|---|
| F1 | 硬體方向 | 匯流排提高到 1 MHz／解碼器用自己的匯流排／取指改走 SRAM（Frontend 模型）／其他 | |

