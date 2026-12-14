# 第 9 章 範例導覽

`sample/` 資料夾有 25 個編號範例（範例 07 拆成 4 個專案，所以共 27 個 `.acproj`；範例 15 沒有專案檔，只有燒錄檔）。這一章逐一說明：它示範什麼、有哪些檔案、怎麼開、開了要看什麼、對應哪一章。最後一節用 `check_samples.py` 一次驗證全部範例。

## 9.1 共同的開法與注意事項

**開啟範例專案：一律先複製**

`sample` 裡的範例是原件：Rocky Linux 上它是唯讀的（`/usr/lib64/assemblycore-ide/sample`，建置寫不了 `out/`），Windows 上直接修改也會弄髒原件。所以不要用「開啟專案...」直接開 `sample` 裡的 `.acproj`，改用新增專案精靈複製一份：

1. 檔案(F) → 新增專案(N)…（Ctrl+Shift+N），或在歡迎頁的「範例專案」清單按兩下一個範例。
   → 「新增專案」對話框第 1 頁 **起點**。
2. 在 **範例專案** 群組選要看的範例（例如 `14 main peri sim`），按 **下一個(N) ＞**。
3. 第 2 頁 **名稱與位置**：名稱已經填好（可以改），**位置** 選你自己的資料夾，按 **下一個(N) ＞**。
4. 第 3 頁 **摘要** 列出要複製的檔案，按 **建立**。
   → 範例資料夾裡的所有檔案（不含 `out*` 資料夾與 `.bak`）複製到新資料夾；範例用到的 `sample/common` 也一起複製進新專案（專案檔的 include 路徑改成 `common`）。專案自動開啟並建置：專案樹列出原始碼、環境檔（`.cfg`）、情境腳本（`.scn`）等，結果在「問題（Problems）」與「輸出（Output）」面板。

精靈每一步的畫面說明見第 2 章 2.2。命令列的做法：把整個 `sample` 複製成 `ac_work` 再操作（第 10 章 10.0.2）。

**注意**

- 多數範例 `.include "defs.inc"`，這個檔案在 `sample/common/`。專案檔已經把它加進 include 路徑；在命令列要自己加 `-I ../common`（少了會得到 `error E106: cannot include 'defs.inc'`，見第 11 章）。
- 用精靈複製的專案有自己的一份 `common/defs.inc`，可以放心改。命令列的 `ac_work` 裡，`common/defs.inc` 是所有範例共用的：範例 README 裡「改一下看警告」的練習，做完請復原。
- 複製出來的資料夾裡的 `out_sampleNN/`、`out/` 是建置輸出，可以刪掉，重新建置就會產生。
- 範例 18～25 的定義來自 `board.achw`（硬體描述），產生的 `board.gen.inc`、`board.gen.env.cfg` **不要手改**，改 `board.achw` 再重新產生（第 10 章 `asmhw gen`）。

## 9.2 範例總表

| 範例 | 主題 | 建置結果 | 對應章節 |
|---|---|---|---|
| 01_hello_csr | 最小的 Main 程式：CSR 寫入、ALU 迴圈、WRITE_SP | 0 錯誤 0 警告 | 第 2、7 章 |
| 02_imu_gyro | 完整 Main + Peri：輪詢、讀陀螺儀、發佈、取用 | 0 警告 | 第 3、7 章 |
| 03_call_models | 呼叫模型 inline 與 softret 的大小與週期 | 0 警告 | 第 10 章（`--call-model`） |
| 04_alu_cascade | 所有 ALU 族、常數池、CASCADE | 0 警告 | 第 7 章（ALU 方塊） |
| 05_events | 硬體事件、`safe` 分支、`BR.ERET` | 0 警告 | 第 7 章（時間軸「事件」） |
| 06_diagnostics | 31 個警告、資料流檢查、suppress、werror | 0 錯誤 31 警告 | 第 10、11 章 |
| 07a～07d_errors | 故意的組譯錯誤，分四個階段 | 建置失敗（07a 3 錯誤、07b 17、07c 7 錯誤 2 警告、07d 1） | 第 11 章 |
| 08_runtime_faults | 執行時的 fault（三種模式） | 2 警告（W505、W502） | 第 11 章 |
| 09_profile_artifacts | 非預設目標 profile 與所有輸出檔 | 0 警告 | 第 10 章（`--profile`、`--artifacts`） |
| 10_multi_file | 多檔專案、跳到定義、重新命名 | 0 警告 | 第 2 章 |
| 11_hardware_designer | 程式不寫定義，全部來自 `board.achw` | 0 警告 | 第 3 章、第 10 章（`asmhw`） |
| 12_block_files | 積木檔 `.acblk` 的命令列工具 | 0 警告 | 第 4 章、第 10 章（`asmblk`） |
| 13_block_editor | 積木編輯器練習 | 0 警告 | 第 4 章 |
| 14_main_peri_sim | 模擬器頁面：Main、Peri、計時器、消隱視窗、`.simparams` | 0 警告 | 第 7 章 |
| 15_eeprom_images | 範例 14 的燒錄檔，一份好的、8 份壞的 | （沒有專案） | 第 10 章（`asmdis`、`--verify-eeprom`） |
| 16_error_showcase | A／B／C 三類問題一次呈現 | 0 錯誤 4 警告（W502、W505、W501、W402） | 第 11 章 |
| 17_alu_busy | 不結束的 ALU 迴圈，看 ISA Top | 0 警告 | 第 7 章 |
| 18_tmp102_temperature | TMP102 溫度（虛擬 I2C 模組） | 0 警告 | 第 3、7 章 |
| 19_hdc1080_humidity | HDC1080：觸發→等待→讀 | 0 警告 | 第 3、7 章 |
| 20_multi_sensor | 同一條 I2C 上三顆 sensor | 0 警告 | 第 7 章（裝置卡片） |
| 21_sensor_watch | 三顆 sensor，數值會動 | 0 警告 | 第 7 章（裝置卡片） |
| 22_ch341_mpu6050 | 用 CH341 讀真實 MPU6050 | 0 警告 | 第 7 章（綠色卡片） |
| 23_timing_watch | Frame Timing、Main Timer 都會動 | 0 警告 | 第 7 章 |
| 24_csr_readback | CSR 讀回 `MAIN_CSR_DATA_BUF` | 0 警告 | 第 7 章（MAIN_CSR_DATA_BUF 方塊） |
| 25_replay_mpu6050 | 用錄製檔回答 MPU6050 | 0 警告 | 第 7 章（紫色卡片）、第 10 章（`--replay`） |

（「建置結果」是 2026-12-14 用 `asmc` 依各專案檔的來源、profile、`simparams` 逐一建置的實測數字；9.4 的 `check_samples.py` 另外驗證了能否建置。）

## 9.3 各範例詳細說明

### 01_hello_csr

- **示範**：最小的 Main 程式。三種單位元組 CSR 寫入（WRITE8、SET8、CLR8），用 ALU 把計數器從 0 加到 5，再用 `EXEC_CSR WRITE_SP` 把結果寫到 CSR `GYRO_X_CORR_L`（0x120），最後跳到自己停機。
- **檔案**：`01_hello_csr.acproj`、`hello.asm`、`hello.scn`（情境腳本：4 項檢查）、`hello.acblk`（同一程式的積木版）。
- **看什麼**：
  - 模擬器分頁（第 7 章 7.2～7.9 全部用這個範例）。
  - 時間軸：預設參數下 10 萬週期內只跑 11 條指令，因為每道指令都先從 I2C EEPROM 讀出。
  - 命令列：`asmsim -I ../common hello.asm --scenario hello.scn` 停在第 389,165 週期，4 項檢查通過（第 7 章 7.15）。

### 02_imu_gyro

- **示範**：完整的 Main + Peri。Peri 啟動並 arm Poll、讀狀態、讀 6 位元組陀螺儀資料並發佈；Main 等結果槽有效、比對 service id、交換高低位元組、減 bias、寫 CSR。
- **檔案**：`imu_gyro.asm`、`imu_env.cfg`（環境檔：虛擬陀螺儀）、`imu_gyro.scn`。
- **看什麼**：零警告就是通過。README 的練習：刪掉交換高低位元組的兩行 → 問題面板出現 **W514**（位元組序），做完復原。
- **命令列**：第 10 章用它示範 `--trace`、`--events`、`--vcd`。

### 03_call_models

- **示範**：硬體沒有 CALL／RET，組譯器用「呼叫模型」翻譯：`inline`（每個呼叫展開一份，較大但最快）或 `softret`（程序只有一份，RET 比對返回編號）。
- **檔案**：`call_models.asm`、`call_models.scn`。
- **看什麼**：切換呼叫模型（建置選單「呼叫模型（Call model）」），比較建置摘要的程式大小與 WCET。實測（第 10 章）：inline `WCET start:done: 18 cycles`、程式碼 13 位元組；softret 92 cycles、27 位元組。

### 04_alu_cascade

- **示範**：用常數池的 300、25 跑完 ALU 所有族（ADD、SUB、MUL、AND、OR、XOR、SHL、SHR、CMP.LT、CMP.GE），再用 `CASCADE_BEGIN 2` 依序執行 3 個區塊，最後一次 `WRITE_SP` 寫 16 位元組。
- **看什麼**：單步時「狀態」面板的 ALU 與「記憶體」面板 `scratch[8..23]` 依序填入 325、275、7500、8、317、309、1200、37；ISA Top 的 ALU 方塊與 MAIN_SCRATCHPAD 方塊同步閃動。

### 05_events

- **示範**：規格 v31 §16 硬體事件。事件可以隨時 pending，但只有成功退休、帶 `safe` 的分支才會派送；handler 以 `BR.ERET` 返回。
- **檔案**：`events.asm`、`events_env.cfg`、`events.scn`。
- **看什麼**：模擬器時間軸勾「事件」：斜線色條（提出→派送）與實心色條（派送→返回）。練習：刪掉 `fg_loop` 那行的 `, safe` → **W513**。

### 06_diagnostics

- **示範**：可以建置，但故意觸發 31 個警告（W401～W517 幾乎全部）。
- **看什麼**：問題面板「0 errors、31 warnings」。建置(B) → 資料流檢查（Data-flow check）切「關閉」→ 剩 8 個；切成錯誤 → W5xx 變 E5xx，建置失敗。命令列實測見第 10 章（`--dataflow off` 8 個、`--no-warn W501` 26 個、`--werror` 失敗）。

### 07_errors（07a、07b、07c、07d 四個專案）

- **示範**：故意寫錯、不會建置成功的程式。組譯器分階段檢查，上一階段的錯修掉才看得到下一階段的：

  | 專案 | 階段 | 預期的碼（`check_samples.py` 實測一致） |
  |---|---|---|
  | `07a_errors_directives` | 讀檔：include、`.org`、重複標籤 | E104 E105 E106 |
  | `07b_errors_instructions` | 單一指令 | E101 E102 E103 E201 E202 E203 E204 E205 E206 E208 E307 |
  | `07c_errors_flow` | 控制流、Cascade、DeviceMap、事件 | E301 E304 E309 E315 |
  | `07d_errors_procedures` | 呼叫圖 | E305 |

- **看什麼**：問題面板雙擊一筆跳到該行；每個錯誤行的註解寫了預期的碼。第 11 章逐一說明。

### 08_runtime_faults

- **示範**：建置成功（W505、W502 兩個警告正好預告問題），執行時 fault。CSR `MODE`（0x050）決定模式：1＝結果槽空的卻取用（`fault_slot_not_valid`）、2＝寫環境檔沒定義的 CSR 0x7F0（`fault_csr_unmapped`）、3＝讀沒讀成功過的 `MAIN_CSR_DATA_BUF`（`fault_csrbuf_invalid`）。
- **檔案**：`faults.asm`、`faults_env.cfg`、`faults.profile`、`fault_slot.scn`、`fault_csr.scn`、`fault_buf.scn`。
- **看什麼**：三個情境腳本都 PASS（它們預期會 fault）。實測 fault 發生在週期 71138、102756、135590（第 11 章）。

### 09_profile_artifacts

- **示範**：同 02 的程式，但用非預設的目標 profile `toy.profile`（虛構數字）。組譯器與模擬器必須用**同一份** profile。
- **看什麼**：建置輸出資料夾的所有檔案：`*.main.bin`／`*.peri.bin`（邏輯映像）、`*.layout.json`（ImageLayout 偏移，沒有它 `.bin` 無法解讀）、`*.sram.hex` 等。

### 10_multi_file

- **示範**：三個來源檔依序組譯：`shared.inc` → `main_part.asm` → `peri_part.asm`。
- **看什麼**：F12 跳到定義、Shift+F12 找所有參照、F2 重新命名（三個檔案同步修改），重新建置仍零警告。

### 11_hardware_designer

- **示範**：程式裡一行定義都沒有，所有 CSR、裝置、服務都來自 `board.achw`；專案用產生的 `board.gen.inc`、`board.gen.env.cfg`。
- **看什麼**：專案樹雙擊 `board.achw` 開硬體設計器。命令列 `asmhw check board.achw` → `board.achw: ok`（第 10 章）。

### 12_block_files

- **示範**：`hello.acblk`（範例 01 的積木版）與它產生的 `hello.generated.asm`；命令列 `asmblk`。
- **看什麼**：`asmblk check hello.acblk` → `68 block(s), structure ok`（第 10 章）。

### 13_block_editor

- **示範**：積木編輯器練習：`demo.acblk` 是唯一的真相，`demo.generated.asm` 是它產生的。
- **看什麼**：專案樹「積木」群組雙擊 `demo.acblk`：Definitions／Main 兩個帽子、一個灰色「assembler text」積木、一個 loop 積木、右邊一串浮動積木（不屬於程式）。詳見第 4 章。

### 14_main_peri_sim

- **示範**：給模擬器頁面看的範例。Peri：啟動 Timer（600 tick）→ 等 → `EXEC_XFER` 讀 6 位元組 → `EXEC_PUB`；Main：等結果槽 → 取出 → 啟動自己的 Timer（40 tick）→ 等消隱視窗（`PGL_COMMIT_ELIGIBLE`）→ 寫 CSR。
- **檔案**：`main_peri.asm`、`main_peri_env.cfg`、`main_peri.scn`、`main_peri.simparams`（`frame.wcet_pgl = 120`、`i2ch.overhead = 4`）。
- **看什麼**：第 7 章 7.4.5、7.5、7.15 都用它。命令列實測：Peri 發佈在第 111,854 週期，Main 寫 CSR 在第 458,953 週期；`--param frame.wcet_pgl=20000` 讓 Main 永遠不提交（情境腳本 FAIL，這是 README 要你看到的）。

### 15_eeprom_images

- **示範**：範例 14 的燒錄檔：`good` 一份正確、`good_no_names` 沒有名稱檔、8 份故意壞的（`bad_reserved_bits`、`bad_table_index`、`bad_branch_target`、`bad_runs_off_end`、`bad_unreachable`、`bad_constant`、`bad_map`、`bad_truncated`）。每份是 `.eeprom.bin` + `.eeprom.json`（反組譯一定要有）+ `.eeprom.sym`（名稱）一組。
- **怎麼開**：沒有專案檔。IDE 用「除錯 → 從 EEPROM 映像除錯…」，命令列用 `asmdis --eeprom`、`asmsim --verify-eeprom`（第 10 章）。
- **看什麼**：`images.txt` 寫了每份預期的結果，`check_samples.py` 自動核對（9.4）。`bad_constant` 反組譯會說「identical image」（語法上沒錯），只有和原始程式比對（`--verify-eeprom`）才抓得到。

### 16_error_showcase

- **示範**：A（不合法的編碼）、B（合法但違反規格）、C（執行時狀態）三類問題，在問題面板、編輯器、Decoder 面板一次呈現。附一份改壞的燒錄檔 `burned/showcase_bad.eeprom.bin`。
- **看什麼**：命令列實測（第 11 章）：`asmsim showcase.asm --eeprom burned/showcase_bad.eeprom.bin --decoded` 在第 26,138 週期 fault，標出 A 1 個、B 2 個；`asmdis --check` 報 D201、D205。

### 17_alu_busy

- **示範**：不結束的迴圈，每圈 9 次 ALU 運算。用來在 ISA Top 上**看** ALU 方塊一直在動。
- **檔案**：`alu_busy.asm`、`alu_busy.scn`、`alu_busy.simparams`。

### 18_tmp102_temperature

- **示範**：TMP102 溫度 sensor（樣式 P-A：sensor 自己連續量測，Peri 定期讀）。裝置是虛擬 I2C 模組，數值固定 25 °C，可以手算比對（25 ÷ 0.00390625 = 6400 = `0x1900`）。

### 19_hdc1080_humidity

- **示範**：HDC1080（樣式 P-C：觸發→等待→讀）。15 ms 的量測時間超過 Peri 計時器一次的上限（約 4.85 ms），所以連續啟動 4 次計時器。

### 20_multi_sensor

- **示範**：同一條 I2C 上三顆 sensor：MPU6050、TMP102、HDC1080，各用自己的 service id 發佈；Main 依 id 分派。數值固定，情境腳本比對手算結果。

### 21_sensor_watch

- **示範**：同 20，但產生器會變化（正弦、斜坡、雜訊），並預先把模擬速度調快。
- **看什麼**：F5 後模擬器分頁 ISA Top 下方三張**藍色**卡片：mpu6050（0x68）、tmp102（0x48）、hdc1080（0x40）；Peri 讀哪一顆，i2cm_top 到那張卡片的線就亮（第 7 章 7.14）。

### 22_ch341_mpu6050

- **示範**：用 CH341 轉接器讀**真實的** MPU6050。接上時卡片是**綠色**、標籤 `CH341 #0`。沒接時由虛擬模組回答，`asmsim`、`check_samples.py` 一樣通過。
- **注意**：CH341 的驅動程式 DLL 沒有隨 IDE 附上；實機轉送（未確認：本手冊撰寫時沒有接硬體測試）。

### 23_timing_watch

- **示範**：以 21 為基礎，加上 Frame Timing 與 Main Timer：ISA Top 上每個時序方塊都會動。
- **看什麼**：Frame Timing WCET 的 `VBLANK_OPEN`、`vblank left`；Main Timer 的 `done`、`restarts`；Main Status Flag 的 `PERI_RESULT_VALID`。

### 24_csr_readback

- **示範**：用 `EXEC_CSR READ8`／`READ_BUF` 把 CSR 讀回 `MAIN_CSR_DATA_BUF`，再 MOV 出來用；做 5 次「讀出→加 1→寫回」。
- **看什麼**：ISA Top 的 MAIN_CSR_DATA_BUF 方塊與 Arbiter→buffer 的 READ 線。

### 25_replay_mpu6050

- **示範**：MPU6050 的交易由錄製檔 `mpu6050_bench.rec` 依序回答（`board.achw` 的 `[datasource]`）。
- **看什麼**：卡片是**紫色**、標籤 `replay mpu6050_bench.rec`。命令列：`asmsim … --replay mpu6050=mpu6050_bench.rec` 情境腳本 12 項檢查通過（第 10 章）。

## 9.4 一次驗證全部範例：check_samples.py

`check_samples.py` 對每個範例做：建置、把邏輯映像與燒錄檔反組譯再組譯回去（必須得到相同的位元組）、跑情境腳本；有 `board.achw` 的檢查它有效且產生檔是最新的；積木範例檢查產生的組譯檔；範例 15 依 `images.txt` 核對每份燒錄檔。輸出寫在暫存資料夾，**不會改動範例**。

需要：

- **Python 3**。Windows 發佈資料夾**不附** Python，要自己安裝（Windows 上的指令常是 `python` 或 `py`，不一定是 `python3`）；沒有 Python 也不影響 IDE 與五個工具的使用。
- 五個工具：`--bin-dir` 指向它們所在的資料夾（Windows：發佈資料夾，例如 `D:\Tools\AssemblyCore`；Rocky：`/usr/lib64/assemblycore-ide/bin`）。相對路徑以目前的資料夾為準。
- 環境變數 `ACSAMPLE_TMP` 可以指定暫存資料夾的位置（不設就用系統暫存資料夾）。

腳本在 `sample` 資料夾裡（`check_samples.py`）。實際執行（在複製出來的 `ac_work`，第 10 章 10.0.2；它只讀範例，所以直接在 Rocky 的唯讀 `sample` 裡執行也可以）：

<!-- check: run copy=sample cd=sample rc=0 -->
```
$ python3 check_samples.py --bin-dir /usr/lib64/assemblycore-ide/bin
27 sample projects

01_hello_csr
  PASS  inline: builds without errors
  PASS  inline: main image -> asmdis -> same image
  PASS  inline: EEPROM image -> asmdis (with names) -> spec check -> same image
  PASS  inline: scenario hello.scn
...
07b_errors_instructions
  PASS  inline: build fails with E101 E102 E103 E201 E202 E203 E204 E205 E206 E208 E307
...
15_eeprom_images (EEPROM images)
  PASS  good: disassembly check ok, says 'identical image'
  PASS  good: verify against example 14 ok
...
  PASS  bad_constant: disassembly check ok, says 'identical image'
  PASS  bad_constant: verify against example 14 fail
...
OK      0 failure(s)
```

結果：27 個專案加上範例 15 的 10 份燒錄檔，**168 項全部 PASS、0 項 FAIL**，結束碼 0，約 25 秒（2026-12-14 實測）。有任何一項失敗時，該行顯示 `FAIL`，最後一行是失敗的項數，結束碼不是 0。
