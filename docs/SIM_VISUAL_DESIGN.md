# 視覺化模擬器與 FPGA 校正 — 設計（草案，待確認）

> 狀態：**S1、S2、S4 已完成**（持續運行、模擬器分頁、積木上色、自動除錯也已完成）（S1 參數資料庫：目錄、`[params]`、命令列；S2 目標檔 `.simparams`、IDE 參數面板、執行狀態面板〔雙軌時間軸、基準疊圖、位移折線、差異表〕；清單與用法見 `docs/SIM_PARAMS.md`），S3、S5…尚未實作（S3 的軌跡記錄已有簡版：`sim_compare`）。依據使用者提供的 ISA Top 架構圖（`ISA_Top.png`）。
> 目標：①把 Main／Peri 兩個 sequencer 以「ISA Top 架構圖」即時視覺化；②所有影響時間與行為的硬體條件都是**可調參數**；
> ③上 FPGA 後，用實測值回饋校正這些參數，讓模擬器與 FPGA 的行為相近、可互相比對。

## 1. 架構圖與模擬器的對應

| 模擬器的概念 | 圖上的元件 | 說明 |
|---|---|---|
| **Main** sequencer | **ISA Main Code**（組合語言／描述子表／常數池）＋ **Main-instruction Decoder** | 執行 MOV、ALU、EXEC_CSR、BR；是唯一能用 ALU、scratchpad 的一側 |
| **Peri** sequencer | **ISA Peri Code**（組合語言／描述子表）＋ **Peri-instruction Decoder** | 執行 EXEC_XFER、EXEC_PUB、EXEC_CSR、BR；沒有 MOV、ALU、scratchpad |
| Main 的「觸發」 | **Frame Timing WCET** ＋ **一個 Timer** → Main 的 Status Flag | 決定 Main 何時能放行：`PGL／AE／LINE_COMMIT_ELIGIBLE`、`FRAME_END_EVT`、`MAIN_TIMER_DONE`、`VBLANK_OPEN`… |
| Peri 的「觸發」 | **一個 Timer**（由 EXEC_CSR 設定與觸發）→ Peri 的 Status Flag | `TIMER_DONE`、Poll（輪詢 I2C 裝置狀態）、`peri.done`／`peri.error` |
| Peri → Main 的資料 | rx_buf →（EXEC_PUB 複製）→ **result_slot** →「to Main」 | `PERI_RESULT_VALID／OVERRUN`；Main 用 MOV 取走 |
| 共用資源 | **Main/Peri CSR Arbiter**、**Data Xfer**、**CSR**、**i2ch**、**i2cm_top** | 兩個 decoder 共用的路徑；目前模擬器**沒有**建模搶資源（見 §4） |

**「觸發」的語意**（依規格與現有模擬器）：兩個 sequencer 平時連續執行（polling 型），由 Timer 與 Frame Timing 產生的**條件旗標**決定分支與動作能否放行；
Timer 是**硬體計時 ＋ BR polling**，由 EXEC_CSR 啟動（`timer_start[:週期]`），不是自行啟動。模擬器已照此運作；本設計要補的是**把這些時間條件做成可調、可觀察、可校正**。

## 2. 現有的可調參數（已存在，要整理成統一介面）

| 群組 | 現在的來源 | 內容 |
|---|---|---|
| 指令延遲 | `Latency`（profile 或環境檔 `[latency]`） | `brCond`、`cascade`、`alu`、`mul`、`movSetup`、`movByte`、`slotConsumeSetup`、`csrAccess`、`csrByte`、`csrDone`、`pubSetup`、`pubByte`、`eventDispatch`、`eret`、`xferIssue` |
| 時脈 | `Latency.cpuHz`、`i2cHz`、環境檔 `[bus i2c]` | ISA 時脈 27 MHz；I2C 400 kHz（67.5 ISA 週期／SCL） |
| 影像時序 | 環境檔 `[timing]` | `frame_cycles`、`vblank_start`／`vblank_len`、`line_cycles`、`hblank_start`／`hblank_len`；`wcet_pgl／ae／line` 訊號 |
| 計時器 | CSR action `timer_start:週期`、`main_timer_start:週期` | 週期由程式啟動時給定 |
| 排程 | 環境檔 `[sim]` | `tie_order`、`unmapped_csr`、`fault_stops` |
| 裝置 | `[device]`、`[csr]`、`[signal]`、`[condition]`、`[inject]` | I2C 裝置腳本、CSR 行為、自訂條件、事件注入 |
| 程式記憶體與表深度 | `Profile` | 描述子表深度、SRAM 配置、PC 寬度、事件數、`csrBufValid`… |
| **可信度分組** | `Profile.confirmed`、`profileGaps()` | 「`confirmed = alu, placement`」＝這些群組已對硬體確認，其餘是**規劃值**並會被列為缺口 |

## 3. 需要新增的參數（為了貼近 FPGA）

下表是我認為「真的會讓模擬與 FPGA 時間不同」的硬體條件。**每一項都做成參數，預設值＝目前行為（不改現有結果）**；實測後再覆寫。
「量法」是在 FPGA 上怎麼測它（見 §6 的校正套件）。

| # | 參數（草案名） | 單位 | 預設 | 意義 | FPGA 上的量法 |
|---|---|---|---|---|---|
| 1 | `main.fetch_cycles`、`peri.fetch_cycles` | ISA 週期 | 0 | 兩個 decoder 取描述子／解碼額外花的週期（SRAM 時脈是 ISA 的 2 倍，取 32 位元字） | 連續 N 條 NOP 型指令的總週期 ÷ N |
| 2 | `csr.arbiter_policy` | 列舉 | `main_first`（先到先得，同週期 Main 先；2026-11-05 硬體確認） | CSR Arbiter 的裁決：`main_first`／`peri_first`／`round_robin`／`none` | 兩邊同時 EXEC_CSR 的先後 |
| 3 | `csr.arbiter_penalty` | ISA 週期 | 0 | 被擋的一方多等的週期 | 同上，量等待差 |
| 4 | `csr.access_latency_main`、`_peri` | ISA 週期 | = `csrAccess` | 兩側各自的 CSR 讀寫延遲（可能不同） | 單獨連續 EXEC_CSR |
| 5 | `datapath.contention` | 開關＋週期 | 關 | Data Xfer 被 MOV 與 result_slot 讀取／EXEC_PUB 共用時是否互相等待 | Main 讀 slot 同時 Peri PUB |
| 6 | `slot.copy_cycles`、`slot.valid_delay` | ISA 週期 | = `pubSetup/pubByte` | EXEC_PUB 複製 rx_buf→result_slot 與 `valid` 變 1 的延遲 | 看 Main 何時見到 `PERI_RESULT_VALID` |
| 7 | `flag.sample_delay_main`、`_peri` | ISA 週期 | 0 | 條件來源變化到 BR 看得到之間的延遲（Status Flag 取樣） | 條件翻轉後第幾個週期的 BR 才生效 |
| 8 | `timer.main.clock_div`、`timer.peri.clock_div` | 除數 | 1 | Timer 的計數時脈相對 ISA 時脈 | 設週期 N，量 done 的時間 |
| 9 | `timer.start_latency`、`timer.done_latency` | ISA 週期 | 0 | 寫啟動位元到計時開始、計滿到 done latch 的延遲 | 同上 |
| 10 | `frame.*`（已有）＋ `frame.wcet_pgl／ae／line` | ISA 週期 | 現值 | Frame Timing 的 WCET 值與 commit 資格判斷用的餘裕 | 讀硬體的 frame timing 暫存器 |
| 11 | `i2ch.overhead_cycles` | ISA 週期 | 0 | CSR→i2ch→i2cm_top 啟動 EXEC_XFER 的額外延遲 | XFER 發出到 SCL 第一個脈衝 |
| 12 | `i2c.ack_delay`、`i2c.stretch`、`i2c.turnaround` | SCL 週期／ISA 週期 | 0 | 每個位元組的 ACK 延遲、時脈延展、讀寫轉換 | 邏輯分析儀量 SCL／SDA |
| 13 | `event.dispatch_extra`、`event.pending_to_checkpoint_jitter` | ISA 週期 | 0 | 事件派送與取樣抖動（現有 `eventDispatch`／`eret` 的補充） | 事件注入後量 raised→dispatched |
| 14 | `reset.boot_cycles` | ISA 週期 | 0 | 重置解除到第一條指令發出 | 看第一次 CSR 寫的時間 |

> 以上名稱與預設值是**草案**。新增參數不會改變現有測試與範例結果（預設＝現行行為）。第 2、5 項（搶資源）是**行為**而不只是數字，要先確認硬體真的有這種競爭才建模。

## 4. 目前模擬器沒建模、但圖上有的事

1. **CSR Arbiter 裁決**：兩個 decoder 經同一個 Arbiter 存取 CSR；現在是各自獨立計時，不會互相等待。
2. **Data Xfer 共用**：Main 的 MOV 與 result_slot／EXEC_PUB 共用同一個資料通道；現在不會互相卡。
3. **i2ch 的額外延遲**。
4. **Status Flag 的取樣延遲**。

這四項預設都「關閉＝與現在相同」，由參數開啟，這樣模擬器可以在不確定硬體行為時維持現狀，確認後逐項打開。

## 5. 視覺化設計

### 5.1 ISA Top 即時面板（主畫面）
- 版面照架構圖；每個方塊顯示即時數值：兩個 decoder 的 PC 與目前指令、scratchpad 位元組、ALU 的 A／B／Out 與旗標、result_slot（valid／service_id／長度）、csr_buf、rx_buf、兩個 Timer 的計數與 done、Frame Timing 的 vblank／hblank 狀態、Status Flag 的各條件。
- 單步時，該指令走過的資料路徑亮起並以箭頭播放；數值變化閃一下；兩個 decoder 各自高亮正在執行的指令。
- 點方塊跳到對應面板（scratchpad→Memory、CSR→CSRs），點 decoder 跳到程式行或積木。
- 圖以**資料檔**描述（方塊、連線、位置、對應的模擬器狀態），之後 ISA Top 設計改了，改資料檔即可。

### 5.2 雙軌時間軸
- 兩條軌道（Main、Peri）共用週期軸；指令畫成方塊（寬＝延遲）；EXEC_XFER 拉長；事件的提出→派送→返回、PUB→slot→Main 消耗、Timer 啟動→done 畫成互動標記。
- 需要核心提供記憶體內的軌跡環形緩衝（最近 N 個動作）。
- **疊圖比對**：可載入 FPGA 擷取（見 §6）疊在模擬軌跡上，一眼看出哪裡差多少。

### 5.3 參數面板
- 依群組列出 §2、§3 的所有參數：名稱、單位、目前值、預設值、範圍、說明、**狀態**（規劃值／已校正／實測值）、來源與日期。
- 改了參數按「套用」就重置模擬器並沿用同一個程式與情境重新跑；可存成**目標檔**。
- 每個參數旁邊有「怎麼在 FPGA 上量」的簡短提示（§3 的「量法」）。

### 5.4 編輯器與積木
- 文字與積木上顯示兩個執行游標（Main、Peri 各一個顏色）；積木畫布上 Main、Peri 的帽子有即時狀態標籤（執行中／停止／等匯流排／等結果槽／fault）。
- 單步：**Step**（全域時間順序，誰最早就跑誰）、**Step Main**、**Step Peri**；命中中斷點兩邊一起暫停。

## 6. FPGA 校正流程

1. **目標檔**（`*.simtarget`）：一份檔案裝所有參數＋出處（規劃／實測）＋量測日期＋板子與位元檔版本。擴充現有 `Profile.confirmed`／`profileGaps()`：每一群組標示「已用 FPGA 校正」與否，未校正的列為缺口（不是錯誤）。
2. **校正套件**：一組小型組合語言程式（每個只量一個參數）：連續 N 條 MOV／ALU／EXEC_CSR、Timer 啟動到 done、EXEC_XFER 位元組數掃描、兩邊同時 EXEC_CSR、PUB→Main 取用……，附說明「在 FPGA 上用什麼量（ILA、邏輯分析儀、CSR 內的週期計數器）」與預期的算式。
3. **匯入實測**：支援匯入 CSV／VCD（ILA 或邏輯分析儀匯出，含時間戳記與訊號名稱對照表）。
4. **比對報告**：用同一個程式與情境在模擬器跑，與 FPGA 擷取逐事件比對，列出每個參數的差異與**建議修正值**（例如由 N 條指令的總週期反推每條延遲）；可一鍵套用到目標檔。
5. **疊圖**：把兩份軌跡疊在時間軸上看。
6. **回歸**：目標檔存進專案；之後任何程式都可選用該目標檔模擬，結果與 FPGA 的差異有已知上限。

## 7. 工作項目（建議順序）

| 階段 | 項目 | 說明 |
|---|---|---|
| **S1** | 參數資料庫 | 把 §2 的現有參數整理成一份有中繼資料（群組、單位、預設、範圍、狀態、說明）的表；環境檔／profile 都經由它讀寫；加入 §3 的新參數（預設＝現行行為，不改既有結果）；單元測試（預設不改結果） |
| **S2** | 目標檔與參數面板 | `*.simtarget` 的讀寫、IDE 參數面板（編輯、套用、重置、存檔、狀態標示） |
| **S3** | 軌跡記錄 | 核心記憶體內軌跡環形緩衝（指令發出／結束、事件、PUB／slot、Timer、CSR）；供視覺化與比對共用 |
| **S4** | ISA Top 即時面板 | 資料檔驅動的架構圖、即時數值、單步路徑動畫、點選跳轉 |
| **S5** | 雙游標與單步控制 | 編輯器與積木的 Main／Peri 游標、狀態標籤、Step／Step Main／Step Peri |
| **S6** | 雙軌時間軸 | 依 S3 的軌跡畫兩條軌道與互動標記 |
| **S7** | 搶資源建模 | 依硬體確認的結果打開 §4 的行為（Arbiter、Data Xfer、i2ch、Status Flag 取樣） |
| **S8** | 校正套件與匯入比對 | 校正程式、CSV／VCD 匯入、比對報告、建議值、疊圖 |

## 8. 待使用者確認

1. §1 的對應與「觸發」語意是否正確（尤其 Main 是否只由 Frame Timing WCET ＋ 一個 Timer 放行）？
2. §3 的參數清單有沒有漏的硬體條件？哪些你已知道實際值（可直接當預設）？
3. 搶資源（§4）硬體上是否真的存在？Arbiter 的裁決規則是什麼？
4. FPGA 上你打算用什麼量測（ILA、邏輯分析儀、CSR 內的週期計數器）？匯出格式（CSV／VCD）為何？這決定 S8 的匯入格式。
5. 工作順序是否照 §7？（我建議先做 S1、S2，因為它們不依賴畫面，之後所有視覺化都建立在參數資料庫上。）

## S4 實作：ISA Top 即時圖（已完成）

位置：**模擬器分頁**（`Ctrl+Shift+M`）右半的上方，時間軸在它下面。

- **畫的是**：Main（ISA Main Code → Main-instruction Decoder，ALU、MAIN_SCRATCHPAD、MAIN_CSR_DATA_BUF、Main Status Flag，放行它的 Frame Timing WCET 與 Main Timer）、Peri（ISA Peri Code → Peri-instruction Decoder，Peri Timer、輪詢、PERI_RX_BUF、result_slot → Main）、共用的 CSR Arbiter／CSR／Data Xfer／i2ch／i2cm_top／I2C 裝置。每個方塊的列是**模擬器目前的值**（PC、下一條指令、暫存區位元組、ALU 的 OPA／OPB／OUT 與旗標、slot、Timer、Frame Timing、輪詢旗標、CSR）。
- **動態**：每執行一條指令，那條指令走過的**連線會亮起**（Main 琥珀色、Peri 青色，帶流動的虛線，約 0.7 秒淡出），對應的 decoder 方塊閃一圈；值**改變的那一列會黃色閃一下**。配合 `sim.speed` 調慢就能一條一條看；全速時就是連續發亮。停在斷點時，圖停在那一刻。
- **點選**：點方塊開對應的面板（scratchpad／csr_buf／rx_buf／slot → Memory；CSR → CSRs；ALU／Timer／旗標 → State／Signals）；點 **decoder** 跳到它正在執行的那一行（積木程式就是那個積木）。滑鼠停在方塊上有說明。
- **縮放**：「整張」把整張圖放進視窗，「符合寬度」讓字比較大（其餘用捲動），「100%」，`Ctrl+滾輪`縮放，空白處雙擊 = 整張。
- **圖是資料**：方塊、列、連線、位置、「某指令點亮哪些連線」都在一份文字檔（`services/isa_layout.cpp` 內建的預設，格式見 `services/isa_layout.h`）。ISA Top 的設計改了，改這個檔就好。要用自己的檔：設定 `isatop.layout` = 檔案路徑（格式同預設；讀不到或有錯就維持內建的圖，錯誤寫進輸出面板）。預設布局是依我手上對你的架構圖的描述排的，**方塊位置與連線若和你的圖不一樣，直接改檔**。
- **裝置卡片**（`docs/EDGE_SENSORS.md` 10.13.6）：佈局的 `devslot X Y W H [cols=N] [from=方塊] ["標題"]` 定義卡片區（每張卡片 W×H，每列 N 張，預設 4，最多 8 張；`from=` 指定連線從哪個方塊拉出，內建是 `i2cm`）。環境裡每個 `kind = virtual` 裝置一張卡片，沒在 Debug 時也顯示（數值為「-」），新增或刪除裝置馬上反映；Debug 中硬體改了會提示重新開始。`EXEC_XFER` 交易完成時，從 i2cm_top 到該卡片的支線亮起（NACK 為紅色），卡片內的「last」列、統計列與這次讀到的欄位列閃淡黃色（和方塊的列一樣）。卡片內容：名稱、位址、sensor 定義、最近一筆交易、各欄位現在的產生值與單位、交易／NACK 次數；`EXEC_XFER` 打到哪個裝置，那張卡片閃一下；點卡片開啟硬體設計器並選到該裝置；倒轉時顯示那個時間點的內容。沒有虛擬裝置時不畫，畫布大小不變；畫布會往下延伸來放卡片。自訂佈局檔沒有 `devslot` 就沒有卡片，要的話加上這一行。
- **MAIN_CSR_DATA_BUF 的連線**（2026-12-10 補上；之前這個方塊沒有任何連線）：方塊移到 CSR Arbiter 正下方。`READ` 線從 Arbiter 接到它（`EXEC_CSR READ8`／`READ_BUF` 讀回的位元組），`MOV` 線從它接到 MAIN_SCRATCHPAD（`MOV MAIN_CSR_DATA_BUF[..] -> …`，往 ALU 時再經 Scratchpad→ALU 的線）。亮線分得出讀寫：`EXEC_CSR READ…` 多亮 `READ` 線、方塊也閃（`READ_BUF` 的文字沒寫區域名稱，也會閃），`EXEC_CSR WRITE…` 不亮；從 buffer 搬出的 MOV 亮 `MOV` 線。佈局檔的 `path`／`touch` 的指令名稱可以是**多個字**（例如 `path main EXEC_CSR READ = …`、`path main MOV MAIN_CSR_DATA_BUF = …`），比對時最長的優先。自訂佈局檔（`isatop.layout`）不會自動得到這兩條線，要的話照內建預設加上。services 測試檢查每個方塊都有連線接到。
- **編輯版面（進行中，2026-12-10 起）**：使用者可以拖曳方塊，連線自動繞開方塊。
  - **第 1 段：繞線核心（已完成）**，在 `services/isa_route.h/.cpp`，不含 Qt。
    - **連線兩端**：每條線兩端連到什麼，從原本的座標一次判斷完成。
      - 端點在方塊邊上：連到那個方塊。
      - 端點在另一條線上：是那條線的支線。例如 `w_mtimer` 接到 frame 線上，`w_bus_arb`、`w_bus_xfer` 從 `w_peri_bus` 的終點分出去，所以那個終點是接合點。
    - **哪些線會重繞**：方塊移動後，只重繞三種線：端點在被移動方塊上的線、被重繞的線的支線、被方塊新位置壓到的線（包含卡片區那條線）。其他線維持原本手調的走法。
    - **繞線規則**：
      - 只用水平和垂直線，走在 10 單位格線、方塊邊緣和既有線的座標上。
      - 方塊四周留 5 單位不走。
      - 成本：轉折 40、交叉 25、和別的線重疊 400，所以同方向的線會自然錯開到相鄰格線。
      - 線一律垂直進出方塊。優先用面向對方的那一邊，同一邊上不同線的端點相距至少 12。
      - 接合點的主線先朝第一條支線的目標繞，再在最後一個轉折處截斷。
    - **標籤**：放在最長、夠長的線段上，橫線至少 90、直線至少 34，不能蓋到方塊或其他標籤。中點放不下時，沿線段換位置；直線也可以放到另一側。
    - **擺放規則**：方塊之間至少相距 20，不可以進入卡片區，也不可以超出畫布左邊或上邊。
    - **版面格式**：卡片區的 `devslot` 多一個選項 `trunk=X,Y/X,Y/...`，記錄卡片區那條線繞過方塊的路徑。`formatIsaLayout` 匯出的文字，讀回來會是同一個版面。
    - **速度**（有開最佳化）：移動一個方塊約 50 ms，全部重繞約 100 ms。
    - **services 測試**涵蓋：
      - 內建版面每條線兩端都判斷得出來。
      - 內建版面的線，以及全部重繞後的線，都不穿過方塊。
      - 結果每次相同。
      - 移動方塊時，只有相關的線改變。
      - 方塊放到線上時，線會繞開。
      - 接合點。
      - 12 組隨機擺放。
      - 擺放規則。
      - 位置設定的讀寫。
      - 匯出後讀回。
      - 標籤不蓋到方塊。
  - **第 2 段（未完成）**：IDE 裡的「編輯版面」開關、拖曳、對齊格線、重疊時退回、`Ctrl+Z`。
  - **第 3 段（未完成）**：位置存在本機設定、匯出／匯入版面檔、重設版面、繁中翻譯。
- **還沒建模的**：CSR Arbiter 與 Data Xfer 的搶資源（圖上標「not modelled yet」），等你確認硬體真的有這種競爭與規則（見 §8 的問題）。

## S5 實作：Main／Peri 雙游標與各自單步（已完成）

兩個序列器各有一個**游標**（它接下來要執行的那一行），在所有看得到程式的地方用**同一組顏色**：**Main 琥珀、Peri 青**；**單步現在作用的那一個**（焦點）用**粗框＋「STEP」**標出。

| 地方 | 看到什麼 |
|---|---|
| **游標列**（偵錯時，在工具列下面獨立一排） | 左右兩塊：`MAIN  main.asm:44  BR.COND …`、`PERI ▶ STEP  main.asm:6  EXEC_CSR …`。焦點那塊是**粗色框**、徽章寫 `▶ STEP`。每塊有自己的 **Step**、**Over** 按鈕（按下就先把焦點切過去再單步）；按一下那一塊的位置文字＝切換焦點並跳到那一行。偵錯結束就整排消失 |
| **文字編輯器** | 該行**左邊一條同色粗條**（焦點更寬）、整行淡淡的底色、行尾一個**標籤 `◀ MAIN` ／ `◀ PERI · STEP`**（兩個游標在同一行就並排）；行號區有 **M／P 旗標**（焦點那面有白框）。**按旗標**＝把單步改成作用在那個序列器（按一般行號區仍是設／取消中斷點） |
| **積木編輯區** | 被執行的積木前面立一面**帶字母的旗子（M／P）**，焦點那面有白框和「STEP」；其餘還是整行著色、數值、熱度 |
| **ISA Top 圖** | 焦點那個 decoder 方塊的標題列右邊有 `STEP ▶` 標籤 |

單步指令：`F11` 單步（作用在焦點）、`F10` 跨過、`Shift+F11` 跳出；**`Ctrl+F11` 單步 Main、`Ctrl+Shift+F11` 單步 Peri**（不管焦點在哪，執行後焦點跟過去）。單步一個序列器時，**另一個序列器在它之前到期的動作會先執行**（時間順序不變）；對已經停住的序列器（原地 `JMP`）單步不會動。

## S3 實作：軌跡環形緩衝與「往回看」的時間軸（已完成）

- **偵錯時，時間軸（模擬器分頁，ISA Top 圖下面）就是正在執行的那個模擬器的歷史**，不再是另外重跑的一次。勾選框「即時：執行中的模擬器」（預設開）。
- **環形緩衝**：偵錯工作階段持續記下**最近的指令與標記**（兩個序列器的指令、事件的提出／派送／返回、I2C 傳輸結束、發佈、結果被取走、溢出、故障）。預設最近 **60000 條指令**（設定 `trace.rows`，1000～2000000），滿了就丟最老的一段（連同更老的標記），摘要會寫「它從週期 N 開始：更早的 M 條已經丟掉」。
- **缺口**：全速執行時，會話一次更新送不完所有事件（每次保留最新的）。**沒送到的那一段會在時間軸上畫成斜線並寫「事件缺漏」**，摘要也會說有幾段——不假裝歷史是完整的。調慢 `sim.speed` 就沒有缺口。
- **跟隨**：執行中勾「跟隨」，視窗一直把最新的部分放在右邊，保持你設的寬度（一開始 5000 週期）；**縮放或拖曳時間軸就停止跟隨**，再勾一次追上最新。一條**紅色虛線「現在」**標出模擬器目前的週期。
- **往回看**：暫停之後，拖曳／縮放時間軸看歷史；「Fit」看整段；點指令跳到原始碼那一行（積木程式就是那個積木）。
- **倒回到那一刻**：在時間軸上**雙擊**（在指令上＝那條指令開始的週期，在空白處＝滑鼠所在的週期），模擬器就倒回到那個週期（用核心的快照再重播），ISA Top 圖、各面板、積木、游標都顯示**當時**的狀態；**更晚的歷史會被忘掉，從那裡繼續執行**（單步、繼續都可以）。倒回只能回到還有快照的範圍（約最近 500 萬週期）。
- 停止偵錯：緩衝清空，時間軸回到原來的「參數變動分析」。

## S6 實作：時間軸的互動標記與連線（已完成）

時間軸上「屬於同一件事」的標記現在**連起來**，可以**問它**（游標停上去）、**點它**（跳到指令）、**按類別開關**，並且有**統計**。

| 類別（勾選框，各有自己的顏色） | 畫成什麼 |
|---|---|
| **結果 Peri → Main**（綠） | `EXEC_PUB`（Peri 軌道上的菱形）到 Main 取走（Main 軌道上的圓點）之間一條**帶箭頭的連線**，線旁寫結果在結果槽裡**等了幾週期**；還沒被取走的是虛線；被蓋掉（overrun）的是一個**紅色叉** |
| **事件**（洋紅） | 提出 → 派送：**斜線色條**（等檢查點等了多久）；派送 → 返回：**實心色條**（處理程式跑了多久）；還沒派送的色條向右延伸 |
| **計時器**（橘） | 啟動 → 到期：軌道下緣一條色條，長度＝計時了幾週期（Main 的計時器在 Main 軌道、Peri 的在 Peri 軌道）；到期前又被啟動的畫成虛線框（「被取消」）；還在計時的向右延伸 |
| **匯流排**（青綠） | I2C 傳輸結束的方塊（NACK 在說明裡寫明） |
| **消隱視窗**（藍） | 垂直消隱視窗開著的那段，是兩條軌道背後一片淡藍（Main 要等 `PGL_COMMIT_ELIGIBLE` 就看這個） |

- **游標停在標記、色條或箭頭上**：說明它是什麼、屬於哪一件事（例如發佈的標記會一併寫「Main 在週期 N 取走，等了 M 週期」）；停在一端時，另一端和連線一起**加亮**。**幾個標記疊在同一個位置**（例如 I2C 傳輸結束和緊接著的發佈在同一週期）時，說明**全部列出**。
- **點標記**：跳到造成它的那條指令（`EXEC_PUB`、`EXEC_XFER`、故障的指令…；積木程式就是那個積木）；沒有確定指令的（例如「取走」）只顯示說明。重疊時優先選故障、發佈、overrun、事件，其次才是取走、計時器、匯流排。
- **統計行**：結果發佈／取走幾筆、在槽裡等的平均與最大、遺失幾筆；事件提出幾次、等檢查點與處理程式的平均與最大；兩個計時器各跑了幾次、平均幾週期、幾次被重新啟動；I2C 幾次傳輸、幾次沒回應；故障幾個。調參數就看得到這些數字怎麼動。
- 即時模式（S3）和分析模式（S2）用同一套；暫停後往回看、倒回時，標記和統計跟著歷史走。

## 波形檢視：現況與提案（2026-12-10 記錄，**尚未排入實作**）

使用者問：能不能看到模擬 chip 的波形、clock、edge sensor 的資料在什麼訊號下進來、資料什麼時候進 ALU 等腳位波形。使用者決定**先記錄，不執行**；要做時再列範圍確認。

### 現況（已具備）

| 功能 | 內容 |
|---|---|
| 雙軌時間軸（S3、S6） | Main／Peri 兩軌，橫軸是 ISA 週期；每條指令一個方塊（長度＝佔用週期）；事件標記（發佈、取走、I2C 交易完成、計時器、blanking）與連線；縮放、點指令跳原始碼、雙擊倒轉 |
| VCD 匯出（GTKWave） | `asmsim --vcd FILE` 或 IDE 追蹤面板「Save trace」存 `.vcd`（`sim::VcdSink`，`core/src/sim/debug.cpp`）。訊號只有：`main_pc`、`peri_pc`、環境的具名訊號（`vblank_open`、`hblank_open`、環境檔定義的中斷腳等）、`slot_valid`、`slot_overrun`、`main_fault`、`peri_fault` |
| 文字／CSV 追蹤 | 逐指令、CSR 讀寫、I2C 交易（完成週期、位址、ACK／NACK、byte 數） |

### 沒有的與原因

| 想看的 | 現況 | 原因 |
|---|---|---|
| clock 波形 | 以週期為軸，但沒有 clk 訊號 | 模擬器是指令層級，不逐 clock 模擬 |
| sensor 資料的腳位時序（SCL/SDA、START、ACK） | 只有交易完成的時間與內容 | I2C 是交易層級：算好整筆耗時，結束時一次交出資料 |
| 資料何時進 ALU | 只有哪條 ALU 指令在哪個週期、耗幾週期 | 沒有 fetch／decode／execute 管線與運算元匯流排模型 |
| IDE 內建波形面板 | 沒有，需外部 GTKWave | — |

真正的腳位波形要靠 RTL 模擬（ModelSim／Verilator）或實機邏輯分析儀；本模擬器的定位是程式行為加時序估算。

### 提案（未排程）

| 編號 | 項目 | 說明 | 工作量 |
|---|---|---|---|
| WV-1 | 擴充 VCD 訊號（建議優先） | 每個 I2C 裝置：busy、位址、讀／寫、資料 byte、ACK；暫存器與 CSR 值；Peri→Main 資料槽內容。都是模擬器已算出、只是沒輸出的值，所以準確 | 小 |
| WV-2 | 由交易推算 SCL/SDA | 依 I2C 速度把交易展開成 START、位址、ACK、資料、STOP；**推算圖**，時序依 I2C 規格估算，圖上標明 | 小～中 |
| WV-3 | IDE 內建波形面板 | 時間軸下方，與時間軸、原始碼游標同步，不用另開 GTKWave | 中 |
| WV-4 | ALU／管線層級訊號 | 依 MicroISA v31 建管線模型；沒有 RTL 對照前不一定和晶片一致，**不建議現在做** | 大 |

建議順序：WV-1＋WV-2 → 確認訊號夠用 → WV-3；WV-4 等 RTL 對照。與 `docs/EDGE_SENSORS.md` W-9a／W-9f（錄製與重播）的先後由使用者決定。

