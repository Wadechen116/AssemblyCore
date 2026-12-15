# 常見錯誤與修法

<!-- 寫給維護者：本文的「」只用來引用 IDE 畫面上的文字（繁體中文介面），tools/check_doc_ui_strings.py 會逐一核對
     AssemblyCoreIDE/ui/translations/acide_zh_TW.ts（ctest doc_ui_strings）。其他引號請用 “” 或 **粗體**。 -->

最常碰到的問題，依“**看到什麼 → 原因 → 怎麼修**”排列。組譯器、模擬器與命令列工具的訊息是英文（翻譯只涵蓋 IDE 介面），本文照原文以 `程式碼字型` 引用；「」內是 IDE 畫面上的文字（繁體中文介面）。全部 51 個診斷碼與更多實例見 [第 11 章 常見錯誤與疑難排解](../guide/chapters/11_troubleshooting.md)。

## 0. 先試這三招

1. **在波浪線上按右鍵**：選單最上方是「修正 E301：lop -> loop (undefined branch target)」這類項目（只修這一個），以及「修正所有可確定修正的問題」。
   - 編輯器右上角的提示：**綠框**＝已沒有錯誤，例如「已沒有任何問題：程式可以執行或開始除錯。」；**黃框**＝修了一部分；**紅框**＝沒有可確定的修法，內容沒動。
   - 結尾有“請檢查結果”的項目（例如「修正 E104：label s -> s_2 (it was defined twice; jumps to s still go to the first)（請檢查結果）」），是很可能正確的猜測，修完請看一下；灰色的「E305 沒有可自動修正的方法：…」要自己改。
   - 每次修正是一個復原步驟，Ctrl+Z 撤回。修好一個之後可能才出現下一個錯誤，再按右鍵即可。
2. **自動除錯**：「除錯 > 自動除錯」（Ctrl+Shift+D）打開「自動除錯」面板：
   - 「找出並修復」：修好有把握的問題，再在獨立的模擬器裡全速跑一段，列出執行時才看得到的問題（fault、結果槽 overrun、卡在迴圈、I2C 裝置沒回應…）。
   - 「只看不改」：一樣的分析，不改任何東西。
   - 清單裡「已修復（請確認）」是猜測，請確認值；每一列的「除錯到這裡」從週期 0 跑到那個問題發生時停住（要先開始除錯）。
   - 勾選「每次建置成功後自動檢查（不修改）」，每次建置成功就自動看一次。
   - 能修哪些、修不了哪些：[AUTO_DEBUG.md](AUTO_DEBUG.md)。
3. **查代碼**：命令列 `asmc --explain E202` 印出意思、v31 名稱與修法；`asmc --list-codes` 列出全部。

## 1. 建置錯誤與警告（「問題」面板）

錯誤（E）會讓建置失敗，**什麼檔案都不寫**；警告（W）不擋建置，但通常代表程式有問題。在「問題」面板按兩下一列跳到那一行。“自動”欄打 ✓ 的可以用第 0 節的右鍵修正（✓? 表示修完要確認）。

| 看到 | 原因 | 怎麼修 | 自動 |
|---|---|---|---|
| E101 `unknown instruction 'MVO'` | 指令或指示詞拼錯（指示詞以 `.` 開頭） | 照 [ASM_SYNTAX.md](ASM_SYNTAX.md) 改 | ✓ |
| E102，訊息直接寫出正確格式，例如 `EXEC_CSR WRITE8 csr, imm8` | 運算元格式錯 | 照訊息的格式改 | |
| E103 `undefined symbol 'LIMT'` | 名稱沒定義或拼錯；忘了 `.include "defs.inc"` 也會這樣 | 用 `.equ`／`.csr`／`.service`／`.const` 先定義，或補上 `.include` | ✓ |
| E104 `label 'start' is already defined` | 同一個 sequencer 裡標籤重複 | 改掉其中一個 | ✓? |
| E105 指令出現在 `.main`／`.peri` 之前；`'.org' is not supported` | v31 的 PC 從 0 開始、配置固定 | 每段程式以 `.main` 或 `.peri` 開頭；刪掉 `.org` | ✓? |
| E106 `cannot include 'defs.inc'` | include 的檔案不在搜尋路徑裡 | 專案檔加 `include_dir = ../common`；命令列加 `-I ../common` | |
| E201 `... is out of range (...)` | 數字超出欄位範圍（立即值 -128..255、移位 1..8、service id 1..15、CSR 位址 12 位元…） | 用訊息給的範圍內的值 | ✓? |
| E202 `MAIN_CONST_POOL can only be moved to MAIN_SCRATCHPAD` | 常數直接 MOV 進 ALU | 先 `MOV CONST(...) -> MAIN_SCRATCHPAD[..]`，再搬到 `ALU_OPA`／`ALU_OPB` | ✓ |
| E202 `MAIN_CSR_DATA_BUF cannot be a MOV destination` | v24 寫法：MOV 寫 csrbuf | 改寫到 scratchpad；整個 v24 程式用 [升級工具](UPGRADE_FROM_V24.md) | |
| E202 `MOV between overlapping ranges of one region is illegal` | 同一區域內來源與目的重疊 | 改用不重疊的範圍，或經另一個區域 | |
| E204 `EXEC_CSR WRITE_BUF no longer exists` | v24 寫法 | 改成 `WRITE_SP`，`ptr` 指向 scratchpad 裡的資料（[從 v24 升級](UPGRADE_FROM_V24.md)） | ✓? 只改名 |
| E205 `unknown branch condition` | 條件名稱拼錯或不存在 | 用指令速查（F1）裡的條件名稱 | ✓ |
| E301 `undefined label 'lop'` | 分支目標不存在 | 補標籤或改正拼字 | ✓ |
| E303 程式可能跑出結尾 | 最後一道不是無條件跳躍 | 結尾加 `JMP`（停機用“跳到自己”：`done: JMP done`） | ✓ |
| E305 `recursive CALL of 'a'` | 呼叫圖有環：深度與 WCET 無法有上界 | 把遞迴改成迴圈 | |
| E307 `EXEC_PUB is a Peri instruction` | 指令放錯 sequencer | 移到 `.peri`（Main 與 Peri 的指令集不同） | |
| E309 `DeviceMap[3] is not defined (use .devmap)` | `EXEC_XFER` 用了沒定義的裝置 | 加 `.devmap`，或用硬體描述產生（[第 5 章](../guide/chapters/05_virtual_i2c.md)） | |
| E310 分支目標大於 255 | 描述子的目標只有 8 位元，不會截斷 | 把標籤移到前 256 byte 內，或重排程式 | |
| E315 `never reaches a BR.ERET`／向量標籤不存在 | 事件 handler 沒有以 `BR.ERET` 結束 | handler 放在主迴圈的 `JMP` 後面，每條出路都以 `BR.ERET` 結束 | |
| W402 `unreachable instruction` | 永遠執行不到 | 刪掉，或修正前面的分支 | |
| W501 `ALU_OPA`／`ALU_OPB` 沒在每條路徑上載入 | ALU 運算前少了 MOV | 運算前把 2 byte 的值搬進兩個運算元 | ✓? |
| W502 `... is read here, but ... not written on every path` | 讀了沒寫過的位元組 | 先寫入，或用 `.assume` 宣告 | ✓? |
| W505 結果槽沒檢查就取用 | 沒先測 `PERI_RESULT_VALID` | 先 `BR.COND PERI_RESULT_VALID` 再取，而且只取一次 | |
| W513 事件回應時間沒有上界 | 前景迴圈沒有帶 `safe` 的分支 | 要回應事件時，在每個前景迴圈的一般 `BR.COND` 加 `safe` | |

**警告太多**：先逐一看 `asmc --explain` 的修法。確定沒問題的代碼可以隱藏：「工具 > 設定」的「目前專案」頁，「隱藏的警告」。暫時不看資料流警告：「建置 > 資料流檢查」選 off（會先確認）。反過來，「警告視為錯誤」讓警告也擋住建置。

→ 詳見 [第 11 章 11.1～11.3](../guide/chapters/11_troubleshooting.md)、[第 2 章 2.6](../guide/chapters/02_first_project.md)。

## 2. 模擬器停下來（fault）與執行時的問題

fault 表示指令本身沒錯，但**執行當下**的狀態不允許。IDE 裡：「狀態」面板的 Main（或 Peri）狀態變成「錯誤（FAULT）」，下一列「錯誤」是 fault 碼；「問題」面板多一列類別「執行錯誤」。命令列：`stopped: fault at cycle N - Main fault at pc 18: fault_slot_not_valid (...)`。預設只停發生 fault 的那個 sequencer。

| 看到 | 原因 | 怎麼修 |
|---|---|---|
| `fault_slot_not_valid` | 從空的結果槽取資料（Peri 還沒發佈或已被取走）；組譯時的 W505 就是預告 | 取用前先 `BR.COND PERI_RESULT_VALID` 等它有效 |
| `fault_csrbuf_invalid` | 讀了 `MAIN_CSR_DATA_BUF` 裡沒被成功的 `EXEC_CSR READ` 寫過的位元組（W502 預告） | 先 `READ8`／`READ_BUF` 再讀 |
| `fault_csr_unmapped` `CSR 2032 is not defined` | 寫了環境檔沒定義的 CSR，而環境檔設了 `unmapped_csr = fault` | 在環境檔或硬體描述定義這個 CSR，或改正位址 |
| `fault_bad_eret_context` | 不在 handler 裡執行了 `BR.ERET` | 只從 `.vector` 進 handler；一般流程不要走到 `BR.ERET` |
| `fault_branch_target`、`fault_pc_out_of_code` | 跳到或跑出程式碼範圍 | 通常是燒錄檔壞了（第 4 節）或用了錯的映像 |
| 「狀態」面板顯示「已停止（在跳到自己的指令上空轉）」 | 這不是錯誤：程式跑到“跳到自己”的 `JMP` 停住了 | — |

- 修好之後想從同一個 PC 重試：「狀態」面板的「清除 Main 錯誤」／「清除 Peri 錯誤」。
- **按 F5 之後很久都沒到中斷點**：除錯工具列「速度：」預設每秒 1000 週期，選「全速」（Ctrl+Alt+Up 加快）。
- **時間軸說只跑了幾條指令**（例如「Main：11 條指令，Peri：0 條指令；停在週期 100000」）：沒在除錯時，時間軸只跑到“週期上限”，而每道指令都要先從 I2C EEPROM 讀出（數千週期）。把週期上限調大，或把參數 `fetch.read_mode` 改成 `instant`。
- **點 Decoder 方塊沒反應**，狀態列說「請先開始除錯，才看得到 Main decoder 在哪一行」：先按 F5。
- **狀態列「參數：1 項已更改」，但沒改過**：專案沒有 `.simparams` 時沿用上一個專案的參數。在「所有參數…」視窗按「全部還原」，或「另存為...」存成這個專案的參數檔。
- **自動除錯說結果槽 overrun**：Peri 在 Main 取走上一筆之前又發佈，前一筆遺失。讓 Main 更快取用，或讓 Peri 等。

→ 詳見 [第 11 章 11.4、11.6](../guide/chapters/11_troubleshooting.md)、[第 7 章](../guide/chapters/07_simulator_isatop.md)。

## 3. 硬體描述與 Edge 轉接器

接真實 sensor 的功能**只有 Windows 版**，而且除了下面註明的情況外**還沒有接硬體實測**；詳細步驟見 [第 6 章](../guide/chapters/06_real_i2c.md)。要分辨是接線／驅動的問題還是 IDE 的問題：先用發佈資料夾裡的命令列工具 `acide_hwcheck list`（列出這台電腦看得到的轉接器）與 `acide_hwcheck scan`，它也看不到就查接線、驅動與 DLL；做法見第 6 章“實機驗證與診斷”一節。

| 看到 | 原因 | 怎麼修 |
|---|---|---|
| 狀態列「USB-I2C：0」，提示「沒有插上 USB-I2C 轉接器。」；硬體設計器的「轉接器（本機）」顯示「CH341 #0（未插上）」 | 沒插好、驅動沒裝、模組不在 I2C 模式（Windows 裝置管理員要看到 1A86:5512，不是 COM port）；或在 Linux 上執行 | 裝好廠商驅動（CH341 是 WCH 的 CH341PAR）並插上。設定「監看 USB-I2C 轉接器插拔」關掉時清單不會自己更新：點狀態列的「USB-I2C：0」重新尋找 |
| F5 後跳出「連線失敗」，問「要讓這些裝置改用虛擬 I2C 模組繼續模擬嗎？」 | 轉接器沒插、index 不對、廠商 DLL 不在 exe 旁邊（`CH341DLLA64.DLL was not found: ...`）、或中途 USB 錯誤 | 「改用虛擬 I2C 模組」繼續這次模擬（卡片變琥珀色），或「停止模擬」去檢查接線；在硬體設計器的「裝置資料來源」頁按「測試連線」 |
| 讀到的值全是 0xFF，卻沒有任何錯誤；卡片提示「這條連線無法偵測 NACK（CH341）：沒接上的 sensor 會讀到 0xFF。」 | CH341 天生**不回報 NACK**：沒接上或位址錯時讀到 0xFF | 檢查接線、3.3 V、位址；先讀識別暫存器（例如 MPU6050 的 WHO_AM_I 0x75 應為 0x68）。要測 NACK 路徑，改用虛擬 I2C 模組的錯誤注入（[第 5 章 5.8](../guide/chapters/05_virtual_i2c.md)） |
| 除錯中拔掉轉接器：卡片變紅「CH341 #0（已拔除）」，輸出面板「[adapters] CH341 #0 已拔除」 | 這次除錯中下一筆交易會失敗（跳出「連線失敗」） | 插回去**不會**在這次除錯中自動接回：Shift+F5 停止，再按 F5 |
| 卡片標題寫「（硬體已變更：重新開始 Debug 才會套用）」 | 除錯中改了硬體描述，執行中的模擬器還是舊設定 | Shift+F5 停止，再按 F5 |
| 除錯中插上新的轉接器，卻沒有詢問要不要掃描 | 除錯中不會改硬體描述 | 停止除錯後提示列才出現（「掃描並加入裝置」） |
| `asmsim --replay` 停下：`replay mismatch: ...`（結束碼 3） | 程式送出的交易和錄製不同，或錄製用完了（已用 `asmsim` 實測） | 程式改過就重新錄製；或 `--replay-mismatch virtual`（硬體描述 `on_mismatch=virtual`） |
| `asmhw gen` 覆蓋了手寫的定義檔 | 沒給 `-o` 時寫到描述裡 `include_file`／`env_file` 指定的檔案 | `asmhw gen` 加 `-o 前綴`；被覆蓋的檔案從版本控制還原 |

## 4. EEPROM 燒錄檔

IDE 不直接燒錄晶片：用「建置 > 產生 EEPROM 燒錄檔…」寫出 `.eeprom.bin`／`.eeprom.hex`，再用你的燒錄器燒。

| 看到 | 原因 | 怎麼修 |
|---|---|---|
| 「建置 > 驗證 EEPROM 燒錄檔…」顯示「✘ 燒錄檔和程式不一致：86 byte 中有 1 byte 不同，1 條指令解出的內容不一樣。」 | 燒錄錯、讀回錯、或拿錯檔案 | 重新產生燒錄檔再燒；命令列 `asmsim 原始碼.asm --verify-eeprom 燒錄檔.eeprom.bin` |
| 反組譯（「建置 > 反組譯 EEPROM 燒錄檔…」或 `asmdis --check`）列出 D201／D205 | D201：位元組寫不成任何合法指令；D205：編碼合法但違反規格 | 同上：燒錄內容壞了。有 D201 時反組譯結果**不能**保證組回同一份燒錄檔 |
| 「無法讀取對照表 `x.eeprom.json`：沒有它就不知道各區域在哪裡（asmc --eeprom 和建置都會把它寫在燒錄檔旁邊）。」 | 燒錄檔旁邊少了 `.eeprom.json` | 把建置寫出的 `.eeprom.json` 放回燒錄檔旁邊 |
| `asmdis --check` 說 `OK`，程式結果卻不對 | 例如常數池的某個位元組被改了：每個位元組仍然“合法” | 和**原始程式**比對才抓得到：`--verify-eeprom`（見上） |
| 「程式放不進 EEPROM：…」 | 程式比 profile 的 `eeprom_capacity` 大 | 縮小程式，或在 profile 填硬體實際的容量 |
| 「還沒有建置：請先建置程式。」／「程式有錯誤：修正後再建置。」 | 燒錄檔來自最新一次成功的建置 | 先按 F7 並修好錯誤 |
| 只給燒錄檔執行時：`... no addr, and the program defines no .csr named 'POLL_MASK'` | 環境檔用名稱指定 CSR，燒錄檔裡沒有名稱 | 連原始碼一起給：`asmsim 原始碼.asm --eeprom 燒錄檔.eeprom.bin --env ...` |

→ 詳見 [第 8 章 8.4](../guide/chapters/08_advanced.md)、[第 11 章 11.4](../guide/chapters/11_troubleshooting.md)、[EEPROM.md](EEPROM.md)。

## 5. 命令列的結束碼與常見訊息

| 結束碼 | 意思 |
|---|---|
| 0 | 成功 |
| 1 | 內容有問題：組譯錯誤、情境腳本 `FAIL`、fault、燒錄檔比對不符、`asmdis --check` 失敗；`--upgrade-v24` 還有 TODO 或組譯錯誤 |
| 2 | 用法或檔案讀寫錯誤：選項或參數錯、檔案不存在、寫不進輸出檔 |
| 3 | 只有 `asmsim`：重播的裝置收到錄製裡沒有的交易 |

| 看到 | 原因 | 怎麼修 |
|---|---|---|
| `error E106: cannot include 'defs.inc'`（在範例資料夾執行時） | 範例的 `defs.inc` 在 `sample/common/`，IDE 的專案檔設好了，命令列要自己給 | 加 `-I ../common`（`asmc`、`asmsim` 都一樣） |
| `asmc: cannot write out/hello.main.bin: ...`（結束碼 2） | 沒有寫入權限（RPM 安裝的 `sample`、`C:\Program Files`…），或路徑上有同名的**檔案** | 範例先複製到自己的資料夾；`-o` 指到可寫的位置。資料夾不存在不是原因：工具會自己建立 |
| `asmsim: cannot read nofile.asm` | 檔名或目前資料夾不對 | 檢查路徑 |
| `unknown parameter 'latency.foo' (asmsim --list-params lists them)`、`... is outside 0..100000` | 參數名稱打錯或超出範圍 | `asmsim --list-params` 查正確的名稱與範圍 |

→ 詳見 [第 10 章](../guide/chapters/10_cli.md)、[第 11 章 11.5](../guide/chapters/11_troubleshooting.md)。

## 6. 安裝與 IDE 本身

| 看到 | 原因 | 怎麼修 |
|---|---|---|
| Windows 開 IDE 時說缺 `msvcp140.dll`、`vcruntime140.dll` | 只複製了 exe，或發佈資料夾少了 DLL | 重新複製**整個**發佈資料夾 |
| 歡迎頁顯示「在 IDE 旁邊找不到範例專案（名為 "sample" 的資料夾）。」或「在 IDE 旁邊找不到文件（名為 "docs" 的資料夾）。」 | `sample\`、`docs\` 沒有跟著 exe | 整個資料夾一起複製（IDE 從 exe 所在的資料夾往上找最多 5 層） |
| `.simparams` 裡手寫的 `;` 註解存檔後不見了 | IDE 存檔時依介面語言重寫註解 | 說明寫在 `KEY.note = ...`，它會保留 |
| Rocky Linux：`ldd` 說找不到 Qt 函式庫 | `ldd` 誤判，實際執行正常 | 不用處理；請用 RPM 安裝 |

→ 詳見 [第 0 章](../guide/chapters/00_install.md)、[第 11 章 11.6](../guide/chapters/11_troubleshooting.md)。
