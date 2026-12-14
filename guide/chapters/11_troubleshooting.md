# 第 11 章 常見錯誤與疑難排解

本章分四部分：組譯器的診斷碼（11.1～11.3）、模擬器的 fault 與燒錄檔的問題（11.4）、命令列的常見錯誤（11.5）、IDE 的常見問題（11.6）。每一則都依「**症狀／原因／解法**」排列。

> 組譯器、模擬器的訊息是英文（翻譯只涵蓋 IDE 介面），本章照原文引用。
> 本章所有的指令輸出都是 2026-12-14 實際執行的結果（在 `sample/` 的複製資料夾，做法見第 10 章 10.0）。

---

## 11.1 怎麼查一個診斷碼

- **IDE**：問題（Problems）面板列出每個錯誤（E）與警告（W），雙擊跳到那一行；滑鼠停在編輯器的波浪底線上看完整訊息。
- **命令列**：`asmc --explain 碼` 顯示意思、v31 名稱與修法；`asmc --list-codes` 列出全部 51 個碼。組譯失敗時，`asmc` 最後也會提醒第一個碼可以怎麼查：

<!-- check: run session=tr copy=sample cd=sample/07_errors rc=1 -->
```
$ asmc -I ../common d_procedures.asm -o out/d
d_procedures.asm:10: error E305: recursive CALL of 'a' (the call graph must be acyclic: depth and WCET must be bounded)
asmc: 'asmc --explain E305' says what a code means and how to fix it (asmc --list-codes lists them all)
asmc: 1 error(s), 0 warning(s); nothing written
```

（在複製出來的 `07_errors` 資料夾執行；結束碼 1。**有任何錯誤時什麼檔案都不寫**。）

- **碼的分類**（`--list-codes` 的 51 個）：E1xx 讀檔與語法（6 個）、E2xx 單一指令的規則（8 個）、E3xx 控制流與整個程式（15 個）、W4xx 結構類警告（6 個）、W5xx 資料流警告（16 個）。`--dataflow error` 時 W5xx 會以 E5xx 錯誤的形式出現。

---

## 11.2 全部 51 個診斷碼

下表是 `asmc --explain` 對每個碼的原文（2026-12-14 逐一執行）。

| 碼 | v31 名稱 | 意思（`--explain` 原文） | 怎麼修（`--explain` 原文） |
|---|---|---|---|
| E101 | — | Unknown instruction or directive. | Check the spelling against docs/ASM_SYNTAX.md; directives start with a dot (.main, .peri, .csr...). |
| E102 | — | The operands are malformed. | The message shows the expected form; compare it with the syntax in docs/ASM_SYNTAX.md. |
| E103 | — | Bad expression, or a symbol is not defined. | Define the symbol with .equ / .csr / .service / .const before use, or fix the expression. |
| E104 | — | A symbol, label or event id is defined twice. | Rename one of them (labels are per domain; procedure-local labels are scoped to their .proc). |
| E105 | — | A directive is in the wrong place (e.g. an instruction before .main/.peri, .org, nested .proc). | Start each domain with .main or .peri; the PC always starts at 0. |
| E106 | — | .include failed. | Check the file name and the -I search directories. |
| E201 | `E_DESCRIPTOR_INDEX` | A number is out of range for its field. | Use a value inside the range the message gives (CSR addresses are 12 bits, service ids 1..15, lengths 1..32...). |
| E202 | `E_MOV_REGION_OR_RANGE` | Illegal MOV: wrong region direction, out-of-range bytes, overlapping same-region copy, or a constant not going to the scratchpad (E_CONST_DEST). | v31: constants go to MAIN_SCRATCHPAD first, then on to the ALU; MAIN_CSR_DATA_BUF is read-only for MOV; keep ranges inside 32 bytes and non-overlapping. |
| E203 | `E_ALU_SUBOP_UNDEFINED` | Illegal ALU operation or mode (signed/unsigned, shift amount 1..8). | Use a mode and shift amount the ISA allows; the numeric sub-operation codes come from the profile (alu_* keys). |
| E204 | `E_CSR_ACCESS_PERMISSION` | Illegal EXEC_CSR form. WRITE_BUF was renamed WRITE_SP in v31 (its source is the scratchpad). | Use WRITE_SP with a scratchpad range; READ_BUF/READ8 fill MAIN_CSR_DATA_BUF. |
| E205 | — | The branch condition is not defined. | Use one of the ConditionMap names; PROFILE_COND0 needs a profile that defines it. |
| E206 | `E_XFER_PREFIX` | Illegal EXEC_XFER / EXEC_PUB (address length, multi-byte WRITE, service id 0, range over 32 bytes, unsupported bus). | Follow the form in docs/ASM_SYNTAX.md section 5; service ids are 1..15. |
| E207 | `E_DESCRIPTOR_INDEX` | A descriptor table is full (more distinct descriptors than the profile allows). | Reuse identical forms (identical descriptors are shared) or raise the table depth in the profile if the hardware has it. |
| E208 | `E_EVENT_VECTOR_OR_ERET` | event_safe ('safe') used where it is not allowed: cascade BEGIN/END, BR.ERET, inside a cascade region. | Put 'safe' on an ordinary BR.COND outside any cascade. |
| E301 | — | A branch target is undefined or not an instruction. | Define the label in the same domain; a branch target must be an opcode byte. |
| E302 | `E_PC_RANGE` | The code is larger than the PC / code limit of the profile. | Shorten the program or give the profile the approved main_pc_width / peri_pc_width / max_code_bytes. |
| E303 | `E_PC_RANGE` | Execution can run off the end of the code or fall into a procedure. | End the flow with an unconditional branch (JMP). |
| E304 | `E_CASCADE_CFG` | Cascade structure error (nesting, step order, selector too large, branch inside the region). | A cascade is BEGIN, then blocks that each end in CASCADE_END i with i = 0,1,2...; nothing else may branch inside. |
| E305 | — | Procedure / call-graph error (recursion, undefined, falls off the end, branch into a body). | Procedures must not recurse and must end in RET or an unconditional branch. |
| E306 | — | softret scratch bytes are not enough or collide with your program. | Keep your data out of ret_slot_base / ret_stage_base ranges (profile), or use the inline call model. |
| E307 | — | This instruction does not belong to this domain. | Main and Peri have different instruction sets; move it under the right .main/.peri. |
| E308 | — | The constant pool is full or an offset is out of range. | Reduce the constants (identical ones are shared) or use the profile's const_pool_max if the hardware has more. |
| E309 | `E_PROFILE_MISSING` | A DeviceMap entry is used but not defined. | Add '.devmap i, I2C, addr'. |
| E310 | `BR_TARGET_UNREPRESENTABLE` | A branch target does not fit the 8-bit target_pc_byte (>255). Nothing is truncated. | Move the label into the first 256 bytes, or restructure; no long-branch opcode is invented. |
| E311 | `E_SRAM_PLACEMENT` | The Main/Peri SRAM windows overlap or do not fit the SRAM. | Fix sram_depth_words and the *_image_base_word / *_capacity_bytes keys of the profile. |
| E312 | `E_SECTION_LAYOUT` | An image is larger than its SRAM window. | Shrink the program or enlarge the window in the profile. |
| E313 | `E_PROFILE_MISSING` | The DeviceMap entry fields overlap or do not fit the entry. | Fix device_map_entry_bytes / device_map_bus_shift / device_map_addr_shift (the packing must come from the approved profile). |
| E314 | `E_LAYOUT_OFFSET_WIDTH` | An ImageLayout offset does not fit the sideband field width. | Raise layout_offset_bits to the width the hardware has, or shrink the image. |
| E315 | `E_EVENT_VECTOR_OR_ERET` | Event vector or BR.ERET problem (undefined or misplaced vector, ERET reachable in normal flow, handler that cannot reach ERET). | Put handlers after the main loop's JMP, enter them only through '.vector', and end every path in BR.ERET. |
| W401 | — | A procedure is never called (no code is generated). | Call it or remove it. |
| W402 | — | Unreachable instruction. | Remove it, or add the branch/vector that reaches it. |
| W403 | — | Peri cannot use softret; inline calls are used. | Informational. |
| W404 | — | The DeviceMap has a hole. | Define the missing entry or renumber. |
| W405 | `E_CASCADE_CFG` | Cascade exits differ. | Use one common exit label for all CASCADE_END of a cascade. |
| W410 | — | signed/unsigned given to a LOGIC operation. | Drop it; LOGIC has no signed mode. |
| W501 | `E_ALU_OPERAND_UNINIT` | ALU_OPA / ALU_OPB are not loaded on every path. | MOV a 2-byte value into both operands before the ALU operation. |
| W502 | `E_CSR_READBACK_SOURCE` | Bytes are read (scratchpad, CSR readback, WRITE_SP source) that are not written on every path. | Write them first, or declare them with .assume / a profile reset value. |
| W503 | — | ALU_OUT / ALU_STATUS read before any producing ALU operation. | Run the ALU operation first. |
| W504 | — | An ALU result is overwritten before it was moved out. | MOV ALU_OUT away before the next ALU operation. |
| W505 | `E_RESULT_CONSUME` | The result slot is consumed without testing PERI_RESULT_VALID, or twice. | BR.COND PERI_RESULT_VALID first, and consume once. |
| W506 | — | A flag branch without a preceding ALU operation. | Run CMP / the operation before BR.COND ALU_CMP_TRUE / ALU_OUT_OV16. |
| W507 | `E_PUBLISH_RANGE` | The handler consumes a different number of bytes than Peri publishes for the service. | Make publish and consume lengths equal (declare the contract: .service NAME = id, len=N). |
| W508 | `E_PUBLISH_RANGE` | EXEC_PUB publishes PERI_RX_BUF bytes that no EXEC_XFER has read in on every path. | READ the bytes into PERI_RX_BUF before publishing. |
| W510 | `E_SERVICE_DISPATCH` | A published service has no handler (and no explicit unknown-service path) in Main. | Add a handler comparing the service id, or an explicit unknown path. |
| W511 | `E_PUBLISH_RANGE` | The same service id is published with different lengths. | One service id = one payload length; allocate another id. |
| W512 | `E_EVENT_UNSAFE_LIVENESS` | A handler may overwrite state that the code after a 'safe' branch still reads. | Remove 'safe' there, let the handler use other bytes, or make it save and restore (hardware keeps no context). |
| W513 | `E_UNBOUNDED_WCET` | The event response time has no upper bound (no safe branch, or a foreground loop without one). | Put 'safe' on an ordinary BR.COND on every foreground loop if events must be answered in bounded time. |
| W514 | `E_SENSOR_BYTE_ORDER` | A big-endian (high byte first) 2-byte sensor value goes into the little-endian ALU without a byte swap. | Swap through the scratchpad with two 1-byte MOVs, then MOV the swapped pair into ALU_OPA/ALU_OPB. |
| W515 | `E_TIMER_START_FLOW` | A timer flag is tested on a path where the timer was never started. | Start the timer once before the wait loop (declare the start bit: .csrbit CSR[n] = timer_start). |
| W516 | `E_POLL_ARM_PRODUCER` | The poll result is tested without arming the evaluator and reading PERI_RX_BUF[0] first. | Arm the poll (.csrbit ... = poll_arm), then EXEC_XFER READ into PERI_RX_BUF[0], then test the result. |
| W517 | `E_PUBLISH_RANGE` | A publish or consume length differs from the service contract (.service ..., len=N). | Make the program match the contract, or fix the contract. |

---

## 11.3 常見組譯錯誤（實例）

以下取自範例 07（四個專案，分階段的故意錯誤）。在 `07_errors` 的複製資料夾執行。

### 11.3.1 讀檔階段（07a）

<!-- check: run session=tr rc=1 -->
```
$ asmc -I ../common a_directives.asm -o out/a
a_directives.asm:4: error E106: cannot include 'no_such_file.inc'
a_directives.asm:5: error E105: '.org' is not supported: the program counter starts at 0 and the image layout is fixed (spec 3.1)
a_directives.asm:10: error E104: label 'start' is already defined
asmc: 'asmc --explain E106' says what a code means and how to fix it (asmc --list-codes lists them all)
asmc: 3 error(s), 0 warning(s); nothing written
```

| 碼 | 症狀 | 原因 | 解法 |
|---|---|---|---|
| E106 | `cannot include '檔名'` | include 的檔案不存在，或不在 `-I` 資料夾裡 | 檢查檔名；命令列加 `-I 資料夾`；IDE 的專案設定加 include 路徑 |
| E105 | `'.org' is not supported` | v31 程式計數器固定從 0 開始、映像配置固定 | 刪掉 `.org`；每個定序器用 `.main`／`.peri` 開頭 |
| E104 | `label 'start' is already defined` | 同一個定序器裡標籤重複 | 改掉其中一個名字（程序內的標籤只在 `.proc` 內有效） |

### 11.3.2 單一指令（07b）

<!-- check: run session=tr rc=1 -->
```
$ asmc -I ../common b_instructions.asm -o out/b
b_instructions.asm:7: error E101: unknown instruction 'FROBNICATE'
b_instructions.asm:8: error E102: EXEC_CSR WRITE8 csr, imm8
b_instructions.asm:9: error E103: undefined symbol 'NOT_DEFINED' in 'NOT_DEFINED'
b_instructions.asm:9: error E102: CONST(expression[, width])
b_instructions.asm:10: error E201: immediate 300 is out of range (-128..255)
b_instructions.asm:11: error E202: MAIN_CONST_POOL can only be moved to MAIN_SCRATCHPAD (spec v31 5.1): load the constant into the scratchpad first, then MOV it on to ALU_OPA / ALU_OPB
b_instructions.asm:12: error E202: MAIN_CSR_DATA_BUF cannot be a MOV destination: since spec v31 (5.1) it is a read-back buffer that only EXEC_CSR READ8 / READ_BUF writes. ...
b_instructions.asm:13: error E202: MOV between overlapping ranges of one region is illegal (spec v31 5.2: no memmove semantics). Use ranges that do not overlap, or copy through another region
b_instructions.asm:14: error E203: EQ / NE require signed_mode=0 (spec 6.5)
b_instructions.asm:15: error E201: shift amount 9 is out of range (1..8)
b_instructions.asm:16: error E204: EXEC_CSR WRITE_BUF no longer exists: spec v31 (4.3) renamed it WRITE_SP and changed its data source. ...
b_instructions.asm:17: error E205: undefined symbol 'NO_SUCH_CONDITION' in 'NO_SUCH_CONDITION'
b_instructions.asm:17: error E205: unknown branch condition 'NO_SUCH_CONDITION'
b_instructions.asm:18: error E307: EXEC_PUB is a Peri instruction
b_instructions.asm:19: error E208: event_safe is only legal on an ordinary branch (spec v31 7.2, 16.7): CASCADE_BEGIN / CASCADE_END is never an event checkpoint. Remove 'safe'; put it on a later ordinary BR.COND (or JMP)
b_instructions.asm:26: error E206: MultiByte WRITE is illegal in the baseline (no PERI_TX_BUF, spec 8.5)
b_instructions.asm:27: error E201: service_id 0 is out of range (1..15)
asmc: 'asmc --explain E101' says what a code means and how to fix it (asmc --list-codes lists them all)
asmc: 17 error(s), 0 warning(s); nothing written
```

（兩行很長的訊息以 `...` 截斷。）

| 碼 | 症狀 | 原因 | 解法 |
|---|---|---|---|
| E101 | `unknown instruction` | 拼錯指令或指示詞 | 對照語法；指示詞以 `.` 開頭 |
| E102 | 訊息直接寫出正確格式，例如 `EXEC_CSR WRITE8 csr, imm8` | 運算元格式錯 | 照訊息的格式改 |
| E103 | `undefined symbol` | 名稱沒定義（或拼錯） | 用 `.equ`／`.csr`／`.service`／`.const` 先定義；忘了 `.include "defs.inc"` 也會這樣 |
| E201 | `out of range` | 數值超出欄位範圍（立即值 -128..255、移位 1..8、service id 1..15…） | 用訊息給的範圍內的值 |
| E202 | 常數池只能搬到 scratchpad／`MAIN_CSR_DATA_BUF` 不能當 MOV 目的地／同一區域範圍重疊 | v31 的 MOV 規則 | 常數先搬到 `MAIN_SCRATCHPAD` 再進 ALU；要寫 CSR 的資料放在 scratchpad 用 `WRITE_SP`；重疊的搬移改經另一個區域 |
| E203 | `EQ / NE require signed_mode=0` | ALU 模式不合法 | EQ／NE 用 unsigned |
| E204 | `EXEC_CSR WRITE_BUF no longer exists` | v24 寫法 | 改成 `WRITE_SP`（ptr 指向 scratchpad），或用 `asmc --upgrade-v24`（第 10 章 10.1.8） |
| E205 | `unknown branch condition` | 條件名稱不存在 | 用定義過的條件 |
| E206 | `MultiByte WRITE is illegal` | 基準硬體沒有 PERI_TX_BUF | 改成單位元組寫入 |
| E208 | `event_safe is only legal on an ordinary branch` | `safe` 放在 CASCADE 上 | 把 `safe` 放到後面一般的 `BR.COND`／`JMP` |
| E307 | `EXEC_PUB is a Peri instruction` | 指令放錯定序器 | 移到 `.peri` 段 |

### 11.3.3 控制流（07c）

<!-- check: run session=tr rc=1 -->
```
$ asmc -I ../common c_flow.asm -o out/c
c_flow.asm:5: error E315: the handler of event 0 ('handler_a') never reaches a BR.ERET: every normal exit of a handler must be BR.ERET (there is no other way back to the interrupted code)
c_flow.asm:5: warning W513: event response time of the Main domain is unbounded: ...
c_flow.asm:6: error E315: event 1: the vector label 'nowhere' is not defined in the Main code (a handler label must be in this domain's own flow, not inside a .proc)
c_flow.asm:8: error E301: undefined label 'missing'
c_flow.asm:9: warning W402: unreachable instruction 'BR.ERET'
c_flow.asm:11: error E304: CASCADE_BEGIN selector 1 exceeds the last block index 0 of its region
c_flow.asm:17: error E304: CASCADE_END block index 5 where 1 is expected (fault_cascade_step_mismatch)
c_flow.asm:17: error E304: CASCADE_END without a matching CASCADE_BEGIN (fault_cascade_end_without_begin)
c_flow.asm:25: error E309: DeviceMap[3] is not defined (use .devmap)
asmc: 'asmc --explain E315' says what a code means and how to fix it (asmc --list-codes lists them all)
asmc: 7 error(s), 2 warning(s); nothing written
```

| 碼 | 症狀 | 原因 | 解法 |
|---|---|---|---|
| E315 | handler `never reaches a BR.ERET`／向量標籤不存在 | 事件處理程序沒有用 `BR.ERET` 結束，或 `.vector` 指到不存在的標籤 | 每個處理程序的出口都用 `BR.ERET`；標籤要在同一個定序器、不能在 `.proc` 內 |
| E301 | `undefined label` | 分支目標不存在 | 補上標籤或改名 |
| E304 | CASCADE 選擇值超出／索引不符／END 沒有 BEGIN | CASCADE 區塊結構錯 | 讓選擇值不超過最後一個區塊；BEGIN 與 END 成對、索引依序 |
| E309 | `DeviceMap[3] is not defined` | EXEC_XFER 用了沒定義的裝置 | 用 `.devmap` 定義，或用硬體描述產生 |
| W513 | 事件回應時間無上界 | 前景迴圈沒有帶 `safe` 的分支 | 在每個前景迴圈的一般 `BR.COND` 加 `safe`（要回應事件時） |
| W402 | `unreachable instruction` | 指令永遠執行不到 | 刪掉，或修正前面的分支 |

### 11.3.4 呼叫圖（07d）

E305 `recursive CALL`（11.1 的例子）：呼叫圖必須無環，深度與 WCET 才有上界。**解法**：把遞迴改成迴圈。

### 11.3.5 警告一次太多（範例 06）

- **症狀**：問題面板一堆 W5xx。
- **原因**：資料流檢查（W501～W517）預設開啟，會指出「某條路徑上沒寫過就讀」之類的狀況。
- **解法**：逐一修正（`--explain` 有修法）；確定沒問題的碼可以 `--no-warn 碼`（IDE：專案設定 `suppress = 碼`）；暫時不看可以 `--dataflow off`（IDE：建置 → 資料流檢查）。範例 06 實測：預設 31 個警告，`--dataflow off` 剩 8 個，`--no-warn W501` 剩 26 個（第 10 章 10.1.6）。
- **反過來**：`--werror` 或 `--dataflow error` 讓警告變成建置失敗，且**什麼都不寫**（`asmc: 0 error(s), 31 warning(s); nothing written`、結束碼 1）。

---

## 11.4 模擬器的 fault 與燒錄檔的問題

### 11.4.1 問題的三類

| 類別 | 意思 | 從哪裡來 | 在哪裡看到 |
|---|---|---|---|
| **A** 不合法的編碼 | 這些位元寫不成任何指令 | 燒錄檔的位元組壞了 | `asmsim --decoded` 的 `!!` 行、`asmdis` 的 D201、IDE 的 Decoder 面板 |
| **B** 合法但違反規格 | 寫得出指令，但超出硬體能做的範圍 | 燒錄檔的位元組壞了 | `!!` 行、`asmdis` 的 D205／spec error |
| **C** 執行時的狀態 | 指令本身沒錯，執行當下的狀態不允許（例如結果槽是空的） | 程式邏輯 | 模擬器 fault（`stopped: fault …`）、IDE 狀態面板與時間軸 |

### 11.4.2 模擬器的 fault 碼

| fault | 意思 |
|---|---|
| `fault_pc_out_of_code` | PC 超出程式碼，或指令缺第二個位元組／位址位元組 |
| `fault_opcode` | opcode 沒有對應的處理 |
| `fault_desc_index` | 描述子索引超出它的表 |
| `fault_desc_reserved` | 描述子保留位元不為 0、保留的型別／運算／區域、READ 指標 bit 7:5 不為 0、ALU 編碼未指定、移位位數不在 1..8、EQ／NE 用了 signed |
| `fault_range` | `ptr + len` 超出 32（CSR MultiByte、EXEC_XFER、EXEC_PUB） |
| `fault_mov_region` | 區域不能當來源／目的；常數池搬到 scratchpad 以外 |
| `fault_mov_range` | 範圍超出區域；ALU 運算元不是 offset 0、len 2 |
| `fault_mov_overlap` | 同一區域內範圍重疊（或 profile 不允許同區域搬移） |
| `fault_csrbuf_invalid` | 讀到未完成 READ 的 `MAIN_CSR_DATA_BUF` 位元組（`csr_buf_valid` 開啟時） |
| `fault_slot_not_valid` | 從沒有有效結果的結果槽 MOV |
| `fault_cond_undefined` | 分支條件沒有定義 |
| `fault_branch_target` | 分支目標、cascade 目標或返回 PC 超出程式碼 |
| `fault_nested_cascade` | cascade 中再 CASCADE_BEGIN |
| `fault_cascade_end_without_begin` | 沒有 cascade 卻 CASCADE_END |
| `fault_cascade_step_mismatch` | CASCADE_END 的索引與目前步數不符 |
| `fault_bad_eret_context` | 不在處理程序中執行 BR.ERET |
| `fault_event_vector` | 事件向量超出程式碼 |
| `fault_peri_csr_multibyte` | Peri 用了 MultiByte 的 EXEC_CSR |
| `fault_peri_csr_read` | Peri 用了 READ8 |
| `fault_publish_service` | 發佈 service id 0 |
| `fault_xfer_multibyte_write` | EXEC_XFER MultiByte WRITE |
| `fault_dev_undefined` | DeviceMap 項目不在映像內 |
| `fault_csr_unmapped` | 存取未定義的 CSR（只在 `sim.unmapped_csr = fault` 時） |

（給開發者：`docs/SIM_VS_SPEC.md` 有同一張表與規格的對照。）

fault 發生時，預設只停**發生 fault 的那個定序器**，另一個繼續跑（參數 `sim.fault_stops = domain`；改成 `all` 就兩個一起停）。IDE「狀態」面板有「清除 Main 錯誤」／「清除 Peri 錯誤」按鈕，讓它從原 PC 重試；情境腳本用 `fault_clear main|peri`。

### 11.4.3 實例：三種執行時 fault（範例 08）

<!-- check: run session=tr rc=0 -->
```
$ cd ../08_runtime_faults
$ asmsim -I ../common faults.asm --profile faults.profile --env faults_env.cfg --scenario fault_slot.scn
faults.asm:33: warning W505: PERI_RESULT_SLOT is consumed here, but not every path to this MOV has tested BR.COND PERI_RESULT_VALID since the last consume (the slot may be empty)
faults.asm:39: warning W502: MAIN_CSR_DATA_BUF[8..9] is read here, but 2 of its bytes are not written on every path (write it first, or declare it with .assume / a profile reset value)
     stop: fault at cycle 71138 (Main fault at pc 18: fault_slot_not_valid (MOV from PERI_RESULT_SLOT while it holds no result))
ok   line 4: Main fault is fault_slot_not_valid (was fault_slot_not_valid)
ok   line 5: Main pc is empty_slot (was 18)
     stop: cycle_limit at cycle 76138
     stop: condition at cycle 99716 (until main.halted)
ok   line 12: the retried MOV consumed the byte
ok   line 13: and the program finished
ok   line 14: main.faulted == 0
scenario: PASS (5 checks, 0 failures)
$ asmsim -I ../common faults.asm --profile faults.profile --env faults_env.cfg --scenario fault_csr.scn
...（同樣兩個警告）
     stop: fault at cycle 102756 (Main fault at pc 20: fault_csr_unmapped (CSR 2032 is not defined))
...
scenario: PASS (2 checks, 0 failures)
$ asmsim -I ../common faults.asm --profile faults.profile --env faults_env.cfg --scenario fault_buf.scn
...
     stop: fault at cycle 135590 (Main fault at pc 23: fault_csrbuf_invalid (MOV from MAIN_CSR_DATA_BUF bytes whose EXEC_CSR READ did not complete (csr_buf_valid, spec v31 4.3): a failed readback must not be consumed))
...
scenario: PASS (2 checks, 0 failures)
```

（這三個情境腳本「預期」會 fault，所以 PASS。）

| fault | 症狀 | 原因 | 解法 |
|---|---|---|---|
| `fault_slot_not_valid` | Main 停在取用結果槽的 MOV | 結果槽是空的（Peri 還沒發佈，或已經被取走）；組譯時的 **W505** 就是在預告 | 取用前先 `BR.COND PERI_RESULT_VALID` 等它有效 |
| `fault_csr_unmapped` | `CSR 2032 is not defined` | 寫了環境檔沒定義的 CSR（0x7F0 = 2032），而環境檔設了 `[sim] unmapped_csr = fault` | 在環境檔／硬體描述定義這個 CSR，或改正位址 |
| `fault_csrbuf_invalid` | MOV 從 `MAIN_CSR_DATA_BUF` 時 fault | 那些位元組沒有被成功的 `EXEC_CSR READ` 寫過；組譯時的 **W502** 就是在預告 | 先 `READ8`／`READ_BUF` 再讀 buffer |

### 11.4.4 實例：燒錄檔壞了（範例 16）

<!-- check: run session=tr rc=1 -->
```
$ cd ../16_error_showcase
$ asmsim -I ../common showcase.asm --eeprom burned/showcase_bad.eeprom.bin --decoded
...（4 個組譯警告）
stopped: fault at cycle 26138 - Main fault at pc 1: fault_slot_not_valid (MOV from PERI_RESULT_SLOT while it holds no result)
Main FAULT fault_slot_not_valid at pc 1: MOV from PERI_RESULT_SLOT while it holds no result
Main (decoded from the EEPROM; the number is the cycles of reading it over the I2C bus):
     000  @0000  80        MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA              7902  ; MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA
     001  @0001  81        MOV PERI_RESULT_SLOT[0..1] -> MAIN_SCRATCHPAD[2..3]    7902  ; MOV PERI_RESULT_SLOT[0..1] -> MAIN_SCRATCHPAD[2..3]
  !! 002  @0002  C0        ; ALU                                             6080  ; ALU ADD unsigned
        the assembler produced: ALU ADD unsigned
        A (not a legal encoding): the numeric sub-operation code is not assigned by the target profile (reserved encoding)
     003  @0003  40        JMP hold                                          6687  ; JMP hold
  !! 004  @0004  82        MOV MAIN_SCRATCHPAD[31..32] -> ALU_OPB            7902  ; MOV MAIN_SCRATCHPAD[4..5] -> ALU_OPB
        the assembler produced: MOV MAIN_SCRATCHPAD[4..5] -> ALU_OPB
        B (a legal encoding that breaks a rule of the spec): MAIN_SCRATCHPAD source range exceeds the region (32 bytes)
     005  @0005  40        JMP hold                                          6687  ; JMP hold
Peri (decoded from the EEPROM; the number is the cycles of reading it over the I2C bus):
  !! 000  @0017  E0 3B     EXEC_XFER READ dev=0, len=2, ptr=31, ext=[0x3B]   10334  ; EXEC_XFER READ dev=0, len=2, ptr=0, ext=[0x3B]
        the assembler produced: EXEC_XFER READ dev=0, len=2, ptr=0, ext=[0x3B]
        B (a legal encoding that breaks a rule of the spec): ptr + len exceeds PERI_RX_BUF (32 bytes)
     002  @0019  80        EXEC_PUB service=1, src=0, len=2                  6687  ; EXEC_PUB service=SENSOR, src=0, len=2
     003  @001A  40        JMP idle                                          6687  ; JMP idle
3 instruction(s) differ from what the assembler produced; problems in the bytes: A 1, B 2
$ asmdis --eeprom burned/showcase_bad.eeprom.bin --check -o bad.asm
decode error D201 Main pc 2 (line 9): the numeric sub-operation code is not assigned by the target profile (reserved encoding)
decode error D205 Main pc 4 (line 12): MAIN_SCRATCHPAD source range exceeds the region (32 bytes)
decode error D205 Peri pc 0 (line 19): ptr + len exceeds PERI_RX_BUF (32 bytes)
spec error E201 line 12: MAIN_SCRATCHPAD range 31..32 is outside 0..31
spec error E206 line 19: ptr + len exceeds PERI_RX_BUF (32 bytes)
check: FAILED - 3 decode error(s), 2 spec error(s), 0 warning(s), it does not assemble
```

- **症狀**：`--decoded` 有 `!!` 行、最後一行 `N instruction(s) differ`，結束碼 1。
- **原因**：燒錄檔的位元組和組譯結果不同（燒錄錯、傳輸錯、拿錯檔案）。
- **解法**：重新產生燒錄檔（`asmc --eeprom`），燒錄後用 `asmsim 原始碼 --verify-eeprom 燒錄檔` 比對（第 10 章 10.2.7）。

### 11.4.5 反組譯的 D 碼

| 碼 | 嚴重度 | 意思 |
|---|---|---|
| D201 | 致命 | A：不合法的指令編碼（保留位元非零、保留的運算碼、索引超出表格…）；該行輸出成註解，後面的仍照常解碼 |
| D202 | 備註 | 指令合法，但有被忽略的位元（例如 `addr_len = 0` 時非零的 `xfer_addr`）；文字不含它 |
| D203 | 致命 | 分支目標不在指令起點上 |
| D205 | 致命 | B：編碼合法但違反規格（MOV 範圍、區域方向、目標在程式外、DeviceMap 項目不存在…）；照常輸出指令 |

（給開發者：完整說明在 `docs/DISASM.md`。）有 D201 時，輸出裡那一行是註解，所以**不能**保證重新組譯回同一份燒錄檔。

### 11.4.6 燒錄檔語法沒錯、內容卻錯了

- **症狀**：`asmdis --check` 說 `OK … identical image`，但程式結果不對。
- **原因**：例如常數池的某個位元組被改了：每個位元組仍然「合法」，反組譯器看不出來（範例 15 的 `bad_constant`）。
- **解法**：要和**原始程式**比對才抓得到：

<!-- check: run session=tr rc=1 -->
```
$ cd ../15_eeprom_images
$ asmsim ../14_main_peri_sim/main_peri.asm -I ../common --verify-eeprom bad_constant.eeprom.bin
EEPROM image bad_constant.eeprom.bin (139 bytes) against ../14_main_peri_sim/main_peri.asm:
  main.const   @0066  expected 00, burned 05
  Main 00C @000C: decodes to  MOV MAIN_CONST_POOL[0..1] -> MAIN_SCRATCHPAD[16..17]   ; const 05 00
               should be   MOV MAIN_CONST_POOL[0..1] -> MAIN_SCRATCHPAD[16..17]   ; const 00 00   ; MOV MAIN_CONST_POOL[@GYRO_BIAS] -> MAIN_SCRATCHPAD[16..17]
MISMATCH: 139 byte(s) compared, 1 differ, 1 instruction(s) differ
```

---

## 11.5 命令列的常見錯誤

### 找不到 defs.inc

- **症狀**：
  <!-- check: run session=tr cd=sample/01_hello_csr rc=1 -->
  ```
  $ asmsim hello.asm
  hello.asm:3: error E106: cannot include 'defs.inc'
  ```
  結束碼 1。
- **原因**：範例的 `defs.inc` 在 `sample/common/`；IDE 的專案檔已設好，命令列要自己給。
- **解法**：加 `-I ../common`（`asmc`、`asmsim` 都一樣）。

### 無法寫入輸出檔

- **症狀**：結束碼 2，第一行說哪一個檔案寫不進去、為什麼。例如在 Rocky Linux 上直接在唯讀的範例資料夾裡建置：
  <!-- check: skip reason="needs the read-only sample folder of the RPM" -->
  ```
  $ cd /usr/lib64/assemblycore-ide/sample/01_hello_csr
  $ asmc -I ../common hello.asm -o out/hello
  asmc: cannot write out/hello.main.bin: cannot make the folder out: Permission denied
  asmc: could not write an output file; the build stopped there
  ```
  或者路徑上有一個同名的**檔案**擋住（這裡 `out` 是一個檔案，不是資料夾）：
  <!-- check: write file=out text='this is a file, not a folder' -->
  <!-- check: run session=tr cd=sample/01_hello_csr rc=2 -->
  ```
  $ asmc -I ../common hello.asm -o out/hello
  asmc: cannot write out/hello.main.bin: cannot make the folder out: ...
  asmc: could not write an output file; the build stopped there
  ```
  （`...` 是作業系統給的原因，各系統的文字不同，Linux 是 `Not a directory`。）
- **原因**：`-o` 指到的地方沒有寫入權限（RPM 安裝的 `sample`、`guide` 是唯讀的；Windows 的 `C:\Program Files` 之類的系統資料夾也是），或路徑上有同名的檔案。**資料夾不存在不是原因**：工具會自己建立（第 10 章 10.0.3）。
- 寫到第一個失敗的檔案就停下，後面的檔案都不寫；`-> 檔名` 只對真的寫成的檔案印出。其他工具（`asmsim --trace`／`--record`…、`asmdis -o`、`asmhw gen`／`import`、`asmblk gen`）相同，訊息開頭換成該工具的名稱。
- **解法**：把範例複製到自己的資料夾再建置（第 10 章 10.0.2），或讓 `-o` 指到有寫入權限的位置；擋路的檔案改名或刪掉。

### 檔案不存在

- **症狀**：`asmsim: cannot read nofile.asm`，結束碼 2。
- **解法**：檢查檔名與目前資料夾。

### 只給燒錄檔，環境檔卻說找不到 CSR

- **症狀**：
  <!-- check: run session=tr cd=sample/15_eeprom_images excerpt rc=1 -->
  ```
  $ asmsim --eeprom good.eeprom.bin --env ../14_main_peri_sim/main_peri_env.cfg --cycles 100000
  ../14_main_peri_sim/main_peri_env.cfg: line 15 [csr POLL_MASK]: no addr, and the program defines no .csr named 'POLL_MASK'
  ...
  ```
  結束碼 1。
- **原因**：環境檔用**名稱**指定 CSR（沒寫 `addr`），名稱要從程式取得；燒錄檔裡沒有名稱。
- **解法**：同時給原始碼：`asmsim ../14_main_peri_sim/main_peri.asm -I ../common --eeprom good.eeprom.bin --env … --params … --scenario …`（第 10 章 10.2.7，情境腳本 PASS）。

### 參數錯誤

- **症狀**（結束碼 2，什麼都不執行）：
  - `latency.alu: -5 is outside 0..100000`：超出範圍。
  - `unknown parameter 'latency.foo' (asmsim --list-params lists them)`：名稱打錯。
  - `fetch.source: 'flash' is not one of eeprom | sram | frontend`：選項不存在。
- **解法**：用 `asmsim --list-params` 查正確的名稱與範圍，或第 7 章 7.7.3 的表。`asmc --param` 的檢查相同。

### 重播的裝置收到錄製裡沒有的交易

- **症狀**：`asmsim --replay …` 停下，最後一行 `replay mismatch: 裝置: …`，結束碼 3。例如錄製用完了：`the recording has no more transactions (6 used); the program sent R 0x43/1 len 6`；或程式送的交易不同：`transaction 5 of the recording is R 0x43/1 len 6 (cycle 469291); the program sent R 0x43/1 len 4`（第 6 章 6.6.4 的兩個實例）。
- **原因**：程式送出的交易（暫存器、長度、讀寫、寫入值）和錄製檔的下一筆不同，或錄製已用完。
- **解法**：程式改過就重新錄製（`--record`）；或加 `--replay-mismatch virtual`（IDE／硬體描述：`on_mismatch=virtual`），讓裝置從那裡起改用自己的模型回答。

### v24 升級後無法組譯

- **症狀**：`asmc --upgrade-v24 …` 最後 `Assembling the upgraded files: FAILED`，並有 `cannot read 'defs.inc' … the bytes it uses were not taken into account`。
- **原因**：沒有給 `-I`，工具讀不到 include 的檔案，無法判斷哪些 scratchpad 位元組已被使用。
- **解法**：`asmc -I ../common --upgrade-v24 up old.asm`（第 10 章 10.1.8，結果 `OK`）。**不要**沿用失敗那次的輸出：刪掉輸出資料夾重跑。

### `asmhw gen` 覆蓋了共用檔

- **症狀**：執行 `asmhw gen board.achw` 後，原本手寫的定義檔被改掉。
- **原因**：沒有 `-o` 時，`gen` 寫到描述裡 `include_file`／`env_file` 指定的檔案，**已存在的會被覆蓋**；`asmhw import --inc X` 建立的描述會指向 X。
- **解法**：`gen` 加 `-o 前綴`，或先改掉描述裡的 `include_file`／`env_file`。檔案在版本控制下時可用 `git checkout -- 檔案` 還原。

---

## 11.6 IDE 的常見問題

### 時間軸只跑了幾條指令

- **症狀**：沒在除錯時，模擬器分頁的時間軸說「Main：11 條指令，Peri：0 條指令；停在週期 100000」，但程式明明更長。
- **原因**：時間軸的分析模式最多跑「週期上限」（預設 100000）；預設每道指令都要先從 I2C EEPROM 讀出（數千週期）。
- **解法**：把週期上限調大（最多 20000000），或把 `fetch.read_mode` 改成 `instant` 只看執行時序（第 7 章 7.4.5）。

### 按 F5 之後很久都沒到中斷點

- **症狀**：模擬器一直在跑，週期數慢慢增加。
- **原因**：`sim.speed` 預設每秒 1000 週期（為了能看清楚）；範例 01 要 38 萬週期才到中斷點。
- **解法**：除錯工具列「速度：」選「全速」，或 `Ctrl+Alt+↑` 加快（第 7 章 7.6.2）。速度不影響程式的行為與時序。

### 參數不是初始值，卻沒有改過

- **症狀**：開了一個沒有 `.simparams` 的專案，狀態列卻顯示「參數：N 項已更改」，ISA Top 某些 ⚙ 是琥珀色。
- **原因**：專案沒有參數檔時，IDE 保留**上一個專案**的參數值。
- **解法**：「所有參數」視窗按「全部還原」，或重新啟動 IDE。要固定一組參數，就「另存為...」存成這個專案的 `.simparams`。

### `.simparams` 裡手寫的註解不見了

- **症狀**：在 IDE 裡存檔後，自己寫的 `;` 註解消失。
- **原因**：IDE 每次存檔都依介面語言重寫所有註解。
- **解法**：說明寫在 `KEY.note = …`，它會保留。

### 點 Decoder 方塊沒反應

- **症狀**：狀態列顯示「請先開始除錯，才看得到 Main decoder 在哪一行」。
- **原因**：沒在除錯，沒有「正在執行的那一行」。
- **解法**：先按 F5。ISA Top 的數值也只在除錯中才有（沒在除錯時都是「-」）。

### ISA Top 拖曳方塊放不下去

- **症狀**：編輯版面時預覽框是紅色，放開後方塊回到原位。
- **原因**：離其他方塊不到 20 單位、進入裝置卡片區，或超出左邊／上邊。
- **解法**：拖到綠色的位置；版面太擠時先把其他方塊移開。要回到原樣：版面 ▾ →「重設版面」或「改用內建版面」。

### 時間軸上有斜線「事件缺漏」

- **症狀**：即時模式的時間軸有斜線區段，摘要說「有 N 段模擬器跑得太快、沒能全部記錄（斜線）」。
- **原因**：全速時一次更新送不完所有事件。
- **解法**：把速度調慢，再跑一次需要完整紀錄的那一段。

### 無法倒轉到很早的週期

- **症狀**：在時間軸很早的位置雙擊，沒有回到那裡，或時間軸前段已經沒有資料。
- **原因**：倒轉用的快照每 10,000 週期一個、保留 500 個（約 500 萬週期）；軌跡緩衝預設只保留最近 60,000 條指令（設定 `trace.rows`）。
- **解法**：在想看的位置附近下中斷點，重新開始除錯；軌跡緩衝的大小由設定鍵 `trace.rows` 決定（1,000～2,000,000），但它**不在**設定對話框裡，要改只能直接編輯 IDE 的設定檔（未確認：本手冊沒有實測這個做法）。

### 卡片標題寫「（硬體已變更：重新開始 Debug 才會套用）」

- **原因**：除錯中改了硬體描述，執行中的模擬器還是舊的設定。
- **解法**：停止（Shift+F5）再 F5。

### CH341 連線失敗

- **症狀**：F5 後跳出「連線失敗」對話框，列出「連線 名稱（類型）：原因」與「受影響的裝置：…」，問「要讓這些裝置改用虛擬 I2C 模組繼續模擬嗎？」，按鈕「改用虛擬 I2C 模組」／「停止模擬」。
- **原因**：沒接 CH341、驅動沒裝，或 `CH341DLLA64.DLL` 不在（IDE **不附**這個 DLL，它隨沁恆 CH341 驅動安裝）。
- **解法**：安裝驅動並接上轉接器；或選「改用虛擬 I2C 模組」繼續（卡片變琥珀色，標籤「虛擬（CH341 #0 失敗）」）。已經寫到真實 sensor 的設定不會帶過去。（本手冊撰寫時沒有接硬體實測（未確認）。）

### Windows：缺少 DLL、程式打不開

- **症狀**：在沒有安裝 Visual Studio 的電腦開 IDE 或工具，提示缺 `msvcp140.dll`、`vcruntime140.dll` 等。
- **原因**：只複製了 exe，或發佈資料夾少了 VC++ 執行階段（第 0 章 0.1.3：5 個 DLL 必須和 exe 在同一個資料夾）。
- **解法**：重新複製**整個**發佈資料夾（第 0 章 0.1.2）。

**開發用（需要 Python 3 與原始碼儲存庫）**：建置發佈資料夾的人可以在儲存庫根目錄執行 `python3 tools/check_dist.py`（只讀檔、不改任何東西）檢查發佈資料夾缺不缺 DLL。這個腳本不在發佈資料夾裡。

<!-- check: run repo excerpt rc=0 -->
```
$ python3 tools/check_dist.py
/mnt/d/swork/AssemblyCore/dist/msvc2026: 25 program(s) and DLL(s) read, 55 DLL name(s) imported
  in the folder: 9
  Windows:       46
...
OK       every DLL is in the folder or part of Windows
```

（省略的一行說 `CH341DLLA64.DLL` 不在資料夾裡：它隨沁恆 CH341 驅動安裝，只有接 CH341 時才需要，見第 6 章。）有缺的時候，`python3 tools/check_dist.py --fix` 會從本機 Visual Studio 的 redist 資料夾補上（本手冊撰寫時沒有缺，未實際執行 `--fix`）。

### 開發用：Windows 上自動化測試（offscreen）的畫面文字都是方框

只和在 Windows 上執行 IDE 自動化測試的開發者有關。

- **原因**：Qt 的 offscreen 平台在 Windows 上找不到字型。
- **解法**：設環境變數 `QT_QPA_FONTDIR` 指到 `%WINDIR%\Fonts`。在 cmd 裡要寫 `set "QT_QPA_PLATFORM=offscreen"`（引號包住整段），否則平台名稱會多一個空白（`offscreen `）、程式以結束碼 9 結束。

### Rocky Linux 8

- **症狀 1**：`ldd /usr/bin/assemblycore-ide` 說找不到 Qt 函式庫。**原因**：`ldd` 誤判（把捷徑的資料夾當成 `$ORIGIN`）；**實際執行正常**，不用處理。
- **症狀 2**：啟動失敗時 Qt 印出「xcb-cursor0 or libxcb-cursor0 is needed」。**原因**：這個提示不代表真的缺：Qt 只在系統路徑找，不看套件自帶的資料夾。請看前面真正的錯誤訊息。
- **症狀 3**：從 Ubuntu 等較新系統編出來的程式在 Rocky 8 上無法執行。**原因**：需要 glibc 2.38，Rocky 8 只有 2.28。**解法**：用 RPM 套件安裝（`sudo dnf install ./assemblycore-ide-2026.12.14-1.el8.x86_64.rpm`，不需要網路）。
- 未驗證：真正的 Rocky 8.10 桌面（實際開視窗、中文字型、輸入法）（未確認）。
