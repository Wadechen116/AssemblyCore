# 第 8 章 進階功能

本章介紹：自動除錯、建置摘要／WCET／map 檔、兩種呼叫模型、EEPROM 燒錄檔工具與反組譯器、從規格 v24 升級、設定對話框的每一個設定、當機復原。

範例沿用第 2 章的 `first_sum` 專案（`D:\acwork\first_sum`；`main.asm` 的全文在第 2 章 2.4，完成品也放在 `guide/example_ch2`：Windows `<發佈資料夾>\guide\example_ch2`，Rocky 的 RPM `/usr/lib64/assemblycore-ide/guide/example_ch2`）。命令列的指令假設工具在 PATH 上（第 10 章 10.0），在 `first_sum` 資料夾裡執行；輸出都是實際執行的結果。

## 8.1 自動除錯

**除錯 > 自動除錯**（Ctrl+Shift+D，除錯工具列也有按鈕）開啟下方的「自動除錯」面板，並立刻執行「找出並修復」。

### 8.1.1 面板的元件

| 元件 | 做什麼 |
|---|---|
| **找出並修復**（Find and fix，粗體） | 找出問題，修復有把握的部分（整批修改是一個復原步驟，Ctrl+Z 全部還原），再用一個獨立的模擬器全速執行修復後的程式，找出還有什麼問題 |
| **只看不改**（Look only） | 同樣的分析，但不修改任何東西：列出可以修的與執行時發現的問題 |
| **執行** ＿ **週期**（run for … cycles） | 獨立模擬器跑多少週期；範圍 1000～200000000，預設 200000（設定 `autodebug.cycles`，改了就記住） |
| **每次建置成功後自動檢查（不修改）** | 勾選後，每次建置成功 0.5 秒後自動做一次「只看不改」（設定 `autodebug.auto`） |
| 摘要文字 | 尚未執行時是「尚未執行。」 |
| 結果清單 | 四欄：類別、週期、位置、發現。點一列，下方顯示詳細說明 |
| **在程式中顯示**、**除錯到這裡** | 跳到該列的程式行；讓除錯工作階段從週期 0 全速跑到該發現發生的週期後停住（需要先開始除錯） |

> 第 2 章的 `first_sum` 程式約在第 44 萬週期才結束（每道指令都要從 EEPROM 讀取）。用自動除錯檢查它時，請把「執行」改成 500000 以上，否則獨立模擬器在程式還沒跑完時就停了。

### 8.1.2 操作：讓它修好一個拼錯的標籤

1. 開啟 `first_sum` 專案，把第 27 行 `JMP loop` 改成 `JMP lop`。
   → 「問題」面板出現 `E301`（第 2 章 2.6.1）。
2. 按 **Ctrl+Shift+D**。
   → 下方顯示「自動除錯」面板，並自動按下「找出並修復」。
   → 第 27 行改回 `JMP loop`；結果清單有一列說明修了什麼（`lop -> loop`）。之後清單還會列出執行分析找到的項目（依「執行」的週期數而定）。
3. 按 Ctrl+Z。
   → 第 27 行回到 `JMP lop`（整批修改只是一個復原步驟）。再改回 `JMP loop` 並存檔。

### 8.1.3 會自動修正的問題

| 診斷 | 修法 |
|---|---|
| E101 未知的指令／指示字 | 換成唯一最接近的詞（`MVO` → `MOV`） |
| E103 未定義的符號 | 換成唯一最接近的已定義符號或區域（`LIMT` → `LIMIT`） |
| E205 未知的分支條件 | 換成唯一最接近的條件（`PERI_RESULT_VALD` → `PERI_RESULT_VALID`） |
| E301 未定義的分支目標 | 換成同一 domain 中唯一最接近的標籤（`lop` → `loop`） |
| E201 數字超出範圍 | 移到最近的合法值；暫存區範圍超出尾端時往前滑；CSR 位址超過 12 位元時截斷（後兩種請確認） |
| E202 常數直接 MOV 進 ALU_OPA／ALU_OPB | 改成先經過一對沒用到的暫存區位元組（只限 2 位元組常數、只用於文字程式） |
| E204 `EXEC_CSR WRITE_BUF` | 改名 `WRITE_SP`（請確認 `ptr` 指向暫存區） |
| E303 程式可能跑出結尾 | 在結尾補一個跳回該 domain 第一個標籤的 `JMP` |
| E203 未知的 ALU 運算 | 換成最接近的運算（`ADDD` → `ADD`） |
| E104 標籤重複定義 | 第二個改名（`s` → `s_2`，請確認） |
| E105 指令出現在 `.main`／`.peri` 之前 | 在前面補 `.main`（或 `.peri`，請確認） |
| W501 ALU 運算元從未載入 | 在運算前補載入（請確認值） |
| W502 暫存區被讀卻從未被寫 | 在讀之前設成 0（請確認值） |
| W504 ALU 結果被下一個運算蓋掉 | 先存進一對空的暫存區位元組（請確認） |
| W410 LOGIC 運算帶 signed／unsigned | 拿掉 |
| W517 發佈長度與 `.service` 約定不同 | 改成約定的長度 |

同樣的修正也可以在編輯器上「按右鍵 > 修正 …」一個一個做（第 2 章 2.6）。沒有唯一修法的問題一律不改，留在清單中並附上組譯器的建議。

### 8.1.4 執行分析會找的問題

| 發現 | 意思 |
|---|---|
| Fault（錯誤） | 某個 sequencer 發生 fault，附故障碼與那一行 |
| Result slot overrun（錯誤） | Peri 在 Main 取走上一筆結果前又發佈，前一筆遺失 |
| The commit never fits the blanking window（錯誤） | `frame.wcet_pgl` 比消隱視窗還長 |
| … is waiting in a loop（警告） | 跑到結束時還在小迴圈裡打轉，沒有任何進展；如果是設計好的等待，把週期數調大 |
| I2C device … did not acknowledge（警告） | 環境檔裡沒有那個位址的裝置 |
| Hardware event … never dispatched（警告） | 事件觸發了，但一直沒有到達 `safe` 分支 |
| Results are published but Main never takes one（警告） | Peri 一直發佈，Main 一筆都沒取 |
| … instruction(s) never ran（備註） | 這次執行沒走到的程式 |

它看不出「合法但不是你要的」邏輯錯誤；補進去的值（0、中性值）只是讓程式有定義。

## 8.2 建置摘要、WCET 與 map 檔

### 8.2.1 建置摘要面板

下方的 **建置摘要**（Build Summary）面板在每次建置（背景或 F7）後更新，內容與 `asmc --summary`（第 2 章 2.5.1）相同：

- **程式大小**：每個映像（`Main 映像`）、程式碼、SRAM 視窗、程式 SRAM（兩個映像）、EEPROM，各自「用量／上限／比例」與上限來源的 profile 鍵。
- **描述子表（最滿的排前面）**：每張描述子表、常數池、DeviceMap。
- **WCET（規劃值）**：每個 `.wcet` 查詢的週期數；沒有查詢時顯示「沒有查詢」，並提示「在程式加上「.wcet 名稱 起點 終點」，就會算出兩個標籤之間的最壞情況週期數」。
- **呼叫**：呼叫模型、程序數、最深的呼叫層數、softret 保留的暫存區。

顏色：用到上限 90% 以上的列是黃色（「接近上限」），超過的是紅色（「超過上限」）。最下面一句：「全部放得下。」／「全部放得下；黃色的列已經用到上限的 90% 以上。」／「有東西放不下：請看紅色的列。」建置失敗時說明「建置失敗：上面的大小只是出錯之前已經配置的部分（請看「問題」面板）。」

滑鼠停在每一列上，提示框說明這個數字是什麼、上限從哪個 profile 鍵來、超過會報哪個錯誤碼。

### 8.2.2 WCET（最壞情況週期數）

WCET 是兩個 Main 標籤之間「最壞路徑」的週期數。用 `.wcet 名稱, 起點標籤, 終點標籤` 在程式中登錄，或命令列 `--wcet 起點:終點`。

1. 在 `first_sum` 的第 7 行 `.main` 下面插入一行：

   ```asm
   .wcet init, start, loop
   ```

2. 停止打字 0.3 秒後，看「建置摘要」面板的 WCET 區塊。
   → 出現一列 `init`。IDE 和模擬器一樣，會把「從 EEPROM 讀每道指令」的時間算進去，所以「已使用」欄是 `53505 週期`，最右欄是 `執行 15 + 取指 53490`。
3. 按 F7。
   → 「輸出」面板在「已寫出 …」之後多出 `  WCET init：53505 個週期（執行 15 ＋ 取指 53490）`，以及「WCET 僅供規劃，不是保證值」「取指時間的算法」兩行說明。
4. 試完刪掉那一行並存檔。

命令列的對照（實際輸出；`wc.asm` 是插入了上面那行的副本）。不加選項時 `asmc` 只算執行週期；加 `--fetch-time`（或 `--params`）才和 IDE 一樣算進取指時間：

<!-- check@3: edit session=c8 file=wc.asm from=main.asm insert-after=7 text=".wcet init, start, loop" -->
<!-- check@3: cmd session=c8 rc=0 -->
<!-- check: cmd session=c8 copy=guide/example_ch2 cd=guide/example_ch2 root=… rc=0 -->
```
asmc -o w --wcet start:loop main.asm
```
```
Main: code 22 bytes, image 86 bytes -> w.main.bin
WCET start:loop: 15 cycles
the WCET is planning-only, not a guarantee: readiness is L0 structural (asmc --readiness says what is missing)
```
```
asmc -o wc --fetch-time --map wc.asm
```
```
Main: code 22 bytes, image 86 bytes -> wc.main.bin
WCET init: 53505 cycles (15 executing + 53490 fetching the instructions)
the WCET is planning-only, not a guarantee: readiness is L0 structural (asmc --readiness says what is missing)
fetch time counted as: I2C EEPROM, one read per region, 400000 Hz; waiting for the other sequencer (shared bus, arbiters) is not counted
```

路徑上有可以無限重複的迴圈時，WCET 沒有上界（實際輸出）：

<!-- check: cmd session=c8 rc=0 -->
```
asmc -o w --wcet start:finish main.asm
```
```
Main: code 22 bytes, image 86 bytes -> w.main.bin
WCET start:finish: unbounded
the WCET is planning-only, not a guarantee: readiness is L0 structural (asmc --readiness says what is missing)
```

注意：

- WCET 是**規劃值**：延遲數字來自 profile 的暫定值，就緒等級未達 L2 前不能當成時序簽核。
- 不含等待另一個 sequencer（共用匯流排、仲裁器）的時間。

### 8.2.3 map 檔

F7 寫出的 `out/first_sum.map` 包含區段、表格用量（例如 `10/64`）、程序、符號與 WCET。上例 `--map` 寫出的 WCET 段落（實際內容）：

<!-- check: run session=c8 file=wc.map excerpt -->
```
WCET (placeholder latencies)
  init  start -> loop  53505 cycles (15 executing + 53490 fetching)  (worst path, executing and fetching its instructions; waiting for the other sequencer (shared bus, arbiters) is not counted; the numbers are placeholders until the real tables are supplied)
```

### 8.2.4 就緒等級

狀態列的「就緒等級：L0」表示建置輸出能信任到什麼程度。點它開啟說明視窗，列出還缺哪些確認。命令列：`asmc --readiness`，開頭是（實際輸出）：

<!-- check: run session=c8 cmd="asmc --readiness" excerpt -->
```
readiness: L0 structural
  you may:      check the program (syntax, fields, ranges, data flow), look at the layout, simulate and compare alternatives
  do not claim: that the image boots or runs correctly on the hardware, or that any cycle count is a guarantee
```

## 8.3 呼叫模型（CALL／RET）

規格沒有 CALL／RET 指令也沒有堆疊。組譯器提供 `.proc` … `.endp` 與 `CALL`／`RET`，用兩種方式實作，原始碼寫法相同：

| | `inline`（預設） | `softret` |
|---|---|---|
| 作法 | 每個 `CALL` 處把程序本體展開 | 本體只有一份；呼叫端把返回編號存進暫存區，`RET` 比較編號後跳回 |
| 適用 | Main、Peri | 只有 Main（Peri 自動退回 inline 並給 W403） |
| 程式大小 | 隨呼叫次數增加 | 較小 |
| 週期 | 沒有額外成本 | 每個呼叫點、每個 `RET` 多幾道指令 |
| 佔用 | 無 | `ALU_OPA`、`ALU_OPB`、`ALU_STATUS` 與保留的暫存區位元組（程式碰到會報 E306） |

切換方式：

- 選單 **建置 > 呼叫模型** ▸ `inline`／`softret`（單選）。
- 或「工具 > 設定 > 目前專案 > Call model」。
- 兩者都寫進 `.acproj` 的 `call_model =`，並觸發重新建置；「建置摘要」的「呼叫」區塊與 WCET 隨之改變。

命令列比較：用範例 `03_call_models`（在 10.0.2 複製出來的 `ac_work` 裡，`cd 03_call_models`）。程式 `call_models.asm` 全文：

<!-- check: run session=c8cm copy=sample cd=sample/03_call_models file=call_models.asm -->
```asm
; 03_call_models - CALL / RET with 8051-style procedures. Build it with both call models (Build menu) and compare the
; code size, the .map and the WCET:  inline expands every CALL, softret keeps one copy and returns by comparing a return id.
.include "defs.inc"

.main
.proc leaf                       ; a leaf procedure
    EXEC_CSR WRITE8 AE_CTRL, 0x11
    RET
.endp

.proc mid                        ; calls another procedure
    EXEC_CSR WRITE8 AE_CTRL, 0x21
    CALL leaf
    EXEC_CSR WRITE8 AE_CTRL, 0x22
    RET
.endp

start:
    CALL leaf
    CALL mid
    CALL leaf                    ; leaf now has three call sites
    EXEC_CSR WRITE8 AE_CTRL, 0x33
done:
    JMP done

.wcet one_pass, start, done      ; worst-case cycles between two labels (placeholder latencies)
```

同一個程式用兩種模型各組譯一次（實際輸出）：

<!-- check@3: cmd session=c8cm rc=0 -->
<!-- check: cmd session=c8cm rc=0 -->
```
asmc --call-model inline -I ../common -o cm_inline --map call_models.asm
```
```
Main: code 13 bytes, image 20 bytes -> cm_inline.main.bin
WCET one_pass: 18 cycles
the WCET is planning-only, not a guarantee: readiness is L0 structural (asmc --readiness says what is missing)
```
```
asmc --call-model softret -I ../common -o cm_softret --map call_models.asm
```
```
Main: code 27 bytes, image 79 bytes -> cm_softret.main.bin
WCET one_pass: 92 cycles
the WCET is planning-only, not a guarantee: readiness is L0 structural (asmc --readiness says what is missing)
```

這個例子程序只被呼叫少數幾次，所以 softret 反而更大更慢；呼叫點越多、程序越長，softret 越划算。需要嚴格 WCET 時建議用 inline。在 IDE 裡比較：用新增專案精靈的「範例專案」把 `03 call models` 複製成新專案，切換「建置 > 呼叫模型」看建置摘要的變化。

## 8.4 EEPROM 燒錄檔與反組譯

硬體的 Main／Peri Decoder 執行時從 I2C EEPROM 讀出每道指令的 opcode、描述子與常數。燒錄檔把六個區域（`main.code`、`main.desc`、`main.const`、`peri.code`、`peri.desc`、`peri.devmap`）放進 EEPROM，F7 每次都會寫出（第 2 章 2.5）。

| 檔案 | 內容 |
|---|---|
| `PREFIX.eeprom.bin` | 燒錄的位元組 |
| `PREFIX.eeprom.hex` | Intel HEX（燒錄器用） |
| `PREFIX.eeprom.json` | 六個區域各在 EEPROM 的哪裡；**反組譯一定要有它** |
| `PREFIX.eeprom.sym` | 名稱（標籤、CSR、服務、裝置）；沒有它也能反組譯，只是變成數字與 `L_xxxx` |

### 8.4.1 產生燒錄檔

1. 開著 `first_sum` 專案，點選單 **建置 > 產生 EEPROM 燒錄檔…**。
   → 開啟「EEPROM」視窗（約 900×600），三個分頁：**產生燒錄檔**、**驗證燒錄檔**、**反組譯燒錄檔**；目前在「產生燒錄檔」。
   → 上方文字「EEPROM 使用 86 / 65536 byte · I2C 位址 0x50 · 記憶體位址 2 byte」。
   → 表格五欄「區域、位址暫存器、起始位址、大小（byte）、結束位址」，六列：`main.code` 起點 0x0000、24 byte；`main.desc` 0x0018、56；`main.const` 0x0050、6；`peri.code`、`peri.desc`、`peri.devmap` 都是 0x0056、0 byte（結束位址顯示 `-`）。
   → 「寫到：」已填入 `D:/acwork/first_sum/out/first_sum.eeprom.bin`。
2. 按 **產生燒錄檔**。
   → 下方顯示「已寫出：」與四個檔案（`.eeprom.bin`、`.eeprom.hex`、`.eeprom.json`、`.eeprom.sym`）；「輸出」面板也列出。
   → 原始碼在上次建置後改過時，會先顯示「原始碼在上次建置後有修改：先建置程式…」，建置完成再寫。

### 8.4.2 驗證燒錄檔

「這份燒錄檔是我寫的那個程式嗎？」——例如從板子讀回的 EEPROM。

1. 切到 **驗證燒錄檔** 分頁，按「瀏覽...」選 `out\first_sum.eeprom.bin`（或直接把路徑貼進輸入框）。
2. 按 **驗證**。
   → 上方顯示「✔ 燒錄檔和程式一致：比對了 86 byte，沒有不同，每條指令都解回原始碼。」
   → 不一致時顯示 ✘ 與不同的 byte 數；表格「項目、位置、EEPROM、應該是、燒錄檔裡是、原始碼」先列不一致的指令，再列不同的 byte，雙擊指令那一列跳到原始碼。

命令列（實際輸出）：

<!-- check: cmd session=c8 before="asmc -o out/first_sum --list --map --dbg --hex --artifacts --eeprom main.asm" rc=0 -->
```
asmsim main.asm --verify-eeprom out/first_sum.eeprom.bin
```
```
EEPROM image out/first_sum.eeprom.bin (86 bytes) against main.asm:
OK: 86 byte(s) compared, 0 differ, 0 instruction(s) differ
```

### 8.4.3 反組譯燒錄檔

「這是一個符合規格的程式嗎？」——只需要燒錄檔（與旁邊的 `.eeprom.json`）。

1. 切到 **反組譯燒錄檔** 分頁，選 `out\first_sum.eeprom.bin`。
2. 選項：**加上位址與 byte 註解**（預設不勾）、**使用符號檔的名稱**（預設勾選）、**嚴格（警告也算失敗）**（預設不勾）。
3. 按 **反組譯**。
   → 上方顯示「✔ 符合規格的程式：每個 byte 都正確解碼，組譯器沒有發現錯誤，而且組回完全相同的燒錄檔。」，第二行「Main：程式碼 22 byte，位於 0x0000 · Peri：程式碼 0 byte，位於 0x0056 · 名稱來自 first_sum.eeprom.sym。」
   → 中間顯示還原的組合語言（有符號檔時，`.csr CTRL = 0x010`、`.csr RESULT = 0x120` 與標籤 `start`、`loop`、`finish`、`done` 都還原）。
   → 下方表格「檢查、代碼、行、類型」只列出三項檢查（解碼、規格、往返一致）**找到的問題**；這個燒錄檔沒有問題，所以表格是空的。有問題時，點解碼或規格錯誤那一列，跳到文字中對應的行。
4. 按 **另存為 .asm 並開啟…** 可以存檔並在編輯器開啟（預設檔名 `first_sum.disasm.asm`）。

命令列（實際輸出）：

<!-- check: cmd session=c8 rc=0 -->
```
asmdis --eeprom out/first_sum.eeprom.bin --check
```
```
check: OK - 0 decode error(s), 0 spec error(s), 0 warning(s), it assembles to the identical image
; disassembled from out/first_sum.eeprom.bin, names from out/first_sum.eeprom.sym
; names from the symbol file
.csr CTRL = 0x010
.csr RESULT = 0x120
; asmcore disassembly: Main, 22 bytes of code
.main
.const __pool db 0x00, 0x00, 0x01, 0x00, 0x05, 0x00
start:
    EXEC_CSR WRITE8 CTRL, 0x01
    MOV MAIN_CONST_POOL[0..1] -> MAIN_SCRATCHPAD[0..1]
    MOV MAIN_CONST_POOL[2..3] -> MAIN_SCRATCHPAD[2..3]
    MOV MAIN_CONST_POOL[2..3] -> MAIN_SCRATCHPAD[4..5]
    MOV MAIN_CONST_POOL[4..5] -> MAIN_SCRATCHPAD[6..7]
loop:
    MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA
    MOV MAIN_SCRATCHPAD[2..3] -> ALU_OPB
    ALU ADD unsigned
    MOV ALU_OUT[0..1] -> MAIN_SCRATCHPAD[0..1]
    MOV MAIN_SCRATCHPAD[2..3] -> ALU_OPA
    MOV MAIN_SCRATCHPAD[4..5] -> ALU_OPB
    ALU ADD unsigned
    MOV ALU_OUT[0..1] -> MAIN_SCRATCHPAD[2..3]
    MOV MAIN_SCRATCHPAD[2..3] -> ALU_OPA
    MOV MAIN_SCRATCHPAD[6..7] -> ALU_OPB
    ALU CMP.EQ unsigned
    BR.COND ALU_CMP_TRUE, finish
    JMP loop
finish:
    EXEC_CSR WRITE_SP RESULT, len=2, ptr=0
done:
    JMP done
```

常數用 `MAIN_CONST_POOL[a..b]` 還原（原本的 `CONST(…)` 寫法不在燒錄檔裡），重新組譯得到逐 byte 相同的燒錄檔。

一份故意放錯的燒錄檔（範例 15 的 `bad_reserved_bits.eeprom.bin`；在複製出來的 `ac_work/15_eeprom_images` 裡執行）會失敗（實際輸出的前 4 行，結束碼 1）：

<!-- check: run copy=sample cd=sample/15_eeprom_images cmd="asmdis --eeprom bad_reserved_bits.eeprom.bin --check" excerpt rc=1 -->
```
decode error D201 Main pc 0 (line 15): MainBranchDesc reserved bits are not zero
spec warning W402 line 18: unreachable instruction 'MOV PERI_RESULT_META[0..1] -> ALU_OPA'
check: DIFFERENT - it assembles to another image: 50 byte(s) differ, the first in main.code at 0x0001
check: FAILED - 1 decode error(s), 0 spec error(s), 1 warning(s), it assembles to a DIFFERENT image
```

燒錄內容的問題分兩類：**A** 不合法的編碼（紅色，D201）、**B** 編碼合法但違反規格（橘色，D205）。範例 `15_eeprom_images` 有一份正確與 8 份錯誤的燒錄檔可以練習。

### 8.4.4 用 EEPROM 解碼結果除錯

- 預設除錯時，Decoder 就是從本次建置的 EEPROM 映像取指令。
- **除錯 > 從 EEPROM 映像除錯…**：選一份燒錄檔（例如從晶片讀回的），Decoder 改從它取指令，原始碼只用來對照；狀態列顯示「The decoders fetch from 檔名」的中文訊息，並自動開始除錯。**除錯 > 使用建置產生的 EEPROM 除錯** 換回來。
- **Decoder 解碼** 面板列出每道指令的 PC、EEPROM 位址、byte、解出的指令、原始碼、讀取週期；和組譯器產生的不同時標紅。命令列對照（實際輸出的前 5 行）：

  <!-- check: cmd session=c8 excerpt rc=0 -->
  ```
  asmsim main.asm --eeprom out/first_sum.eeprom.bin --decoded --cycles 1
  ```
  ```
  stopped: cycle limit at cycle 1
  Main (decoded from the EEPROM; the number is the cycles of reading it over the I2C bus):
       000  @0000  00 01     EXEC_CSR WRITE8 0x010, 0x01                       7294  ; EXEC_CSR WRITE8 CTRL, 0x01
       002  @0002  80        MOV MAIN_CONST_POOL[0..1] -> MAIN_SCRATCHPAD[0..1]   ; const 00 00   11549  ; MOV CONST(0, 2) -> MAIN_SCRATCHPAD[0..1]
       003  @0003  81        MOV MAIN_CONST_POOL[2..3] -> MAIN_SCRATCHPAD[2..3]   ; const 01 00   11549  ; MOV CONST(1, 2) -> MAIN_SCRATCHPAD[2..3]
  ```

  最後一行是 `0 instruction(s) differ from what the assembler produced; problems in the bytes: A 0, B 0`。

## 8.5 從規格 v24 升級

v31 改了三條舊程式會用到的規則：`MOV` 不能再寫 `MAIN_CSR_DATA_BUF`（要寫 `MAIN_SCRATCHPAD`）、`EXEC_CSR WRITE_BUF` 改名 `WRITE_SP` 且資料改從暫存區來、csrbuf 只能由 `READ8`／`READ_BUF` 寫入。v24 寫的程式在現在的組譯器會失敗（`WRITE_BUF` 報 E204）。升級工具把它轉成 v31，**寫到專案的副本，原專案不動**。

### 8.5.1 在 IDE 中升級

1. 開啟 v24 的專案（專案必須有專案檔）。
2. 選單 **工具 > 從規格 v24 升級...**。
   → 對話框「從規格 v24 升級」，說明三種標註的意思；「副本寫到：」預設為 `<專案資料夾>_v31`；按鈕「瀏覽...」「升級」「取消」。
   → 沒有開專案時，顯示「請先開啟（或儲存）專案。」，不開對話框。
3. 按 **升級**。
   → 原始碼（含未存檔的修改）、專案檔與它列出的檔案寫到副本資料夾，並組譯一次。「輸出」面板列出報告內容。
   → 結果對話框顯示 AUTO／CHECK／TODO 的數量、副本能否組譯、報告檔路徑；按鈕「開啟升級後的專案」「顯示報告」「關閉」。
4. 按 **開啟升級後的專案**。
   → 開啟副本，游標停在第一個標註。在編輯器搜尋 `V31-` 可以找到所有標註。

| 標註 | 意思 | 要做什麼 |
|---|---|---|
| `[V31-AUTO]` | 機械式轉換，位置相同 | 看一眼，確認後刪除標註 |
| `[V31-CHECK]` | 已轉換，但工具做了選擇（挑了位置、加了指令） | 照標註的 CONFIRM 確認，再刪除標註 |
| `[V31-TODO]` | 沒有轉換 | 手動修改；改好前檔案無法組譯 |

升級的步驟與注意事項整理在 `docs/UPGRADE_FROM_V24.md`（說明 > 從規格 v24 升級）；規則 U01～U06 的完整說明見 `docs/V24_UPGRADE.md`（說明 > v24 升級規則（U01～U06））。

### 8.5.2 命令列與實例

`asmc --upgrade-v24 <輸出資料夾> <專案.acproj>`，或 `asmc --upgrade-v24 <輸出資料夾> a.asm b.asm …`。結束碼 0 = 轉完且能組譯；1 = 還有 TODO 或組譯錯誤；2 = 用法或讀寫錯誤。

v24 寫法的小程式 `v24/old.asm`：

<!-- check@2: cmd session=c8 rc=0 -->
<!-- check: save session=c8 file=v24/old.asm -->
```asm
.csr RESULT = 0x120
.main
start:
    MOV CONST(0x1234, 2) -> MAIN_CSR_DATA_BUF[0..1]
    EXEC_CSR WRITE_BUF RESULT, len=2, ptr=0
done:
    JMP done
```

```
asmc --upgrade-v24 v24out v24/old.asm
```

實際輸出（路徑縮寫為 `…`）：

```
v24 -> v31 upgrade of …/v24 (2026-12-14) into …/v24out

Marks: 2 AUTO (a glance is enough), 0 CHECK (confirm, then delete the mark), 0 TODO (not converted - fix by hand; the file does not assemble until then).
Rules U01..U06: docs/V24_UPGRADE.md.

csrbuf bytes moved to the scratchpad:
  MAIN_CSR_DATA_BUF[0..1] -> MAIN_SCRATCHPAD[0..1]

…/v24/old.asm   (line = in the upgraded file; was = in the original)
  line 18 (was 4)  [V31-AUTO U01]  v31 5.1: a MOV cannot write MAIN_CSR_DATA_BUF; the value now goes to MAIN_SCRATCHPAD[0..1] (same offsets, not used elsewhere in these files).
      v24 was: MOV CONST(0x1234, 2) -> MAIN_CSR_DATA_BUF[0..1]
  line 22 (was 5)  [V31-AUTO U02]  v31 4.3: WRITE_BUF is now WRITE_SP and sends MAIN_SCRATCHPAD[0..1] (the bytes its MOVs now write there; same offsets).
      v24 was: EXEC_CSR WRITE_BUF RESULT, len=2, ptr=0

Assembling the upgraded files: OK (0 error(s), 0 warning(s))
```

`v24out` 裡有 `old.asm` 與 `V24_UPGRADE_REPORT.txt`。升級後 `old.asm` 的程式部分（檔頭另有一段說明標註意義的註解）：

<!-- check: run session=c8 file=v24out/old.asm excerpt -->
```asm
.csr RESULT = 0x120
.main
start:
    ; [V31-AUTO U01] v31 5.1: a MOV cannot write MAIN_CSR_DATA_BUF; the value now goes to MAIN_SCRATCHPAD[0..1] (same offsets, not
    ;                used elsewhere in these files).
    ;     v24 was: MOV CONST(0x1234, 2) -> MAIN_CSR_DATA_BUF[0..1]
    MOV CONST(0x1234, 2) -> MAIN_SCRATCHPAD[0..1]
    ; [V31-AUTO U02] v31 4.3: WRITE_BUF is now WRITE_SP and sends MAIN_SCRATCHPAD[0..1] (the bytes its MOVs now write there; same
    ;                offsets).
    ;     v24 was: EXEC_CSR WRITE_BUF RESULT, len=2, ptr=0
    EXEC_CSR WRITE_SP RESULT, len=2, ptr=0
done:
    JMP done
```

> 升級規則是依目前能讀到的 v24／v31 規格所做的判斷；「挑位置」選錯不會報錯，卻會在晶片上悄悄蓋掉別的資料，所以工具做了選擇就一律標 CHECK。

## 8.6 設定對話框：每一個設定

開啟方式：**工具 > 設定(S)...**（Ctrl+,）。對話框的操作方式見第 1 章 1.7。設定存在 `settings.ini`（第 0 章 0.5），「目前專案」頁的值存在 `.acproj`。「還原預設值」會把該頁的 key 從 `settings.ini` 移除，之後跟著程式的預設值走。`settings.ini` 裡的值不合法（不是數字、不是選項之一）時當作預設值；整數超出範圍時夾到範圍內。

### 8.6.1 一般

| 畫面上的名稱 | key | 預設 | 範圍／選項 | 說明 |
|---|---|---|---|---|
| 語言 | `ui.language` | 自動（系統語言） | 自動（系統語言）`auto`、English `en`、繁體中文 `zh_TW` | 選單與訊息的語言。變更後主視窗會重新建立（會先詢問是否存檔） |
| 色彩主題 | `theme` | 深色 `dark` | 深色 `dark`、淺色 `light` | 編輯器的配色。**只套用到之後新開的分頁**（畫面上另有灰字「之後新開的分頁才會套用。」）；重新開啟分頁或重啟 IDE 才全部套用 |
| 啟動時顯示歡迎頁 | `welcome.show` | 開 `1` | 開／關 | 沒有開專案時啟動顯示歡迎頁；與歡迎頁上的勾選框同一個設定 |
| 輸入後多久重新建置 | `build.debounceMs` | 300 ms | 0～5000 ms | 最後一次按鍵後等多久背景建置。程式大、打字卡頓時調高（新值在主視窗重建或重啟後生效：計時器在建立主視窗時讀取這個值） |
| 復原草稿的儲存間隔 | `recovery.draftSeconds` | 30 s | 0～3600 s | 多久把未存檔的修改存成復原草稿（8.7）。**0 = 關閉**，會顯示紅字「復原草稿已關閉：當機時未存檔的內容將無法復原。」並在套用時要求確認 |

### 8.6.2 編輯器與積木

| 畫面上的名稱 | key | 預設 | 範圍 | 說明 |
|---|---|---|---|---|
| 積木畫布的縮放 | `blocks.zoom` | 66 % | 25～300 % | 開啟積木程式時的縮放 |
| 積木動畫 | `blocks.animate` | 開 | 開／關 | 積木接合或移動時的彈性效果 |
| 執行時顯示數值 | `blocks.exec.values` | 開 | 開／關 | 執行時每個積木顯示剛讀寫的值 |
| 正在執行的積木閃動 | `blocks.exec.flash` | 開 | 開／關 | 執行中的積木閃動並畫出流向 |
| 積木執行熱度 | `blocks.exec.heat` | 開 | 開／關 | 依執行次數替積木上色 |

### 8.6.3 模擬與除錯

| 畫面上的名稱 | key | 預設 | 範圍／選項 | 說明 |
|---|---|---|---|---|
| 模擬器從哪裡取指令 | `sim.fetch_default` | 從 EEPROM 映像 `eeprom` | 從 EEPROM 映像 `eeprom`、從 front end `frontend` | 新除錯工作階段的取指方式。與「除錯 > 預設取指方式」同一個設定；專案自己的模擬器參數（`.simparams` 的 `fetch.source`）優先 |
| 「執行 N 個週期」的預設值 | `debug.runCycles` | 1000 週期 | 1～2000000000 | 「除錯 > 執行 N 個週期…」預填的數字；也記住上次輸入的值 |
| 即時執行時序 | `execution.live` | 開 | 開／關 | 除錯時執行時序圖的時間軸跟著模擬器走；與該圖上的「live」勾選框同一個開關 |
| 顯示時間軸 | `simulator.timeline` | 開 | 開／關 | 模擬器頁架構圖下方的執行控制、週期滑桿與 sequencer |
| 每次建置後自動除錯 | `autodebug.auto` | 關 | 開／關 | 每次建置成功後做一次「只看不改」的自動除錯（8.1）；與面板上的勾選框同一個設定 |
| 自動除錯的執行長度 | `autodebug.cycles` | 200000 週期 | 1000～200000000 | 自動除錯讓程式跑多少週期 |

### 8.6.4 目前專案（寫入 `.acproj`）

只有開著專案時才有內容。

| 畫面上的名稱 | `.acproj` key | 預設 | 選項 | 說明 |
|---|---|---|---|---|
| Call model | `call_model` | Inline | Inline `inline`、Soft return `softret` | 呼叫模型（8.3）；與「建置 > 呼叫模型」相同 |
| 先寫後讀檢查（資料流檢查） | `dataflow` | 警告 `warn` | 關閉 `off`、警告 `warn`、錯誤 `error` | 組譯器是否檢查值在讀取前已寫入。選「關閉」會顯示紅字警告並要求確認（「建置 > 資料流檢查 > off」也會先跳出「關閉資料流檢查」確認框） |
| 警告視為錯誤 | `werror` | 關 | 開／關 | 有任何警告建置就失敗 |
| 隱藏的警告 | `suppress` | （空白） | 文字 | 要隱藏的警告代碼，以空白或逗號分隔（例如 `W502`）；只用在已確認過的警告 |
| 輸出資料夾 | `output_dir` | `out` | 文字 | 建置輸出的位置，相對於專案檔 |

### 8.6.5 不在對話框裡的 key

IDE 自己保存的狀態，不是使用者的選擇：`window.*`（視窗與面板配置）、`recent.*`（最近的專案）、`session.*`（每個專案開著的分頁）、`breakpoints.*`／`watchexprs.*`／`datawatches.*`（每個專案的中斷點與監看）、`simparams.pinned*`、`isatop.*`、`blocks.custom*`、`blocks.toolbox`、`paths.*`（測試用）等。

配色可以逐色覆寫：直接在 `settings.ini` 加 `theme.<顏色名>`（例如 `theme.background`、`theme.error`）或 `theme.token.*`；對話框只提供深色／淺色。

## 8.7 當機復原（草稿）

IDE 每隔 `recovery.draftSeconds` 秒（預設 30）把**有未存檔修改**的檔案內容存成草稿，放在 `<專案資料夾>/.acide/drafts/`。

- 只存專案資料夾內的檔案；積木程式產生的 `.asm` 不存（由積木重新產生）。內容沒變的草稿不重寫。
- 檔案存檔後，它的草稿就刪除；正常關閉專案或 IDE（不論選存檔或不存）時，所有草稿都刪除。所以**開專案時還有草稿，就表示上次沒有正常關閉**。
- 新專案精靈建立專案時就建好 `.acide/drafts/`；既有專案第一次需要存草稿時才建立。

### 8.7.1 當機後重開

1. 開啟專案（歡迎頁、最近的專案或「檔案 > 開啟專案」）。
   → 若有草稿，跳出對話框「復原未存檔的修改」，說明「IDE 上次沒有正常關閉，下列檔案有尚未存檔的修改……」。
   → 清單三欄「檔案、草稿時間、說明」。草稿存下之後硬碟上的檔案又被改過的，說明欄寫「這份草稿之後，硬碟上的檔案又被修改過：復原會在編輯器中取代那份較新的內容」，且**預設不勾**；其他預設勾選。
   → 草稿內容和目前檔案相同（存檔後才當機）的不列出，直接刪除。
2. 按 **復原勾選的檔案**（直接關閉對話框也等於這個按鈕）。
   → 勾選的檔案在編輯器開啟，內容是草稿，**仍標為未存檔**（` *`）；硬碟上的檔案沒有被改。「輸出」面板：「已復原 … 未存檔的修改（… 的草稿）；請存檔以保留」。
   → 沒勾的草稿刪除（「已捨棄 … 的草稿」）。
3. 看過內容後按 Ctrl+S 存檔。

按 **全部捨棄** 會再確認一次（「要捨棄所有草稿嗎？未存檔的修改會遺失。」），選「是」才全部刪除。

不保存的：復原記錄（undo）、游標位置、除錯中的模擬狀態。
