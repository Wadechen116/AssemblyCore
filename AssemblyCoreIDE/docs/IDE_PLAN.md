# AssemblyCoreIDE 計畫與進度

更新日期：2026-11-20（對照分支 `blocks-toolbox-single-pieces` 的 `a32cc44`）。整個專案的進度與待辦見 `../../docs/PROJECT_STATUS.md`。

決定（使用者確認）：Qt 原生（Widgets）、編輯器自製、第一版範圍 = P0–P5 全部、Windows／Linux／macOS、核心與服務層標準 C++17、
CMake 與 QMake 都能建置、低耦合高彈性、**不做**寫入板子（F4）。架構見 `ARCHITECTURE.md`。

圖例：✅ 完成並有測試　🟡 部分完成　⬜ 未開始

## 階段

| 階段 | 內容 | 狀態 |
|---|---|---|
| P0 | 核心語言服務：診斷欄位（L1）、詞彙／token（L2）、符號索引與盡力而為（L3、L4）、行↔位址（L5） | ✅ |
| P1 | 編輯與建置：服務層、專案、編輯器、面板、自動建置 | 🟡 主體完成，見下表缺項 |
| P2 | 分析視圖：表用量、WCET、呼叫模型比較、重新命名 | ⬜（重新命名已在 P1 做完；表用量與 WCET 的一頁摘要已由「建置摘要」面板提供（2026-12-11，U7，`docs/ASM_SYNTAX.md` 8.1）；呼叫模型比較未做） |
| P3 | 模擬與除錯（`DEBUGGING.md`） | 🟡 主體完成，見下表缺項 |
| P4 | 進階除錯：時間軸、回溯、情境腳本、剖析、注入 | 🟡 時間軸、倒回、事件連結已在「模擬器」頁完成（S2–S6）；情境腳本介面、剖析 ⬜ |
| P5 | 快速修復、格式化、反組譯檢視、打包與測試 | 🟡 快速修復（自動修復＋編輯器右鍵 Fix）、EEPROM 視窗的反組譯頁、QMake／CMake 與檢查腳本完成；格式化、安裝程式 ⬜ |
| P6 | 積木編輯器、硬體設計器 | 🟡 見下方兩節 |
| — | 模擬器頁面、EEPROM 工具、自動除錯（原計畫之外新增） | ✅ 見下方「計畫外新增」 |

## P1 項目

| ID | 項目 | 狀態 | 備註 |
|---|---|---|---|
| A1 | 分層（services 無 Qt、ui 用 Qt） | ✅ | 靜態庫 `acide_services`、`acide_ui` |
| A2 | 背景建置、最新優先、過期結果丟棄 | ✅ | TSan 無競態 |
| A3 | `SimSession`（模擬器專用工作緒、命令佇列、快照） | ✅ | P3；TSan／ASan 乾淨 |
| A5 | 未存檔緩衝區直接建置 | ✅ | 當機復原 ✅（2026-12-11）：未存檔的檔案每 30 秒存草稿到 `<專案資料夾>/.acide/drafts/`（設定 `recovery.draftSeconds`，0 = 關閉；不放使用者設定資料夾，它在系統磁碟）；建立專案時就建好這個資料夾，舊專案在第一次存草稿時才建。存檔或正常關閉（存檔或選擇不存）會刪掉草稿；開專案時還有草稿就是上次沒正常關閉，列出讓人勾選復原（復原後仍是未存檔）或捨棄，存草稿之後硬碟上又被改過的檔案預設不勾。程式 `services/drafts.*`、`MainWindow::offerDrafts` |
| B1 | 專案檔 `.acproj` | ✅ | 解析／序列化往返、未知鍵保留、行號錯誤 |
| B2 | 專案樹 | ✅ | 檢視、開啟、未存檔標記；右鍵選單（2026-12-11，A4）：新增檔案、加入現有檔案、從專案移除（不刪檔）、重新命名（硬碟、專案、開啟的分頁一起改；仍引用舊檔名的 `.include` 列在「輸出」，不自動改）、原始碼上移／下移與拖曳（組譯順序）、硬體描述／模擬器參數／profile／環境的設定與更換、複製路徑、開啟所在資料夾。積木產生的原始碼不能改名或移除；積木檔不能在 IDE 內改名。不做：搬到其他資料夾、刪除檔案。程式在 `ui/project_panel.cpp`、`services/project_edit.*`、`Workspace::renameFile` |
| B3 | 新增專案範本 | ✅ | 新專案精靈（2026-12-11，A5）：3 個範本（最小程式、Peri 讀取＋Main 使用、硬體事件，皆零警告）或複製範例專案（不含建置輸出、`.bak`；`include_dir = ../common` 的共用資料夾一併複製並改寫，副本可獨立建置）；歡迎頁；說明選單的指令速查（F1）、快捷鍵表、v24／v31 文件。程式 `services/new_project.*`、`ui/new_project_wizard.*`、`ui/welcome_page.*`、`ui/help_windows.*`、`ui/resource_dirs.*` |
| B4 | 最近專案、工作階段還原 | ✅ | 歡迎頁（最近專案、範例、文件）已在 2026-12-11 完成（A5，見 B3） |
| B4a | File → Close Project（Ctrl+Shift+W） | ✅ | 先問未存檔內容（可取消）、存工作階段、停止除錯、關閉分頁；之後再開同一專案會還原；沒有專案時停用 |
| B5 | 外部變更偵測、CRLF／BOM 保留 | ✅ | 編碼選擇 UI ⬜ |
| B6 | `.inc` 被誰含入的專案層檢查 | ⬜ | |
| B7 | 設定對話框（v31 U8） | ✅ | 2026-12-11（A7）：「工具 > 設定…」（Ctrl+,），四頁（一般、編輯器與積木、模擬與除錯、目前專案），每個選項附說明與預設值、可還原預設值；危險值確認；預設值集中在 `services/settings_catalog.*`（唯一來源）。程式 `ui/settings_dialog.*`；設定一覽 `docs/SETTINGS.md` |
| C1 | 語法上色 | ✅ | 主題以 token 名稱為鍵，可由設定檔覆寫 |
| C2 | 行號、目前行、括號配對、縮排 | ✅ | 折疊、書籤 ⬜ |
| C3 | 診斷：波浪線、邊欄圖示、懸停 | ✅ | 「說明」連結 ⬜ |
| C4 | 補全 | ✅ | 依指令、運算元位置、domain 過濾；符號來自索引 |
| C5 | 參數提示與編碼資訊 | 🟡 | 懸停顯示簽名；游標跟隨的參數提示 ⬜ |
| C6 | 懸停 | ✅ | 符號值、指令簽名、規格章節 |
| C7 | 跳到定義、找參照、重新命名 | ✅ | F12／Shift+F12／F2；重新命名遇過期索引會拒絕 |
| C8 | 大綱 | 🟡 | 分類、值、呼叫點數；WCET 欄 ⬜ |
| C12 | 搜尋／取代、專案內搜尋、註解切換、複製／移動行 | ✅ | |
| D-1 | 建置（含呼叫模型、資料流快速切換） | ✅ | 選單隨專案同步 |
| D-2 | 問題面板（篩選、跳轉） | ✅ | |
| D-3 | 輸出面板、產物寫出 | ✅ | |
| D-4 | 清單檢視與原始碼雙向同步 | ✅ | |

## 積木式編輯介面（P6）

仿 App Inventor 2 的拼圖式撰寫；分析見 `BLOCKS_DESIGN.md`（階段 B0–B6）、`BLOCKS_B1_PLAN.md`、`BLOCKS_COMPOSITION.md`，使用說明見 `../../docs/BLOCKS_EDITOR.md`。

| 階段 | 內容 | 狀態 |
|---|---|---|
| B0 | 模型、定義、`.acblk`、Level 1 產生器、匯入器（含 Raw 積木）、`asmblk`、範例 `12_block_files` | ✅ |
| B1 M1–M6 | 編輯規則、畫布、元件組合（M2b）、拖放與黑洞、欄位編輯、剪貼簿、工具箱與 Typeblock、專案整合、效能與驗收；範例 `13_block_editor` | ✅ |
| B2 | 硬體設計器整合（Hardware 抽屜） | ✅ |
| B4 | 高階積木：loop、if／while／wait、變數與運算式、級聯 | 🟡 多段常數（64-bit／double）、程序（procedure）圖形介面 ⬜ |
| B5、B3、B6 | 依 `BLOCKS_DESIGN.md` | ⬜ |
| — | 除錯時積木顯示執行狀態（值、流向、熱度、次數、Main／Peri 游標） | ✅ |
| — | 工具箱單片積木、依用途命名、樣本放大；接點磁吸；畫布 66%、右鍵平移（2026-11-18～19） | ✅ 有自動測試；**未在實機用滑鼠確認**，磁吸距離與彈簧常數是初估 |
| — | 「其他下拉選單」的問題 | ⬜ 使用者指定留到最後一次修 |

## 硬體設計器（P6 的 H 階段）

說明見 `docs/HARDWARE.md`。H1–H7 ✅（模型與 `.achw` 格式、驗證、產生器、匯入、`asmhw`、IDE 設計器與 File → Hardware、範例 `11_hardware_designer`）；H8 目標 profile 表單與缺口清單 ✅。虛擬 I2C 模組（2026-12-08，`docs/EDGE_SENSORS.md` W-2）✅：裝置的種類可選 `virtual`，暫存器表的列類型跟著種類切換（init、readonly、w1c、field、gen、measure、fault…），說明文字也跟著換；表中不屬於該種類的列原樣保留，不會被改掉。Sensor 定義（2026-12-08，W-1）✅：元件樹的「Sensor 定義」群組與表單、裝置的「Sensor 定義」選單、匯出到 `lib/sensors` 與從檔案匯入（`docs/HARDWARE.md`「Sensor 定義」）。

## 介面語言（P5 的 A6）

| 項目 | 狀態 | 備註 |
|---|---|---|
| English／繁體中文切換 | ✅ | View → Language：自動（跟隨系統）、English、繁體中文；設定存於 `ui.language` |
| 切換方式 | ✅ | 重建視窗（`AppShell`）；專案、開啟的檔案、中斷點回來，執行中的除錯工作階段會結束；有未存檔內容時會先詢問；沒有開專案時，重建後的視窗和啟動時一樣顯示歡迎頁（設定 `welcome.show`，2026-12-14 修正） |
| Qt 內建對話框（檔案對話框、按鈕） | ✅ | 內嵌 Qt 的 `qtbase_zh_TW.qm` |
| 翻譯完整性檢查 | ✅ | `.ts` 與原始碼、`.qm` 與 `.ts` 的一致性、佔位符；`acide_update_translations` 目標更新翻譯 |
| 組譯器診斷、模擬器停止原因、詞彙說明文字 | ⬜ | 仍是英文（核心不依賴 Qt；需要訊息代碼表才能翻譯） |
| 新專案範本的註解 | ⬜ | 仍是英文 |
| 簡體中文及其他語言 | ⬜ | 加一種語言的步驟見 `ui/translations/README.md` |

## P3 項目

| ID | 項目 | 狀態 | 備註 |
|---|---|---|---|
| E1 | 環境檔編輯 | 🟡 | 純文字編輯、未存檔內容會被使用、錯誤會列出；表單模式與即時驗證 ⬜ |
| E2 | 開始、停止、重置、繼續、暫停、執行到游標、跑 N 週期、跑到運算式 | ✅ | 速度控制 ✅（參數 `sim.speed`、工具列下拉、`Ctrl+Alt+↑/↓`） |
| E3 | 單步進入／跳過／跳出、焦點 domain | ✅ | 核心新增 `stepOut`；Main／Peri 各自單步（`Ctrl+F11`、`Ctrl+Shift+F11`）；Frontend 模型下可單步一個週期 |
| E4 | 中斷點（行、條件、命中次數、停用）與資料中斷點 | ✅ | 事件中斷點（NACK、overrun）⬜ |
| E5–E7 | 狀態、記憶體（可改）、CSR（可改） | ✅ | |
| E8 | 訊號面板 | ✅ | 邊緣偵測標示 ⬜ |
| E9 | 監看運算式（十進位、十六進位） | ✅ | 其他顯示格式 ⬜ |
| E10 | 呼叫堆疊（兩個 domain） | ✅ | |
| E11 | 反組譯／混合檢視 | ✅ | 清單面板在除錯時顯示實際執行的程式（位置、執行次數、fault、與取指內容不同的列）；描述子內容在 Decoder 面板（第一階段 → 查表 → 第二階段）；實測週期欄 ⬜ |
| E12 | fault 顯示與清除 | ✅ | State 面板與「Clear fault」 |
| E13 | 事件記錄、篩選、跳轉、匯出文字／CSV／VCD | ✅ | |
| E21 | 失控保護 | ✅ | 週期與牆上時間上限；核心新增可取消的 `run` |

## 計畫外新增（2026-10-28 之後）

| 項目 | 狀態 | 備註 |
|---|---|---|
| 「模擬器」頁面：架構圖（ISA Top）＋執行時間軸 | ✅ | 即時執行、雙游標、倒回、事件連結、等共用資源標記；方塊位置依使用者描述排，待對照原圖。虛擬 I2C 裝置卡片（2026-12-08，`docs/EDGE_SENSORS.md` 10.13.6）；真實 sensor（CH341 即時轉送）的卡片、硬體設計器「裝置資料來源」頁、連線失敗視窗（2026-12-09，10.15）；錄製與重播（紫色重播卡片、設計器的重播來源與「對不上時」、錄製勾選）、倒轉時由錄製回答不再送給 sensor（2026-12-10，10.16）；掃描匯流排與指定裝置（2026-12-10，10.4.1） |
| 參數就地設定 | ✅ | 架構圖方塊與積木按右鍵；完整表格在「所有參數」對話框；專案鍵 `simparams=` |
| 自動除錯（找出並修復／只看不改） | ✅ | `docs/AUTO_DEBUG.md`；修復規則 E101、E103–E105、E201–E205、E301、E303、W410、W501、W502、W504、W517 |
| 編輯器右鍵 Fix／Fix all，含進行中與結果提示 | ✅ | 沒有自動修法的問題顯示為灰色 |
| EEPROM 視窗（建置／驗證／反組譯）、Debug from an EEPROM Image | ✅ | `docs/EEPROM.md`；專案鍵 `debug_eeprom` |
| Decoder 面板 | ✅ | 解碼問題 A／B／C 著色、形成指令的各階段、Frontend 七狀態（選用） |
| 就緒等級 L0／L1／L2（狀態列標示＋說明視窗） | ✅（2026-11-20） | 等級由 profile 已確認的群組與硬體參數的狀態決定；說明視窗（含各缺口的標題、原因、補法）中英文皆有；L2 目前無法達到（WCET 未涵蓋等另一個 sequencer） |
| 預設取指方式（Debug → Default Fetch Model） | ✅（2026-11-20） | `eeprom`（口述的硬體，出廠預設）或 `frontend`（規格 v31）；使用者設定 `sim.fetch_default`，專案的 `fetch.source` 優先 |
| `.simparams` 檔在每個參數上方註明用途、單位、初始值、範圍 | ✅（2026-11-20） | 依介面語言寫入（71 個參數皆有中文）；每次存檔重新產生。參數面板與對話框的說明、量測方法、單位也依介面語言顯示；「所有參數」的備註欄在使用者沒寫備註時顯示用途，存檔時也寫進 `KEY.note` |
| Program SRAM 面板 | ✅ | 標示已讀／未讀的字 ⬜ |
| 問題面板的 Kind 欄（建置／解碼／執行） | ✅ | |
| IDE 組譯器的 WCET 與週期數跟隨模擬器的硬體參數 | ✅（2026-11-20） | 週期模型的參數（`latency.*`、`clock.*_hz`）蓋在 profile 上；WCET 另計入取指時間（依 `fetch.source` 等參數，分開報執行與取指）；改這類參數會重建；F7 的輸出列出來源與算法。未含等另一個 sequencer 的時間；不跟隨環境檔的 `[latency]`／`[params]` |

## Edge 自動偵測（插上 USB-I2C 轉接器 → 自動產生真實 I2C Edge 裝置，2026-12-14 起）

| 階段 | 內容 | 狀態 |
|---|---|---|
| P1 | 轉接器層重構：`services/adapters/`（`I2cLink`、`IAdapterProvider`、`IHotplugSource`、`LinkRegistry`、`NullProvider`／`NullHotplug`／`ManualHotplug`、CH341 移到 `Ch341SdkProvider`）；核心連線類型表 `hwConnectionTypes()`，檢查與設計器改查表。行為不變 | ✅（2026-12-14） |
| P2 | 方法 1：AutoDetectDevice 0.3.1（發佈包原樣使用、不修改、不放進本 repo）的 7 種轉接器 provider；防腐層 `adapters/adm/`、交易對應 `xfer_plan`、NACK／斷線判斷、契約測試、`live.ch341_driver`、廠商 DLL 隨 dist 發佈（`docs/EDGE_SENSORS.md` 10.17） | ✅（2026-12-14） |
| P3 | 插拔監看（`adm_hotplug` 包函式庫的 `adm::HotplugWatcher`）、轉接器清單 `AdapterWatch`、狀態（可用／使用中／使用中被拔除）、`LeaseBook`、連線綁序號、狀態列與設計器的狀態、除錯中被拔除的卡片（`docs/EDGE_SENSORS.md` 10.18）；Linux 需要 .ko 驅動的模組延後到之後的版本 | ✅（2026-12-15） |
| P4 | 自動產生 Edge 裝置：插上專案沒用到的轉接器 → 編輯器上方提示列 → 背景掃描（`EdgeScan`）→ 比對識別碼（專案與 `lib/sensors/` 的 sensor 定義）→ `EdgePlan` → 確認視窗（每個裝置可取消勾選；不明位址只列出）→ 套用（`[connection]`／`[device]`／`[datasource] live`，存檔、重新產生、綁序號），ISA Top 出現卡片（真實裝置粗外框、分支線同色）；除錯中不提示、沒有 `.achw` 先建立；設定 `live.autodetect`（`docs/EDGE_SENSORS.md` 10.19） | ✅（2026-12-15） |
| P5 | 實機驗證：照下面的清單接上轉接器逐項確認。先交付驗證工具：命令列工具 `acide_hwcheck`（`list`／`watch`／`scan`／`report`）、IDE「說明 > 轉接器診斷...」診斷報告（`services/hw_report.*`）、每個 V 項目對應的自動測試；步驟 `docs/EDGE_HW_VERIFICATION.md`、紀錄表 `docs/EDGE_HW_RECORD.md`、手冊 6.6 與 10.6（`docs/EDGE_SENSORS.md` 10.20） | 軟體部分完成（驗證工具、診斷報告、自動測試），實機測試暫緩（硬體不足）（2026-12-15） |

### P5 實機驗證清單（Edge 自動偵測，實機測試暫緩）

P1～P4 只用模擬出來的轉接器與連線測試過。使用者決定（2026-12-15）：硬體不足，實機測試延後。接上硬體後照 `docs/EDGE_HW_VERIFICATION.md` 逐項確認（每項先用「先用的指令」確認硬體與驅動，再在 IDE 操作），結果填 `docs/EDGE_HW_RECORD.md`。「自動測試」是同一項目用模擬的轉接器／插拔／連線跑的測試（services＝`tests/services_tests.cpp`，UI＝`tests/ui_tests.cpp`，`acide_hwcheck_tests`＝`tests/hwcheck_tests.cpp`）：

| # | 項目 | 應有的結果 | 先用的指令 | 自動測試 |
|---|---|---|---|---|
| V-1 | 7 種轉接器各插一台（CH341、CH347、FTDI、FT4222、CP2112、MCP2221、FT260） | 狀態列「USB-I2C：n」數量正確；輸出面板「[adapters] … plugged in」；設計器「轉接器（本機）」列出它與序號 | `acide_hwcheck list` | services `t_adapter_layer`、`t_adapter_watch`；UI `theAdapterListFollowsPlugIns`；`acide_hwcheck_tests` `t_list`、`t_report`、`t_usage`；TODO：IDE 診斷視窗的 UI 測試 |
| V-2 | 拔掉、再插回、換插孔 | 「pulled out」；綁序號的連線在任何插孔都找同一台；沒有序號的（CH341）依 index | `acide_hwcheck watch --seconds 60` | services `t_adapter_watch`、`t_edge_p5`（V-2：綁序號換插孔、CH341 依 index、除錯中拔插）；UI `theAdapterListFollowsPlugIns`；`acide_hwcheck_tests` `t_watch` |
| V-3 | 除錯中拔掉使用中的轉接器 | 卡片立即紅色「（已拔除）」；下一筆交易照 10.6.1 詢問；插回不接回 | IDE 說明 > 轉接器診斷（拔之前、之後；`state=in use`→`unplugged`） | services `t_edge_p5`（V-3）、`t_live_relay`；UI `theAdapterListFollowsPlugIns`（使用中被拔除）、`theCardOfAnAddedDeviceFollowsItsAdapter` |
| V-4 | 開著專案插上一台沒用到的轉接器（`live.autodetect = ask`） | 提示列出現；[Not now] 關閉；[Scan and add devices] 顯示掃描進度，[Stop] 能停 | `acide_hwcheck list` | UI `theEdgeBarOffersToScanAPluggedInAdapter`（ask／off、[略過]）；services `t_edge_scan`（停止）；UI `theEdgeScanStopsFromTheBar` |
| V-5 | bus 上接已知 sensor（例如 MPU6050 0x68）與一顆不認識的元件 | 確認視窗列出新連線、MPU6050 一列（可勾選）、不明位址只列出；[Add] 後 `.achw`、`.inc`、環境檔更新，輸出面板逐項記錄，重新建置 | `acide_hwcheck scan --type T --project X.acproj` | services `t_edge_plan`、`t_edge_scan`；UI `theEdgeBarOffersToScanAPluggedInAdapter`（確認視窗、`.achw` 與產生檔）；`acide_hwcheck_tests` `t_scan` |
| V-6 | 專案已有同位址的模擬 `mpu6050` | 新增 `mpu6050_2`，模擬位址改用下一個空的，`[datasource]` 帶 `addr=0x68` | `acide_hwcheck scan --type T --project X.acproj` | services `t_edge_plan`（名稱衝突、位址分配）；UI `theEdgeBarOffersToScanAPluggedInAdapter`（`mpu6050_2` 在 0x69）；`acide_hwcheck_tests` `t_scan` |
| V-7 | 套用後 F5 | 新裝置的卡片綠色、粗外框、分支線綠色；拔掉時變紅 | — | UI `theCardOfAnAddedDeviceFollowsItsAdapter`、`theRealDeviceCardsHaveTheirOwnColours`、`theLiveRelayTalksToARealSensor` |
| V-8 | 除錯中插上 | 不提示；輸出面板說除錯結束後提示；停止除錯後提示列出現 | — | UI `theEdgeOfferWaitsForTheDebugSessionToEnd` |
| V-9 | 專案沒有 `.achw` | 提示列 [Create and add devices]；建立 `<專案名>.achw` 並加入 | — | UI `theEdgeOfferCreatesAHardwareDescription` |
| V-10 | `live.autodetect = auto`／`off` | `auto` 直接掃描並開確認視窗；`off` 不提示 | IDE 說明 > 轉接器診斷（看 `[settings]`） | UI `theEdgeBarOffersToScanAPluggedInAdapter`（`off`）；`auto`：UI `theEdgeScanStartsAtOnceWhenAutodetectIsAuto` |
| V-11 | CH341 | 收不到 NACK：掃描用讀到的內容判斷，記錄實際找到哪些位址 | `acide_hwcheck scan --type ch341 --index 0` | services `t_edge_p5`（V-11：沒有 NACK 的掃描與規劃）、`t_live_relay`（CH341 掃描）、`t_adapter_layer`（不回報 NACK）；`acide_hwcheck_tests` `t_scan` |

## 目前測試（Linux，2026-11-20）

| 套件 | 項數 |
|---|---|
| 核心（組譯器） | 359 |
| 核心（模擬器） | 336 |
| 核心（反組譯器、交叉比對、硬體描述、積木） | 63、6、83、450 |
| 服務層（積木） | 267 |
| 服務層（其餘） | 486 |
| UI（offscreen，六個測試類別） | 141 通過、1 略過（浸泡測試） |
| 建置檔案一致性（`tests/check_build_files.py`） | 1 |
| 翻譯完整性（`tests/check_translations.py`） | 1 |

## 平台驗證

| 平台 | 工具鏈 | 結果 |
|---|---|---|
| Linux（WSL Ubuntu） | GCC 13、Qt 6.5.3；CMake **與** QMake | CMake：`ctest` 19/19 通過（2026-11-23）。QMake：檔案清單與 CMake 一致（檢查腳本通過），近期未實際用 QMake 重建 |
| Windows | MinGW 11.2、Qt 6.5.3 MinGW 版、CMake | 2026-10-19 全部通過，之後未再驗證；GUI 測試需 `ACIDE_TEST_OUT=<目錄>` 才讀得到結果（GUI 子系統無主控台） |
| Windows（MSVC 2026） | Visual Studio Community 2026（工具集 14.51），Qt 6.5.3 `msvc2019_64`，CMake＋Ninja | 零警告，核心與服務層測試通過；UI 測試 offscreen 168 項通過（2026-12-11；offscreen 需要系統字型，測試程式在 Windows 會自動指到 `%WINDIR%\Fonts`，見 PROJECT_STATUS 第 5 節）；需 `ui/msvc_stdext_compat.h`（見下）；發佈資料夾在 `dist/msvc2026/` |
| macOS | — | **尚未驗證**（此環境沒有 macOS）；程式碼未使用平台 API，檔案存取用 `std::filesystem`，預期只需 Qt 6 與 CMake／qmake |

### MSVC 2026 的注意事項

- 機器上有**系統層級環境變數**（`VSInstallDir`、`VCToolsInstallDir`、`WindowsSDK_Include_ucrt`、`VCInstallDir2017Cmty`）固定指向 VS2017，會讓新版 `vcvars64.bat` 失敗。建置腳本在呼叫 `vcvars64.bat` 前先 `set` 成空值即可，不必改系統設定。
- Qt 6.5 的 `QVarLengthArray` 需要 `stdext::make_checked_array_iterator`，VS 2026 的 STL 已移除；`ui/msvc_stdext_compat.h` 只在 `_MSC_VER >= 1950` 補上，CMake 與 qmake 都用 `/FI` 強制引入。Qt 本身沒有被修改。
- 發佈資料夾附上 VC++ 執行階段（2026-12-11 起）：`windeployqt` 之後執行 `python3 tools/check_dist.py --fix`，從本機 VS 的 `Microsoft.VC14x.CRT` 複製缺的 `msvcp140*`／`vcruntime140*`，並確認每個 exe／dll 匯入的 DLL 都在資料夾或屬於 Windows。CRT 版本要不舊於編譯器（目前編譯器 14.51、CRT 14.52）。

## 建置

```
cmake -S .. -B build -DCMAKE_PREFIX_PATH=<Qt6 路徑> && cmake --build build && ctest --test-dir build
qmake AssemblyCoreIDE.pro && make          # 另有 services_tests.pro、ui_tests.pro
python3 tests/check_build_files.py        # CMake 與 qmake 的檔案清單必須一致
```
GUI 測試用 `QT_QPA_PLATFORM=offscreen`。找不到 Qt6 時 CMake 只建服務層與其測試。
