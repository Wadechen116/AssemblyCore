# 附錄

## A. 快捷鍵

以下是 IDE 選單與編輯器實際使用的按鍵。標為「標準」的是 Qt 的標準按鍵，依平台而定：表中是 Windows 的值；Linux 上依桌面環境，可能不同。執行中的完整清單可以從 **說明 > 快捷鍵(K)** 開啟（三欄：選單、命令、快捷鍵）。

### A.1 主視窗

| 選單 | 命令 | 快捷鍵 |
|---|---|---|
| 檔案 | 新增專案(N)… | Ctrl+Shift+N |
| 檔案 | 開啟專案(P)… | Ctrl+Shift+O |
| 檔案 | 關閉專案(P) | Ctrl+Shift+W |
| 檔案 | 將目前檔案以積木顯示(B) | Ctrl+Alt+B |
| 檔案 | 開啟檔案(O)… | Ctrl+O（標準） |
| 檔案 | 新增檔案(F)… | Ctrl+N |
| 檔案 | 儲存(S) | Ctrl+S |
| 檔案 | 全部儲存(A) | Ctrl+Shift+S |
| 檔案 | 關閉分頁(C) | Ctrl+W |
| 檔案 | 結束(X) | Ctrl+Q |
| 編輯 | 復原(U)／重做(R) | Ctrl+Z／Ctrl+Y（標準） |
| 編輯 | 剪下／複製／貼上 | Ctrl+X／Ctrl+C／Ctrl+V（標準） |
| 編輯 | 尋找／取代(F) | Ctrl+F |
| 編輯 | 找下一個(N) | F3（標準） |
| 編輯 | 在專案中尋找(J)… | Ctrl+Shift+F |
| 編輯 | 跳到行(G)… | Ctrl+G |
| 編輯 | 切換註解(C) | Ctrl+/ |
| 編輯 | 複製此行(D) | Ctrl+D |
| 編輯 | 上移此行(U)／下移此行(N) | Alt+Up／Alt+Down |
| 編輯 | 跳到定義(D) | F12（或 Ctrl+點符號） |
| 編輯 | 尋找所有參照(R) | Shift+F12 |
| 編輯 | 重新命名符號(R)… | F2 |
| 建置 | 建置(B) | F7 |
| 除錯 | 開始除錯／繼續 | F5 |
| 除錯 | 暫停 | F6 |
| 除錯 | 停止 | Shift+F5 |
| 除錯 | 重新開始 | Ctrl+Shift+F5 |
| 除錯 | 單步進入 | F11 |
| 除錯 | 單步跳過 | F10 |
| 除錯 | 單步跳出 | Shift+F11 |
| 除錯 | 單步 Main | Ctrl+F11 |
| 除錯 | 單步 Peri | Ctrl+Shift+F11 |
| 除錯 | 執行到游標處 | Ctrl+F10 |
| 除錯 | 切換中斷點 | F9（或點行號欄） |
| 除錯 | 模擬器 | Ctrl+Shift+M |
| 除錯 | 快速參數... | Ctrl+Shift+P |
| 除錯 | 自動除錯 | Ctrl+Shift+D |
| 除錯 | 加快／減慢 | Ctrl+Alt+Up／Ctrl+Alt+Down |
| 工具 | 設定(S)... | Ctrl+, |
| 說明 | 指令速查(I) | F1 |

### A.2 組合語言編輯器

| 按鍵 | 作用 |
|---|---|
| Ctrl+Space | 叫出補完清單 |
| Tab | 插入空白到下一個 4 的倍數欄；有選取時整段縮排 |
| Shift+Tab | 取消縮排（最多 4 格） |
| Enter | 新行沿用縮排；在「標籤:」行後多縮 4 格 |
| Ctrl+點符號 | 跳到定義 |
| Esc | 關閉補完清單／尋找列 |

### A.3 積木編輯器

和第 4 章 4.13 是同一份清單。

| 按鍵 | 作用 |
|---|---|
| 雙擊／Enter／F2 | 編輯選取積木的欄位 |
| Tab／Shift+Tab | 編輯欄位時跳到下一個／上一個欄位 |
| Esc | 取消編輯、取消拖曳、關閉 Typeblock；沒有這些時取消選取 |
| 直接打字母等可見字元／Ctrl+Space | 開啟 Typeblock（打字新增積木）；清單中用 ↑／↓ 或 Tab 選，Enter 加入 |
| 方向鍵 | 在積木間移動選取 |
| 拖曳／Alt+拖曳 | 拖一塊積木和接在它下面的全部／只拖這一塊 |
| Ctrl+Z／Ctrl+Y（或 Ctrl+Shift+Z） | 復原／重做 |
| Ctrl+C／Ctrl+X／Ctrl+V | 複製／剪下／貼上 |
| Ctrl+D | 就地複製選取的積木 |
| Ctrl+A | 全選 |
| Delete | 刪除選取的積木 |
| Ctrl+E（或 Ctrl+/） | 停用／啟用選取的積木 |
| Ctrl+S | 儲存積木檔與它產生的 `.asm` |
| Ctrl+Alt+B | 把目前的 `.asm` 以積木顯示 |
| 滾輪 | 以游標為中心縮放 |
| Ctrl++（或 Ctrl+=）／Ctrl+-／Ctrl+0 | 放大／縮小／回到 100% |
| Shift+滾輪／Alt+滾輪 | 左右捲動／上下捲動 |
| 右鍵拖曳（空白處）、中鍵拖曳、空白鍵＋左鍵拖曳 | 平移畫布 |
| F5／Shift+F5 | 開始（繼續）除錯／停止 |
| Ctrl+F11／Ctrl+Shift+F11 | 單步 Main／單步 Peri |

## B. 檔案類型

| 副檔名 | 是什麼 | 誰寫的 |
|---|---|---|
| `.acproj` | 專案檔（純文字 `key = value`，第 2 章 2.3） | 精靈建立；IDE 修改 |
| `.asm` | 組合語言原始碼（開啟對話框也接受 `.s`） | 使用者 |
| `.inc` | 被 `.include` 的原始碼 | 使用者 |
| `.acblk` | 積木程式（會產生對應的 `.asm`） | 積木編輯器 |
| `.bak` | 把文字檔轉成積木時保留的原檔備份 | IDE |
| `.scn` | 情境腳本 | 使用者 |
| `.achw` | 硬體描述 | 硬體設計器 |
| `.simparams` | 模擬器硬體參數 | 模擬器頁 |
| `.profile`／`.ini` | 目標 profile（容量、表深、延遲） | 使用者 |
| `.cfg`（接手時也收 `.env`、`.ini`） | 模擬器環境檔（CSR 行為、I2C 裝置） | 使用者 |
| `.rec` | 模擬錄製檔 | 模擬器 |
| `.txt`／`.csv`／`.vcd` | 匯出的追蹤或事件 | 模擬器 |
| `PREFIX.main.bin`、`.peri.bin` | 每個 domain 的邏輯映像 | F7 |
| `PREFIX.main.layout.json`、`.peri.layout.json` | 映像的 ImageLayout | F7 |
| `PREFIX.main.hex`、`.peri.hex` | 邏輯映像的 Intel HEX | F7 |
| `PREFIX.eeprom.bin`／`.hex`／`.json`／`.sym` | EEPROM 燒錄檔、Intel HEX、區域對照、名稱表 | F7／EEPROM 工具 |
| `PREFIX.lst` | 組譯清單 | F7 |
| `PREFIX.map` | 區段、表格用量、符號、WCET | F7 |
| `PREFIX.dbg.json` | 除錯資訊 | F7 |
| `PREFIX.sram.hex`、`.boot.json`、`.memory.json`、`.sections.json`、`.descriptors.json`、`.services.json`、`.events.json`、`.validation.json`、`.manifest.json` | 規格 v31 產物 | F7 |
| `*.disasm.asm` | 反組譯另存的原始碼（預設檔名） | EEPROM 工具 |
| `V24_UPGRADE_REPORT.txt` | v24 升級報告 | 升級工具 |
| `.acide/drafts/` | 當機復原草稿（資料夾） | IDE |
| `settings.ini` | IDE 的使用者設定（第 0 章 0.5） | IDE |

## C. 名詞解釋

| 名詞 | 說明 |
|---|---|
| Main／Peri | 晶片裡的兩個 sequencer（定序器）。Main 處理運算與 CSR，Peri 負責週邊（I2C 感測器）讀取並發佈結果 |
| Decoder | 硬體中從 EEPROM 讀出並解碼指令的單元；模擬器預設也照這個方式取指令 |
| CSR | 控制／狀態暫存器，以 12 位元位址存取；程式用 `.csr 名稱 = 位址` 命名 |
| `MAIN_SCRATCHPAD`（scratch） | Main 的暫存區位元組；常數、ALU 結果都經過它 |
| `MAIN_CSR_DATA_BUF`（csrbuf） | CSR 讀取的緩衝區；v31 起 `MOV` 不能寫它 |
| `MAIN_CONST_POOL` | 常數池；`CONST(值, 長度)` 的值放在這裡，相同的常數只放一份 |
| ALU_OPA／ALU_OPB／ALU_OUT／ALU_STATUS | ALU 的兩個運算元、結果與狀態 |
| 結果槽（result slot） | Peri 發佈、Main 取用的資料交換位置 |
| 描述子（descriptor） | 指令的參數表格（MOV、分支、CSR、ALU 各一張）；opcode 只存索引 |
| ImageLayout | 邏輯映像中程式碼、描述子表、常數池等的六個偏移 |
| 邏輯映像 | 一個 domain 的程式碼＋描述子＋常數，`PREFIX.main.bin` |
| 燒錄檔（EEPROM 燒錄檔） | 六個區域按 profile 的位址放進 I2C EEPROM 的檔案（`PREFIX.eeprom.bin`）；介面有時也稱「EEPROM 映像」 |
| profile | 目標晶片的參數（容量、表深、延遲、EEPROM 位址）；未確認的值是規劃值 |
| 就緒等級（readiness） | L0 結構、L1 二進位核准、L2 時序核准；決定輸出能信任到什麼程度 |
| WCET | 最壞情況執行週期數，`.wcet` 或 `--wcet` 查詢；目前是規劃值 |
| 呼叫模型 | `CALL`／`RET` 的實作方式：`inline`（展開）或 `softret`（共用本體＋返回編號） |
| 資料流檢查 | 組譯時檢查值在讀之前是否已寫入（W501／W502 等） |
| 取指方式 | 模擬器取得指令的方式：每道指令從 I2C EEPROM 讀（預設），或開機時載入 SRAM（front end，規格 v31） |
| 背景建置／debounce | 停止打字一段時間（預設 300 ms）後自動建置，只更新畫面不寫檔 |
| 快速修正 | 對「只有一種最可能修法」的診斷，右鍵「修正 …」自動改正 |
| 自動除錯 | 一次找出並修正問題，再全速模擬找出執行時的問題 |
| 復原草稿 | 每隔一段時間保存未存檔的修改，當機後可找回 |
| `[V31-AUTO]`／`[V31-CHECK]`／`[V31-TODO]` | v24 升級工具在副本中留下的標註 |
| A／B 類問題 | 燒錄檔的 byte 不是合法編碼（A，紅）／合法但違反規格（B，橘） |
| DeviceMap | Peri 程式的 I2C 裝置表。每一項記一個裝置的 I2C 位址等資料，用 `.devmap` 宣告（或由硬體描述產生）；`EXEC_XFER dev=名稱` 用項目編號指定要讀寫哪個裝置。放在 Peri 的邏輯映像裡 |
| 服務（service） | Peri 發佈結果時附上的編號（service id，1～15），用 `.service 名稱 = 編號` 命名。`EXEC_PUB service=…` 發佈；Main 從結果槽取用時比對這個編號，就知道是哪一種資料 |
| 情境腳本（`.scn`） | 模擬器的自動檢查腳本：一行一個動作（下中斷點、執行到條件成立、`expect` 檢查數值），最後印出 PASS 或 FAIL。用命令列 `asmsim --scenario` 執行（`check_samples.py` 也會跑）；IDE 沒有執行情境腳本的按鈕 |
| ISA Top | IDE「模擬器」分頁上半的架構圖：把 Main、Peri 和它們共用的硬體畫成方塊與連線，除錯時每個方塊即時顯示模擬器裡的數值（第 7 章） |
| 環境檔（`.cfg`） | 告訴模擬器「晶片外面有什麼」的設定檔：每個 CSR 的行為、I2C 裝置與它們的模型、錯誤注入、`[sim]` 設定。組譯器不讀它。可以手寫，或由硬體描述產生（`board.gen.env.cfg`） |
| 硬體描述（`.achw`） | 一塊板子的完整描述：常數、CSR、I2C 裝置、sensor 定義、服務、模擬器環境、轉接器連線。用硬體設計器或 `asmhw` 編輯與檢查；由它產生給組譯器的定義檔（`board.gen.inc`）和給模擬器的環境檔（`board.gen.env.cfg`） |
| 虛擬 I2C 模組（`kind = virtual`） | 模擬器內建的兩種裝置模型之一，行為像一顆真的 sensor：寫入有效、有暫存器指標、數值由產生器隨模擬時間變化、可以模擬量測時間與注入錯誤（第 5 章） |
| scripted（`kind = scripted`，預設） | 另一種內建裝置模型：一張「讀某個暫存器就回這些 byte」的表；寫入沒有效果 |
| Sensor 定義（`[sensor 名稱]`） | 告訴模擬器某一型 sensor 的數值放在哪個暫存器、怎麼編碼、倍率多少；虛擬 I2C 模組靠它把「25 °C」這樣的數值換成 sensor 會回的 byte。模擬器本身不認得任何型號 |
| Edge 裝置 | 接在晶片外面 I2C 匯流排上的市售 sensor（溫度、陀螺儀…）。第 5 章用模擬器假扮它，第 6 章接真的 |
| latch | 硬體裡「記住發生過某件事」的位元：事件發生後一直保持，直到程式清掉。例如 Peri 的 done／error／poll latch，Peri 程式每一輪開始時寫 `PERI_CTRL` 清掉上一輪的 |
| tick | 計時器數一下的單位。計時器時脈預設 13.5 MHz，1 tick＝2 個 ISA 週期（約 74 ns）；計時器的週期暫存器以 tick 為單位 |
| `slot.overrun` | 模擬器的一個訊號（情境腳本與 `--until` 可以讀）：Peri 在 Main 取走上一筆結果之前又發佈、前一筆遺失時變成 1。`expect slot.overrun == 0` 就是檢查「沒有掉資料」 |
