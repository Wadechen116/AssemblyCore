# 第 2 章 第一個專案（手敲代碼）

本章從零開始：用新專案精靈建立專案、親手輸入一段 Main 程式、建置、看懂錯誤並用快速修正修好、使用補完／說明／重新命名，最後用除錯器單步執行、設中斷點、觀察暫存器與記憶體。

**起始狀態**：IDE 剛安裝好、從來沒執行過（沒有 `settings.ini`，見第 0 章 0.5），介面語言為繁體中文。

本章要輸入的每個檔案都完整列在本章裡，只看手冊就能做完。做好的專案也放在 `guide/example_ch2/`（`first_sum.acproj`、`main.asm`，以及用命令列工具產生的 `out/`），可以拿來對照；`guide/` 隨安裝提供：Windows 在發佈資料夾的 `guide\`，Rocky Linux 的 RPM 在 `/usr/lib64/assemblycore-ide/guide/`（唯讀，要改請先複製出來）。

## 2.1 我們要寫的程式

程式把 1 + 2 + 3 + 4 加起來（結果 10 = 0x0A），寫進一個 CSR，然後停住。用到的觀念：

- 常數不能直接進 ALU，要先 `MOV CONST(...)` 到 `MAIN_SCRATCHPAD`（暫存區），再搬到 `ALU_OPA`／`ALU_OPB`（規格 v31 5.1）。
- `ALU ADD` 的結果在 `ALU_OUT`，要再 `MOV` 回暫存區。
- `ALU CMP.EQ` 比較相等，`BR.COND ALU_CMP_TRUE, 標籤` 在相等時跳。
- `EXEC_CSR WRITE_SP csr, len=2, ptr=0` 把暫存區 [0..1] 寫到 CSR 與下一個 CSR。
- 「跳到自己」的 `JMP` 表示程式結束（Main 停住）。

完整程式（`main.asm`，共 31 行，下文的行號都以此為準）：

```asm
; first_sum - 第 2 章的手敲範例（只有 Main）
; 把 1 + 2 + 3 + 4 加起來（結果 10），寫進 CSR RESULT，然後停住。

.csr CTRL   = 0x010                    ; 範例 CSR 位址：實際請用晶片 CSR 表的位址
.csr RESULT = 0x120

.main
start:
    EXEC_CSR WRITE8 CTRL, 0x01                   ; 一個位元組的 CSR 寫入
    MOV CONST(0, 2) -> MAIN_SCRATCHPAD[0..1]     ; sum = 0
    MOV CONST(1, 2) -> MAIN_SCRATCHPAD[2..3]     ; i   = 1
    MOV CONST(1, 2) -> MAIN_SCRATCHPAD[4..5]     ; one = 1
    MOV CONST(5, 2) -> MAIN_SCRATCHPAD[6..7]     ; end = 5（i 到 5 就停）
loop:
    MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA
    MOV MAIN_SCRATCHPAD[2..3] -> ALU_OPB
    ALU ADD unsigned
    MOV ALU_OUT[0..1] -> MAIN_SCRATCHPAD[0..1]   ; sum = sum + i
    MOV MAIN_SCRATCHPAD[2..3] -> ALU_OPA
    MOV MAIN_SCRATCHPAD[4..5] -> ALU_OPB
    ALU ADD unsigned
    MOV ALU_OUT[0..1] -> MAIN_SCRATCHPAD[2..3]   ; i = i + 1
    MOV MAIN_SCRATCHPAD[2..3] -> ALU_OPA
    MOV MAIN_SCRATCHPAD[6..7] -> ALU_OPB
    ALU CMP.EQ unsigned                          ; i == end ?
    BR.COND ALU_CMP_TRUE, finish
    JMP loop
finish:
    EXEC_CSR WRITE_SP RESULT, len=2, ptr=0       ; CSR[RESULT..RESULT+1] = sum（小端）
done:
    JMP done                                     ; 跳到自己 = 程式結束（Main 停住）
```

幾個重要的行號：第 9 行 `EXEC_CSR WRITE8`（第一道指令）、第 14 行 `loop:`、第 27 行 `JMP loop`、第 29 行 `EXEC_CSR WRITE_SP`、第 31 行 `JMP done`。

## 2.2 用新專案精靈建立專案

1. 啟動 IDE。
   → 中央是「歡迎」頁（第 0 章 0.3）。「最近的專案」顯示「還沒有最近的專案」。
2. 在歡迎頁按 **新增專案...**（New Project...）。（也可以用選單「檔案 > 新增專案(N)…」或 Ctrl+Shift+N，結果相同。）
   → 開啟「新增專案」對話框，第 1 頁標題 **起點**（Start from），副標「選擇一個範本，或複製一個範例專案。」
   → 清單分兩組（粗體標題不能選）：
     - **範本**（Templates）：**最小程式**（Minimal program）、**Peri 讀取、Main 使用**（Peri reads, Main uses）、**硬體事件與 handler**（Events and handlers）
     - **範例專案**（Sample projects）：`01 hello csr`、`02 imu gyro` … （`sample` 資料夾裡每個 `.acproj` 一項，依名稱排序）
   → 第一項「最小程式」已被選取，清單下方顯示它的說明：「只有 Main：幾個 CSR 寫入、一個 ALU 迴圈、停機。能建置的最小專案。」
3. 三個範本的差別（選取任一項，下方說明就會換）：

   | 範本 | 說明（畫面上的文字） | 建立的檔案 |
   |---|---|---|
   | 最小程式 | 只有 Main：幾個 CSR 寫入、一個 ALU 迴圈、停機。能建置的最小專案。 | `<名稱>.acproj`、`main.asm` |
   | Peri 讀取、Main 使用 | Peri 讀感測器並發佈數值；Main 取用後處理。 | 同上 |
   | 硬體事件與 handler | .vector 表、safe 分支、事件 handler，以及用 BR.ERET 回到程式。 | 同上 |
   | （任一範例專案） | 該範例 README 的第一段 | 範例資料夾裡的所有檔案（不含 `out*` 資料夾與 `.bak`）；範例的 `include_dir = ../common` 會把 `common` 一起複製進新專案並改成 `include_dir = common` |

   保持選取 **最小程式**。
4. 按 **下一個(N) ＞**（Next >）。
   → 第 2 頁標題 **名稱與位置**（Name and location），副標「專案會在位置底下建立一個以這個名稱命名的新資料夾。」
   → **專案名稱：** 已自動填入 `minimal`（範本的代號）。
   → **位置：** 是空的（因為沒有任何最近的專案；有最近的專案時，會預先填入最近一個專案的上一層資料夾）。下方灰字「請選擇專案要放的資料夾」。
5. 把 **專案名稱** 改成 `first_sum`。
   → 名稱只能用英文字母、數字、`_`、`-`、`.`，且不能以 `.` 開頭；不合規則時，按「下一個(N) ＞」會顯示紅字「A project name may use only letters, digits, '_', '-' and '.', and must not start with '.'.」並停在這一頁。
6. 在 **位置** 輸入你要放專案的資料夾，本章用 `D:\acwork`（或按 **瀏覽...** 選一個資料夾）。資料夾不存在也可以，建立時會一起建立。以下畫面與文字中的 `D:/acwork` 都換成你的資料夾。
   → 灰字提示消失，下方顯示「專案資料夾會是：D:/acwork/first_sum」（IDE 內部一律用 `/`）。
7. 按 **下一個(N) ＞**。
   → 如果 `D:\acwork\first_sum` 已經存在且不是空資料夾，會顯示紅字「The folder 'D:/acwork/first_sum' exists and is not empty.」並停在這一頁；換一個名稱或位置即可。
   → 正常時進入第 3 頁 **摘要**（Summary），副標「按「建立」才會寫入這些檔案，在那之前什麼都不會寫。」，內容：

   ```
   資料夾：D:/acwork/first_sum
   專案檔：D:/acwork/first_sum/first_sum.acproj
   檔案（2 個）：
   ```

   下方方框列出 `D:/acwork/first_sum/first_sum.acproj` 與 `D:/acwork/first_sum/main.asm`。
8. 按 **建立**（Create）。
   → 寫入兩個檔案，另外建立 `D:\acwork\first_sum\.acide\drafts\`（當機復原草稿用，第 8 章）。
   → 對話框關閉，專案自動開啟：
     - 視窗標題變成 `first_sum - AssemblyCoreIDE`。
     - 歡迎頁關閉；中央開啟分頁 `main.asm`，內容是「最小程式」範本（第一行是 `; first_sum - a minimal AssemblyCore program (Main only)`）。
     - 左側「專案」面板顯示專案的檔案。
     - 「輸出」面板記錄「已開啟專案 D:/acwork/first_sum/first_sum.acproj」。
     - 約 0.3 秒後背景建置完成：狀態列右側變成「成功 - N 毫秒」，「問題」面板最下方顯示「0 個錯誤、0 個警告」。

![新專案精靈第 1 頁：選了「最小程式」，下方是它的說明](figures/ch2_wizard_start_from.png)

![新專案精靈第 3 頁（摘要）：位置是 D:/acwork 時](figures/ch2_wizard_summary.png)

## 2.3 專案檔 `.acproj`

用記事本打開 `D:\acwork\first_sum\first_sum.acproj`，內容是：

```
# AssemblyCoreIDE project
name = first_sum
source = main.asm
call_model = inline
dataflow = warn
output_dir = out
```

這是純文字檔，一行一個 `key = value`，`#` 開頭是註解。IDE 認得的 key：

| key | 意思 | 預設／說明 |
|---|---|---|
| `name` | 專案名稱；也是輸出檔的檔名前綴 | |
| `source` | 原始碼檔（相對於專案檔），可多行；**依這個順序組譯** | |
| `include_dir` | `.include` 的搜尋資料夾，可多行 | |
| `profile` | 目標 profile 檔 | 沒寫＝內建的規劃用 profile |
| `environment` | 模擬器的環境檔（CSR 行為、I2C 裝置…） | |
| `hardware` | 硬體描述 `.achw` | |
| `simparams` | 模擬器硬體參數檔 `.simparams` | |
| `blocks` | 積木程式 `.acblk`，可多行（舊版寫 `block`，仍可讀） | |
| `scenario` | 情境腳本 `.scn`，可多行 | |
| `call_model` | `inline` 或 `softret` | `inline` |
| `dataflow` | `off`、`warn`、`error` | `warn` |
| `suppress` | 要隱藏的警告代碼，一行一個 | |
| `wcet` | WCET 查詢，可多行 | |
| `werror` | `1` = 警告視為錯誤 | 不寫＝0 |
| `output_dir` | 輸出資料夾（相對於專案檔） | `out` |
| `output_prefix` | 輸出檔名前綴（不寫就用 `name`） | |
| `debug_eeprom` | 除錯時 Decoder 取指令用的燒錄檔 | |

其他不認得的 key 會原樣保留（例如範例裡的 `sample_expect`）。`call_model`、`dataflow`、`werror`、`suppress`、`output_dir` 也可以在「工具 > 設定 > 目前專案」修改（第 8 章）。

## 2.4 手敲程式

1. 點分頁 `main.asm`，按 Ctrl+A 全選，再按 Delete。
   → 編輯器變成空白；分頁標題變成 `main.asm *`，視窗標題變成 `first_sum - AssemblyCoreIDE *`（`*` 表示有未存檔的修改）。
   → 0.3 秒後背景建置：空檔沒有程式碼，狀態列與「問題」面板會出現錯誤或警告，這是暫時的，不用理會。
2. 照 2.1 的程式一行一行輸入。輸入時注意：
   - 在 `start:`、`loop:` 這種「標籤:」行按 Enter，下一行會自動縮排 4 格；其他行按 Enter，下一行沿用上一行的縮排。縮排多少都不影響組譯。
   - 輸入指令或空格、逗號時，可能自動跳出補完清單；不需要時按 Esc 關閉，或繼續打字。
   - 停止打字 0.3 秒後就會在背景建置；還沒打完時出現的波浪線不用理會。
   - 註解（`;` 之後）可以打中文，也可以省略。
3. 輸入完成後，看狀態列與「問題」面板。
   → 狀態列右側：「成功 - N 毫秒」；「問題」面板：「0 個錯誤、0 個警告」；編輯器沒有任何波浪線。
   → 如果有波浪線，對照 2.1 檢查拼字；或用 2.6 的快速修正。
4. 按 Ctrl+S（檔案 > 儲存）。
   → 分頁標題回到 `main.asm`，視窗標題的 ` *` 消失。

## 2.5 建置（F7）與輸出檔

**建置什麼時候發生：**

- **背景建置**：每次修改文字、或專案設定改變時，等你停止打字 `build.debounceMs` 毫秒（預設 300，可在設定中改，第 8 章）後自動建置。它只更新波浪線、「問題」「組譯清單」「大綱」「建置摘要」與狀態列，**不寫任何檔案**。
- **F7（建置 > 建置(B)）**：先儲存所有檔案，再建置；成功時把輸出檔寫到 `output_dir`。

1. 按 F7。
   → 狀態列短暫顯示「建置中…」，接著「成功 - N 毫秒」。
   → 「輸出」面板（如果被別的分頁蓋住，點下方的「輸出」分頁）新增：

   ```
   建置成功：0 個錯誤、0 個警告
     已寫出 D:/acwork/first_sum/out/first_sum.main.bin
     已寫出 D:/acwork/first_sum/out/first_sum.main.layout.json
     已寫出 D:/acwork/first_sum/out/first_sum.main.hex
     已寫出 D:/acwork/first_sum/out/first_sum.eeprom.bin
     已寫出 D:/acwork/first_sum/out/first_sum.eeprom.hex
     已寫出 D:/acwork/first_sum/out/first_sum.eeprom.json
     已寫出 D:/acwork/first_sum/out/first_sum.eeprom.sym
     已寫出 D:/acwork/first_sum/out/first_sum.lst
     已寫出 D:/acwork/first_sum/out/first_sum.map
     已寫出 D:/acwork/first_sum/out/first_sum.dbg.json
     已寫出 D:/acwork/first_sum/out/first_sum.sram.hex
     已寫出 D:/acwork/first_sum/out/first_sum.boot.json
     已寫出 D:/acwork/first_sum/out/first_sum.memory.json
     已寫出 D:/acwork/first_sum/out/first_sum.sections.json
     已寫出 D:/acwork/first_sum/out/first_sum.descriptors.json
     已寫出 D:/acwork/first_sum/out/first_sum.services.json
     已寫出 D:/acwork/first_sum/out/first_sum.events.json
     已寫出 D:/acwork/first_sum/out/first_sum.validation.json
     已寫出 D:/acwork/first_sum/out/first_sum.manifest.json
   ```

   → 共 19 個檔案。這個程式只有 Main，所以沒有 `.peri.*`。
2. 輸出檔的用途：

   | 檔案 | 內容 |
   |---|---|
   | `.main.bin` ＋ `.main.layout.json` | Main 的邏輯映像與它的 ImageLayout（六個偏移）；兩者要放在一起 |
   | `.main.hex` | 邏輯映像的 Intel HEX |
   | `.eeprom.bin`／`.eeprom.hex`／`.eeprom.json`／`.eeprom.sym` | 燒錄檔（燒進 I2C EEPROM 的內容）、它的 Intel HEX、各區域位址對照表、名稱表（第 8 章） |
   | `.lst` | 組譯清單（位址、位元組、週期、原始碼行） |
   | `.map` | 區段、表格用量、程序、符號、WCET |
   | `.dbg.json` | 除錯資訊 |
   | `.sram.hex`、`.boot.json`、`.memory.json`、`.sections.json`、`.descriptors.json`、`.services.json`、`.events.json`、`.validation.json`、`.manifest.json` | 規格 v31 的產物：SRAM word、開機載入計畫、配置證明、區段／描述子／服務／事件對照、驗證報告、建置清單 |

3. 打開「組譯清單」面板（右側；被蓋住時從「檢視 > 組譯清單」打開）。
   → 每道指令一列。例如 PC `000` 位元組 `00 01` 週期 3，指令 `EXEC_CSR WRITE8 CTRL, 0x01`，行 9；PC `011` 位元組 `40` 是第 26 行的 `BR.COND`。（`.lst` 檔裡的位址是 4 位數 `0000`，面板只顯示 3 位數。）

### 2.5.1 用命令列工具對照（可選）

IDE 與命令列工具用同一個引擎。在專案資料夾開命令提示字元（先照 0.1.4 把發佈資料夾加入 PATH；Rocky Linux 不必設定），執行下面的指令可以得到與 F7 同名的 19 個檔案，其中 15 個與 F7 寫出的逐 byte 相同；另外 4 個 JSON 不完全一樣：`.dbg.json`、`.descriptors.json`、`.manifest.json` 裡的原始檔名，F7 寫完整路徑、命令列寫相對路徑（`main.asm`）；`.dbg.json` 與 `.validation.json` 另外多了 IDE 目前模擬器參數的取指資訊（每道指令的取指週期、`fetch.*` 參數的確認提醒）。以下是在本手冊的 `guide/example_ch2` 實際執行的結果：

<!-- check: cmd session=ch2 copy=guide/example_ch2 cd=guide/example_ch2 rc=0 -->
```
asmc -o out/first_sum --list --map --dbg --hex --artifacts --eeprom main.asm
```
```
Main: code 22 bytes, image 86 bytes -> out/first_sum.main.bin
note: 10 profile group(s) are unconfirmed planning values, so the images and timing are planning-only (asmc --profile-gaps)
EEPROM: 86 bytes -> out/first_sum.eeprom.bin (main.code @0x0000 24, main.desc @0x0018 56, main.const @0x0050 6, peri.code @0x0056 0, peri.desc @0x0056 0, peri.devmap @0x0056 0)
readiness: L0 structural (asmc --readiness)
```

`--summary` 印出建置摘要（與 IDE 的「建置摘要」面板相同的數字）：

<!-- check: cmd session=ch2 rc=0 -->
```
asmc -o out/first_sum --list --map --dbg --summary main.asm
```
```
build summary (profile planning-default)
  result: built, 0 error(s), 0 warning(s)
  readiness: L0, 12 item(s) missing for L2 (asmc --readiness)

sizes
  Main image                              86 / 2048    bytes     4%  ok    (main_capacity_bytes)
  Main code                               22 / 256     bytes     8%  ok    (max_code_bytes)
  Main SRAM window                        22 / 512     words     4%  ok    (main_image_base_word / main_capacity_bytes)
  SRAM (both images)                      22 / 1024    words     2%  ok    (sram_depth_words)
  EEPROM                                  86 / 65536   bytes     0%  ok    (eeprom_capacity)

tables (the fullest first)
  Main MainMoveDesc_32b                   11 / 64      entries  17%  ok    (main_move_depth)
  Main MainBranchDesc_16b                  3 / 64      entries   4%  ok    (main_branch_depth)
  Main MainCsrOneByteDesc_16b              1 / 32      entries   3%  ok    (main_csr1_depth)
  Main MainCsrMultiByteDesc_16b            1 / 32      entries   3%  ok    (main_csrm_depth)
  Main MainAluDesc_8b                      2 / 64      entries   3%  ok    (main_alu_depth)
  Main MAIN_CONST_POOL                     6 / 256     bytes     2%  ok    (const_pool_max)

WCET: none asked (.wcet / --wcet A:B)

calls: model inline, max depth 0, 0 procedure(s)

everything fits
Main: code 22 bytes, image 86 bytes -> out/first_sum.main.bin
```

注意 `MAIN_CONST_POOL` 只用了 6 bytes：程式寫了兩次 `CONST(1, 2)`，相同的常數只放一份。

模擬器跑到 CSR 0x120 等於 10 為止：

<!-- check: cmd session=ch2 rc=0 -->
```
asmsim --until "csr[0x120] == 10" main.asm
```
```
stopped: condition at cycle 433547 - until csr[0x120] == 10
```

跑完整個程式並印出最後狀態（`--dump` 的輸出很長，這裡只列前 9 行，以及用 `findstr`／`grep` 找出的 CSR 行）：

<!-- check: cmd session=ch2 outputs=2 excerpt rc=0 -->
```
asmsim --dump main.asm
```
```
stopped: idle at cycle 440240 - both domains halted or faulted
cycle: 440240
main.pc: 0x0015
main.state: halted  instructions=58
main.scratch:  0A 00 05 00 01 00 05 00 00 00 00 00 00 00 00 00 
                 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 
main.csrbuf:   00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 
                 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 
main.alu: opa=0x0005 opb=0x0005 out=0x00000005
```
```
csr[0x10]: 1
csr[0x120]: 10
csr[0x121]: 0
```

→ 暫存區 [0..1] = `0A 00`（sum = 10，小端），[2..3] = `05 00`（i = 5）；CSR 0x120 = 10、0x121 = 0。

> 週期數為什麼這麼大？模擬器預設照硬體的說明，每道指令執行前都要經 I2C（400 kHz）從 EEPROM 讀出它的位元組，一道指令要 6,000～11,500 個週期（第 7 章 7.1.2；每道指令的取指週期怎麼算見 7.11）。指令本身只要 1～6 個週期。

## 2.6 讀懂錯誤與快速修正

### 2.6.1 拼錯標籤（E301，可自動修正）

1. 把第 27 行 `JMP loop` 改成 `JMP lop`。
   → 0.3 秒後：`lop` 底下出現紅色波浪線；狀態列右側「1 個錯誤、0 個警告」。
   → 「問題」面板出現一列：類別「建置」、代碼 `E301`、訊息 `undefined label 'lop'`、檔案 `main.asm`、行 `27`；最下方「1 個錯誤、0 個警告」。
2. 把滑鼠停在 `lop` 上。
   → 提示框顯示錯誤訊息。
3. 在 `lop` 上按滑鼠右鍵。
   → 選單最上方是 **修正 E301：lop -> loop (undefined branch target)**，下一項是 **修正所有可確定修正的問題**，接著分隔線與一般的編輯項目，最下面是「跳到定義」「尋找所有參照」「重新命名符號」。
4. 點 **修正 E301：lop -> loop (undefined branch target)**。
   → 第 27 行變回 `JMP loop`，波浪線消失。
   → 編輯器右上角出現綠框提示「已修正 1 個問題。已沒有任何問題：程式可以執行或開始除錯。」（幾秒後自動消失，點一下也會關閉）。
   → 「輸出」面板新增「已修正 E301，第 27 行：lop -> loop (undefined branch target)」與「已沒有任何問題：程式可以執行或開始除錯。」
   → 這次修改是一個復原步驟，Ctrl+Z 可以撤回。
5. 按 Ctrl+S 儲存。

> 能自動修正的只有「只有一種最可能修法」的問題（拼錯的字、超出範圍的數字、少了結尾跳躍…），完整清單見第 8 章。沒有把握的會顯示灰色的「E… 沒有可自動修正的方法：…」。

### 2.6.2 違反規格的寫法（E202）

1. 把第 24 行 `MOV MAIN_SCRATCHPAD[6..7] -> ALU_OPB` 改成 `MOV CONST(5, 2) -> ALU_OPB`。
   → 「問題」面板：代碼 `E202`，行 `24`，訊息
   `MAIN_CONST_POOL can only be moved to MAIN_SCRATCHPAD (spec v31 5.1): load the constant into the scratchpad first, then MOV it on to ALU_OPA / ALU_OPB`
   → 這就是 2.1 說的規則：常數要先進暫存區。
2. 想知道某個代碼的詳細說明，可用命令列 `asmc --explain E202`（實際輸出）：

   <!-- check: run session=ch2 cmd="asmc --explain E202" -->
   ```
   E202: Illegal MOV: wrong region direction, out-of-range bytes, overlapping same-region copy, or a constant not going to the scratchpad (E_CONST_DEST).
     spec v31 name: E_MOV_REGION_OR_RANGE
     how to fix: v31: constants go to MAIN_SCRATCHPAD first, then on to the ALU; MAIN_CSR_DATA_BUF is read-only for MOV; keep ranges inside 32 bytes and non-overlapping.
   ```

3. 把第 24 行改回 `MOV MAIN_SCRATCHPAD[6..7] -> ALU_OPB`，按 Ctrl+S。
   → 「問題」面板回到「0 個錯誤、0 個警告」。

命令列看到的是同樣的訊息（實際輸出，`broken_demo.asm` 是改過第 24 行的副本）：

<!-- check: edit session=ch2 file=broken_demo.asm from=main.asm line=24 text="    MOV CONST(5, 2) -> ALU_OPB" -->
<!-- check: run session=ch2 cmd="asmc -o out/broken_demo broken_demo.asm" rc=1 -->
```
broken_demo.asm:24: error E202: MAIN_CONST_POOL can only be moved to MAIN_SCRATCHPAD (spec v31 5.1): load the constant into the scratchpad first, then MOV it on to ALU_OPA / ALU_OPB
asmc: 'asmc --explain E202' says what a code means and how to fix it (asmc --list-codes lists them all)
asmc: 1 error(s), 0 warning(s); nothing written
```

有錯誤時**不寫任何輸出檔**，F7 的「輸出」面板會顯示「建置失敗：1 個錯誤、0 個警告」與每個錯誤。

### 2.6.3 警告（W502：讀了沒寫過的暫存區）

警告不會擋住建置，但通常代表程式有問題。例如把第 12 行 `MOV CONST(1, 2) -> MAIN_SCRATCHPAD[4..5]` 整行刪掉，組譯器會在原本第 20 行（刪掉後變第 19 行）的 `MOV MAIN_SCRATCHPAD[4..5] -> ALU_OPB` 報（實際輸出）：

<!-- check: edit session=ch2 file=broken_demo.asm from=main.asm delete=12 -->
<!-- check: run session=ch2 cmd="asmc -o out/broken_demo broken_demo.asm" excerpt rc=0 -->
```
broken_demo.asm:19: warning W502: MAIN_SCRATCHPAD[4..5] is read here, but 2 of its bytes are not written on every path (write it first, or declare it with .assume / a profile reset value)
```

在 IDE 裡它是黃色波浪線，「問題」面板代碼 `W502`；狀態列顯示「成功，1 個警告 - N 毫秒」。試完請用 Ctrl+Z 把刪掉的行復原並存檔。

## 2.7 補完、說明、跳轉、重新命名

1. **滑鼠說明**：把滑鼠停在第 29 行的 `WRITE_SP` 上。
   → 提示框顯示：

   ```
   WRITE_SP csr, len=N, ptr=P
   Write MAIN_SCRATCHPAD[ptr..] to consecutive CSR bytes (Main).
   (spec 4.3)
   ```

2. 把滑鼠停在第 29 行的 `RESULT` 上。
   → 提示框顯示 `csr RESULT = 288 (0x120)` 與 `1 use(s); defined at line 5`（288 是 0x120 的十進位）。
3. **跳到定義**：把游標放在第 27 行的 `loop` 上，按 F12（或按住 Ctrl 點它）。
   → 游標跳到第 14 行 `loop:`。
4. **尋找所有參照**：游標在 `loop` 上按 Shift+F12。
   → 下方「參照」面板列出 `loop` 被使用的位置（第 27 行）。
5. **重新命名**：游標放在第 29 行的 `RESULT` 上，按 F2。
   → 對話框標題「重新命名」，文字「RESULT 的新名稱（共 1 處使用）：」，輸入框預填 `RESULT`。
6. 輸入 `RESULT_CSR`，按「確定」。
   → 第 5 行變成 `.csr RESULT_CSR = 0x120`，第 29 行變成 `EXEC_CSR WRITE_SP RESULT_CSR, len=2, ptr=0`；狀態列顯示「已在 1 個檔案中重新命名」。
7. 為了讓後面的步驟與 2.1 一致，把它改回來：游標放在 `RESULT_CSR` 上按 F2，輸入 `RESULT`，按「確定」，再按 Ctrl+S。
8. **補完**：在第 31 行行尾按 End、Enter 開一個新行（新行已自動縮排 4 格），輸入 `EXEC_CSR W`，按 Ctrl+Space。
   → 跳出補完清單，列出以 `W` 開頭、可接在 `EXEC_CSR` 後面的操作，例如 `WRITE8`、`WRITE_SP`；用上下鍵選、Enter 插入，Esc 關閉。
9. 試完把這一行刪掉（Ctrl+Z 或選取後 Delete），按 Ctrl+S。
   → 「問題」面板回到「0 個錯誤、0 個警告」。

## 2.8 除錯

除錯時 IDE 會先建置目前的文字，再在模擬器裡載入。預設的取指方式是「每道指令都從 I2C EEPROM 讀出」，所以每道指令約要數千到一萬多個週期（2.5.1）；而工具列的速度預設是「每秒 1000 週期」，照這個速度整個程式要跑七分鐘以上。所以下面在需要「跑一段」時，先把速度改成「全速」。

### 2.8.1 開始並單步

1. 確認目前分頁是 `main.asm`，按 **F11**（除錯 > 單步進入）。
   → 狀態列「除錯：建置中…」，隨即「除錯：已暫停於週期 0」。
   → 「輸出」面板：「除錯工作階段已開始」。
   → 自動顯示「呼叫堆疊」「中斷點」「監看」「狀態」面板。
   → 除錯工具列下方出現「游標」列：`MAIN ▶ STEP` 顯示 `main.asm:9` 與這一行的指令。
   → 編輯器第 9 行旁邊出現 `◀ MAIN · STEP` 標籤。
   → 「狀態」面板：時間 > 週期 `0`；Main > PC `0x00   main.asm:9`、狀態 `執行中`、指令 `0`。
2. 從「檢視」選單打開 **CSR** 面板。
   → 兩列：`CTRL`、位址 `0x010`、值 `0x00`；`RESULT`、位址 `0x120`、值 `0x00`。
3. 再按一次 **F11**。
   → 執行第 9 行 `EXEC_CSR WRITE8 CTRL, 0x01`：
   → 「狀態」面板：PC `0x02   main.asm:10`、指令 `1`；週期約 7,300（讀這道指令花了 7,294 個週期，再加上執行它的 3 個週期）。
   → CSR 面板：`CTRL` 的值變成 `0x01`，以紅底標出（剛改變）。
   → 編輯器的 `◀ MAIN · STEP` 移到第 10 行。

### 2.8.2 中斷點與全速執行

4. 在編輯器點第 29 行（`EXEC_CSR WRITE_SP ...`），按 **F9**（或直接點第 29 行左側的行號欄）。
   → 第 29 行左側出現紅點；「中斷點」面板多一列。
   → 如果點的是沒有程式碼的行（例如第 28 行 `finish:`），中斷點會移到下一個有程式碼的行，狀態列說明「該行沒有程式碼：中斷點已移到第 29 行」。
5. 在除錯工具列的 **速度：** 下拉框選 **全速**。
   → 狀態列左側短暫顯示「模擬器速度：全速」；狀態列的參數欄位變成「參數：1 項已更改 *」（速度也是一個模擬器參數 `sim.speed`；這個變更沒有存到任何檔案）。
6. 按 **F5**（繼續）。
   → 狀態列短暫顯示「除錯：執行中（全速），週期 …」，很快停下：「除錯：已暫停於週期 N」，N 是 433547（命令列對照：`asmsim --trace` 裡 Main 開始執行 PC `0013` 那一行的週期；在那之前的 7,294 個週期（第 426253～433547 週期）是從 EEPROM 讀這道指令，和 2.8.1 第一道指令 `EXEC_CSR WRITE8` 一樣都是 2 byte 的 EXEC_CSR，所以取指週期相同）。
   → 停在第 29 行（中斷點），`◀ MAIN · STEP` 在第 29 行。
   → 「狀態」面板：PC `0x13   main.asm:29`、指令 `56`。
   → 打開「記憶體」面板（「檢視 > 記憶體」），區域保持 `scratch`：第一列（位移 `00`）是 `0A 00 05 00 01 00 05 00`——sum = 10、i = 5、one = 1、end = 5。
   → CSR 面板：`RESULT` 仍是 `0x00`（WRITE_SP 還沒執行）。
7. 按 **F10**（單步跳過）。
   → 執行 WRITE_SP：PC `0x15   main.asm:31`、指令 `57`；CSR 面板 `RESULT` 變成 `0x0A`（紅底）。CSR 0x121 沒有列出，因為面板只列程式用 `.csr` 命名的 CSR；它的值是 0（2.5.1 的 `csr[0x121]: 0`）。

![停在中斷點的除錯畫面](figures/debug_breakpoint_first_sum.png)

### 2.8.3 監看運算式

8. 在「監看」面板表格最後一列（空白列）的「運算式」欄按兩下，輸入 `scratch[0..1]` 後按 Enter。
   → 該列「值」顯示 `10`、「十六進位」顯示 `0xa`（暫存區 [0..1] 以小端讀成一個數），表格下方又多出一列空白列供輸入下一個運算式。
   → 面板下方的說明「例如  scratch[0..1]   csr[0x120]   pc(main)   slot.valid   （清空文字即刪除該列）」列出可用的寫法。清空那一列的文字即刪除。

### 2.8.4 停止、執行到運算式成立

9. 按 **Shift+F5**（停止）。
   → 狀態列「除錯：未啟動」；游標列消失。
10. 選單 **除錯 > 移除所有中斷點**。
    → 第 29 行的紅點消失。（不移除的話，下一步會先停在中斷點。）
11. 按 **F11** 重新開始並停在第一道指令（同步驟 1）。
12. 選單 **除錯 > 執行到運算式成立…**。
    → 對話框「執行到」，文字「當下列運算式成立時停止（例如  csr[0x120] == 5）：」。
13. 輸入 `csr[0x120] == 10`，按「確定」。
    → 以全速執行（速度仍是全速），停下時狀態列「除錯：已暫停於週期 N」，N 約 43 萬（命令列對照：433547）；PC `0x15   main.asm:31`、指令 `57`；CSR 面板 `RESULT` = `0x0A`。
    → 這個運算式會記住，下次打開對話框時預填。
14. 按 **F5** 繼續。
    → Main 在第 31 行 `JMP done` 上空轉；按 **F6**（暫停）後，「狀態」面板的 Main 狀態是「已停止（在跳到自己的指令上空轉）」。
15. 按 **Shift+F5** 停止除錯。

其他常用的除錯動作：

| 動作 | 怎麼做 |
|---|---|
| 執行到游標處 | 游標放在某一行，按 Ctrl+F10（需要已開始除錯並暫停） |
| 執行固定週期數 | 除錯 > 執行 N 個週期…（預設 1000，記住上次的值） |
| 改暫存區的值 | 在「記憶體」面板的 `scratch` 表格直接改某格（十六進位 00～FF） |
| 改 CSR 的值 | 在「CSR」面板改「值」欄（寫入可能觸發該 CSR 的動作） |
| 條件中斷點 | 「中斷點」面板的「條件」欄 |
| 從頭再來 | Ctrl+Shift+F5（重新開始） |

### 2.8.5 收尾

16. 速度要改回原本的每秒 1000 週期時，在 **速度：** 下拉框選「每秒 1000 週期」。
17. 選單 **檔案 > 關閉專案(P)**（Ctrl+Shift+W）。
    → 檔案都已儲存，不會詢問；「輸出」面板「已關閉專案 first_sum」；中央重新出現歡迎頁，「最近的專案」清單中有 `first_sum.acproj`。
    → 中斷點、監看運算式、開著的分頁記在 `settings.ini`，下次開這個專案時還原。
