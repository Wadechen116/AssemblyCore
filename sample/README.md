# sample — 用來測試 AssemblyCoreIDE 功能是否齊全的範例專案

每個子資料夾是一個可以直接用 IDE 開啟的專案（`File → Open Project…` 選該資料夾裡的 `.acproj`）。
它們同時也是 **AssemblyCore 的整合測試**：`check_samples.py` 會用同一個引擎的命令列工具（`asmc` / `asmsim` / `asmdis`）把每個專案建置、
跑情境腳本、再反組譯比對，結果與 IDE 內看到的一致。專案有 `.simparams` 時，情境腳本會套用它的硬體參數（`--params`，和 IDE 一樣）。

```
python3 sample/check_samples.py                 # 預設使用 build/ 底下的工具
python3 sample/check_samples.py --bin-dir D:\swork\AssemblyCore\dist\msvc2026
ctest -R sample_projects                         # 在 CMake 建置目錄中（已納入測試）
```

## 專案一覽

| 專案 | 主題 | 預期建置結果 |
|---|---|---|
| `01_hello_csr` | 最小的 Main 程式：CSR 寫入、ALU 迴圈、`WRITE_SP`、單步與中斷點 | 成功，零警告 |
| `02_imu_gyro` | Main + Peri、服務契約（`.service … big`）、位元組交換、Poll／Timer、環境檔、情境腳本、VCD | 成功，零警告 |
| `03_call_models` | `.proc` / `CALL` / `RET`，**inline 與 softret** 兩種呼叫模型比較、WCET 查詢、呼叫堆疊 | 成功（兩種模型） |
| `04_alu_cascade` | 全部 ALU 運算、常數池（`@名稱`）、`CASCADE`、一次 `WRITE_SP` 寫 16 位元組 | 成功，零警告 |
| `05_events` | 硬體事件：`.vector`、`safe` 分支、handler、`BR.ERET`、事件注入、事件記錄 | 成功，零警告 |
| `06_diagnostics` | **會建置成功但有 31 個警告**，涵蓋 W401–W517 幾乎全部碼 | 成功，有警告 |
| `07a…07d_errors_*` | **故意寫錯**（共 4 個專案，依錯誤出現的階段分開）：測試波浪線、問題面板、錯誤說明 | 失敗，並列出預期的錯誤碼 |
| `08_runtime_faults` | 建置成功但**執行時 fault**：fault 顯示、`Clear fault`、`csr_buf_valid` | 成功（有 2 個警告），執行時 fault |
| `09_profile_artifacts` | 非預設 **目標 profile**（SRAM 配置、對齊、DeviceMap 排列、ALU 碼重映射）與產物 | 成功（兩種模型） |
| `11_hardware_designer` | **硬體設計器**：CSR／裝置／服務／常數都由 `board.achw` 以表單定義，程式裡沒有任何定義；即時驗證；接手既有專案 | 成功，零警告 |
| `13_block_editor` | **積木編輯器**練習：灰色（Raw）積木、loop、浮動積木、產生檔唯讀；逐步操作在它的 README | 成功，零警告 |
| `14_main_peri_sim` | **Main + Peri 兩段程式一起跑**：Peri 由自己的 Timer 觸發、I2C 讀感測器、發佈到結果槽；Main 取用後等 Frame Timing 消隱視窗才提交；附 `.simparams`，給「模擬器」頁面調參數看差異 | 成功，零警告 |
| `12_block_files` | **積木 B0**：`.acblk` 檔（程式的積木模型）、`asmblk` 轉換、文字⇄積木往返保證（圖形編輯器在 B1） | 成功，零警告 |
| `10_multi_file` | 專案含多個來源檔（`shared.inc` + Main 檔 + Peri 檔）：專案樹、跨檔重新命名／找參照／跳轉 | 成功，零警告 |
| `15_eeprom_images` | 測試用的 EEPROM 燒錄檔（範例 14 的正確與故意寫壞的版本）：反組譯檢查、驗證燒錄檔 | （沒有專案） |
| `16_error_showcase` | **故意出錯，一次呈現各類問題**：建置警告、解碼 A／B（附改壞的燒錄檔，`debug_eeprom` 指定）、執行錯誤 B／C，在問題面板、編輯器、Decoder 面板同時看到 | 成功（有 4 個警告），除錯時有解碼問題與執行錯誤 |
| `17_alu_busy` | **ALU 一直在忙**：不會結束的迴圈，每圈 9 次 ALU 運算（INC／ADD／SUB／MUL／XOR／AND／SHR／SHL／CMP），其餘幾乎都是進出 ALU 的 MOV；附 `.simparams`，在「模擬器」頁的架構圖上看 ALU 被頻繁使用 | 成功，零警告 |
| `18_tmp102_temperature` | **溫度 sensor（TMP102）**，樣式 P-A：Peri 定期讀資料暫存器；Main 交換位元組、`SHR 4 signed` 換成 0.0625 °C 一格；裝置是用 sensor 定義做成的**虛擬 I2C 模組**，數值固定以便手算 | 成功，零警告 |
| `19_hdc1080_humidity` | **濕度 sensor（HDC1080）**，樣式 P-C：寫指標觸發量測、計時器分 4 段等 15 ms（一段最長約 4.85 ms）、`addrlen=0` 的寫入與 `ext=[]` 的讀取 | 成功，零警告 |
| `20_multi_sensor` | **三顆 sensor 同一條 bus**（MPU6050、TMP102、HDC1080）：三個 service id、Main 依 id 分派、結果槽只有一筆時 Peri 怎麼避免掉資料（`slot.overrun`） | 成功，零警告 |
| `21_sensor_watch` | **看得到 sensor 在動**：範例 20 的程式，產生器改成正弦、斜坡、雜訊，專案預設模擬速度每秒 100,000 週期（`.simparams`）；按 F5 在 ISA Top 看三張裝置卡片的數值變化與連線閃爍；情境檢查順序與數值範圍 | 成功，零警告 |
| `22_ch341_mpu6050` | **用 CH341 讀真實的 MPU6050**（`docs/EDGE_SENSORS.md` 10.15）：`board.achw` 的 `[connection bench] type = ch341` 與 `[datasource] mpu6050 = live bench`，IDE 裡 Peri 的交易送到真實 sensor（卡片綠色）；Peri 先喚醒、開資料就緒、讀 WHO_AM_I。沒有 CH341 時（asmsim、檢查腳本）由虛擬模組回答；README 有接線與實機檢查清單 | 成功，零警告 |
| `23_timing_watch` | **ISA Top 每個時序方塊都會動**：範例 21 加上畫面時序（一幀 20,000 週期、消隱 4,000）與 Main Timer；Main 收到結果 → 設 `PGL_PENDING` → Main Timer → 等 `PGL_COMMIT_ELIGIBLE` → 在視窗內一次提交四個值 → 清 `FRAME_END_EVT` 等下一幀。`fetch.source = frontend`（README 說明原因） | 成功，零警告 |
| `24_csr_readback` | **CSR 讀回 `MAIN_CSR_DATA_BUF`**：`WRITE_SP`／`WRITE8` 寫兩個 CSR → `READ_BUF`／`READ8` 讀回 buffer → `MOV` 出來用 ALU 比對 → 讀出、加 1、寫回 5 次；ISA Top 的 READ 線（Arbiter → buffer）與 MOV 線（buffer → scratchpad）都會亮 | 成功，零警告 |
| `25_replay_mpu6050` | **用錄製檔重播 MPU6050**（`docs/SIM.md` 4e、`docs/EDGE_SENSORS.md` 10.16、W-9a）：範例 22 的程式，`board.achw` 的 `[datasource] mpu6050 = replay mpu6050_bench.rec`，每筆交易依序由錄製檔回答（卡片紫色）；情境檔檢查的陀螺儀數值就是錄製的數值。錄製檔是用 asmsim 從虛擬模組錄的範例資料，陀螺儀數值經過手改 | 成功，零警告 |

`common/defs.inc` 是共用的定義檔（CSR 位址是**範例值**，規格只給名稱，不給編號），各專案用 `include_dir = ../common` 引入。

`.acproj` 內的 `sample_expect`、`sample_errors`、`sample_models` 只給 `check_samples.py` 讀；IDE 會原樣保留這些未知的鍵。
`debug_eeprom = 檔案` 是 IDE 的專案設定：除錯時解碼器從這份燒錄檔讀指令（旁邊要有同名的 `.eeprom.json`），而不是建置產生的燒錄檔。

## IDE 功能 ↔ 在哪個範例測試

| IDE 功能 | 範例 | 怎麼試 |
|---|---|---|
| 開啟專案、專案樹、最近專案 | 全部、`10` | File → Open Project；專案樹列出 sources、scenarios、環境檔 |
| 語法上色、行號、括號配對 | 全部 | 打開任何 `.asm` |
| 補全（指令、運算元位置、符號、`safe`） | `01`、`05` | 在行首、`MOV ` 後、`BR.COND …, ` 後輸入，Ctrl+Space |
| 懸停說明（符號值、指令簽名、規格章節、診斷） | `01`、`06` | 滑鼠移到指令、`.csr` 名稱、波浪線上 |
| 跳到定義 F12、找參照 Shift+F12、重新命名 F2 | `02`、`10` | 在 `shared.inc` 重新命名 `SVC_TEMP`，兩個 domain 的檔案同步改 |
| 大綱（符號分類、值、呼叫點數） | `03`、`10` | 大綱面板 |
| 搜尋／取代、專案內搜尋 Ctrl+Shift+F、註解切換 Ctrl+/、複製／移動行 | 任一 | Edit 選單 |
| 自動建置、問題面板（篩選、跳轉）、輸出面板 | `06`、`07*` | 修改後即時重建；雙擊問題跳到該行 |
| 診斷（波浪線、邊欄圖示） | `06`、`07*` | 對照原始碼註解裡標的碼 |
| 呼叫模型切換（Build → Call model） | `03`、`09` | 切換後比較 `.map` 與 `.lst` 的大小與 WCET |
| 資料流檢查切換（Build → Data-flow check：off／warn／error） | `06` | 切成 error，警告變成 `E5xx` 錯誤（建置失敗） |
| 清單檢視與原始碼雙向同步 | `01`、`03` | 打開 `.lst`，點一行看對應位址 |
| 產物寫出（`.bin`、`.layout.json`、`.sram.hex`、`.boot.json`…） | `09` | F7 建置後看輸出面板列出的 `wrote …`；`out/` 資料夾 |
| Profile（專案 `profile =`） | `08`、`09` | 改 `toy.profile` 的鍵，看 E311／E312／E314 等 |
| 除錯：開始 F5、暫停 F6、停止 Shift+F5、重新開始 | `01`、`02`、`05` | Debug 選單 |
| 單步 F11／F10／Shift+F11、執行到游標 Ctrl+F10、焦點 domain | `01`、`03` | `03` 的 `CALL` 是一步，進入程序後才逐行 |
| 中斷點（行、條件、命中次數）、資料中斷點 | `01`、`04` | 例如條件 `scratch[0..1] == 3` |
| 狀態／記憶體（可改）／CSR（可改）／訊號／監看／呼叫堆疊面板 | `01`–`05` | View 選單；改 CSR 值會觸發它的動作 |
| 事件記錄（篩選、跳轉、匯出文字／CSV／VCD） | `02`、`05` | Events 面板；匯出 VCD 用波形檢視器開 |
| 環境檔編輯（Debug → Edit Environment File…） | `02`、`08` | 改 `[device]` 的暫存器值、NACK 注入 |
| fault 顯示與清除 | `08` | 見該專案 README |
| 解碼 A／B 與執行錯誤 A／B／C：問題面板「類別」欄、編輯器波浪線、Decoder 面板顏色與標記 | `16` | 開啟專案按 F5，見該專案 README |
| 從燒錄檔除錯（除錯 →「從 EEPROM 映像除錯…」，或專案 `debug_eeprom =`） | `16`、`15` | `16` 開啟專案就自動載入改壞的燒錄檔 |
| 失控保護（週期／牆上時間上限） | `01` | 把 `done: JMP done` 改成真的無窮迴圈（例如 `JMP start` 且不碰 halt） |
| 硬體設計器（元件樹、屬性表單、問題清單、產生檔預覽、Adopt） | `11` | 見該專案 README |
| Sensor 定義、虛擬 I2C 模組（`kind = virtual`、`sensor =`、裝置覆蓋定義的產生器） | `18`、`19`、`20` | 設計器的 **Sensor definitions** 與 I2C 裝置；改 `gen` 後重跑情境 |
| 多個 service 的分派、W510／W517、結果槽掉資料（`slot.overrun`） | `20` | 見該專案 README「試試看」 |
| 中英文介面切換（View → Language） | 任一 | 切換後專案與中斷點保留 |
| 事件（Peri／Main handler）的單步與 `main.in_handler` 訊號 | `05` | 在 `on_frame` 設中斷點，Debug 時注入事件 |

## 目前 IDE 還沒做的（測試時會發現，不是範例的問題）

- **情境腳本（`.scn`）在 IDE 內沒有「執行」按鈕**：專案樹只列出它們（P4）。請用 `asmsim … --scenario` 或 `check_samples.py`；範例內每個 `.scn` 都附了說明。
- 事件中斷點（NACK、overrun 時停止）、回溯／時間軸、剖析、環境檔表單模式。
- 組譯器診斷文字與 `asmc --explain` 的內容目前只有英文。
- 「快速修復」（例如把 v24 的 `WRITE_BUF` 自動改成 `WRITE_SP`）、格式化、事件時間（`events.json` 的回應時間）的專屬檢視：尚未做，內容在輸出面板與 `.map`。

這些項目在 `AssemblyCoreIDE/docs/IDE_PLAN.md` 有編號與狀態。
