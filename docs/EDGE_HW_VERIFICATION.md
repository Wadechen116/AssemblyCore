# Edge 自動偵測實機驗證（P5）

**狀態：軟體部分完成，實機測試暫緩（硬體不足），2026-12-15。**

Edge 自動偵測 P1～P4（`docs/EDGE_SENSORS.md` 10.17～10.19）只用模擬出來的轉接器、插拔事件與 I2C 連線（`ListingProvider`、`ManualHotplug`、`FakeLink`）測試過。P5 是接上真正的 USB-I2C 轉接器逐項確認 V-1～V-11（清單在 `AssemblyCoreIDE/docs/IDE_PLAN.md`“P5 實機驗證清單”）。使用者決定（2026-12-15）：硬體不足，**實機測試延後**；P5 先交付一套驗證工具，等硬體到了照本文件做、結果填 `docs/EDGE_HW_RECORD.md`。

| 交付項目 | 用途 | 狀態 |
|---|---|---|
| 命令列工具 `acide_hwcheck`（不用 Qt，放在發佈資料夾、IDE 執行檔旁邊） | 不開 IDE 先確認：這台電腦看得到哪些轉接器、插拔事件、bus 上每個位址讀到什麼、P4 會加入什麼（只規劃，不寫任何檔案） | 軟體完成 |
| IDE 的 說明 > 轉接器診斷... | 在 IDE 裡看同一份報告，並可 [重新整理]／[複製]／[儲存...]，附在紀錄表或問題回報 | 軟體完成 |
| 自動測試 | 每個 V 項目對應的模擬測試（下表“自動測試”欄），證明程式邏輯；實機只確認硬體與驅動那一段 | 完成 |
| 本文件、紀錄表 `docs/EDGE_HW_RECORD.md`、手冊第 6 章 6.6 與第 10 章 10.6 | 步驟與紀錄 | 完成 |

IDE 的入口是「說明 > 轉接器診斷...」（Help > Adapter Diagnostics...），視窗「轉接器診斷」有 [重新整理] [複製] [儲存...] [關閉]；命令列的 `acide_hwcheck.exe` 和 IDE 放在同一個發佈資料夾。

---

## 1. 要準備的東西

| 項目 | 內容 |
|---|---|
| 電腦 | **Windows x64**（AutoDetectDevice 函式庫與廠商 DLL 只有 Windows 版；Linux 版列不出轉接器，只能驗證“列不出來”的說明，見 3.1）。發佈資料夾 `dist/msvc2026/`（IDE、`acide_hwcheck.exe`、廠商 DLL、`lib/sensors/`） |
| 轉接器（V-1 每種一台） | CH341（I2C 模式，1A86:5512）、CH347、FTDI（FT2232H 或 FT4232H）、FT4222、CP2112、MCP2221、FT260。至少要有：**一台有序號的**（V-2 換插孔，例如 CH347 或 FTDI）、**一台 CH341**（V-11）。各自的驅動照廠商說明安裝；`CH341DLLA64.DLL` 等 DLL 已在發佈資料夾 |
| 已知 sensor | MPU6050（GY-521 模組），位址 0x68，WHO_AM_I（0x75）應讀到 0x68；定義在 `lib/sensors/MPU6050.achw` |
| 一顆不認識的元件 | 任何會回應的 I2C 元件，但不是 `lib/sensors/` 裡的（MPU6050、TMP102、HDC1080），例如 24C02 EEPROM（0x50）。用來確認“有回應、無法辨識（不加入）” |
| 接線 | SDA、SCL、3.3 V、GND；I/O 電壓切到 3.3 V（手冊 6.2 的 C-1～C-6、R-15）。**不要**接 RS-232 模組 |
| 範例專案 | 用「新增專案」精靈從範例 `22 ch341 mpu6050` 複製出兩份：**A**（保留 `board.achw`，已有模擬的 `mpu6050` 0x68，V-4～V-8、V-10、V-11）與 **B**（從專案移除 `.achw`，或新增一個沒有硬體描述的空專案，V-9）。不要直接開 `sample` 裡的原件 |
| 紀錄 | `docs/EDGE_HW_RECORD.md` 的副本；IDE 版本（說明 > 關於）、轉接器型號與序號 |

IDE 的設定在 **工具 > 設定(S)...**（Ctrl+,）的「模擬與除錯」頁：「插入轉接器時加入 sensor」（`live.autodetect`，預設「先詢問」`ask`）、「監看 USB-I2C 轉接器插拔」（`live.hotplug`，預設開）、`live.ch341_driver`（`library`＝經 AutoDetectDevice，預設；`sdk`＝直接用 WCH SDK，SDK 開的 CH341 不會出現在清單）。開始前確認是預設值。

---

## 2. 診斷報告

同一份文字報告有兩個來源：

- IDE 的 說明 > 轉接器診斷...：視窗「轉接器診斷」，按鈕 [重新整理]（重新尋找轉接器並重做報告）、[複製]（複製到剪貼簿）、[儲存...]（存成文字檔，預設檔名 `adapter_report.txt`）（`ui/hw_diagnostics.cpp`）。IDE 的報告包含 IDE 的實際狀態：轉接器的使用狀態（`state`）、所有 `live.*` 設定與 `live.record`、開啟中專案的連線綁哪一台（本機設定）、最近 5 次掃描（P4 插上時的掃描與硬體設計器的 [掃描匯流排]）。
- `acide_hwcheck report [--project X.acproj] [--out FILE]`：不開 IDE 也能產生，但它不讀 IDE 的設定與綁定，也沒有掃描紀錄（3 節）。

報告是**英文**（要附在回報裡），格式固定（`AssemblyCoreIDE/services/hw_report.cpp` 的 `formatHwReport`），內容依序是：

```
USB-I2C adapter report
program: <程式與版本>
platform: <平台>
time: <YYYY-MM-DD HH:MM:SS>
AutoDetectDevice library: linked | not in this build
CH341 driver: library | sdk
plug-in watching: on | off -- <原因>
connection types: ch341 ch347 ftdi ft4222 cp2112 mcp2221 ft260

[adapters] <台數>
  <標籤>  type=<類型> index=<n> serial=<序號或 -> state=free|in use|unplugged [(<持有者>)] [no-nack]  ["<說明>"]

[types that cannot be listed] <數量>          （沒有時整段不出現）
  <類型>: <原因>

[settings]
  live.<key> = <值>                           （沒有時「(none)」）

[project] <專案檔或 (none)>
  connection <名稱>  type=<類型> adapter=serial <序號> | index <n>  plugged in | not plugged in

[scans] <次數>                                （沒有掃描過時整段不出現）
  scan of <轉接器> (serial <序號>) at <kHz> kHz, <時間>[ -- this adapter cannot see a NACK: found by what the registers read]
    0x68  ack   00=.. 01=..  MPU6050
    0x50  ack   00=.. 01=..  (identity not known)
```

- `plug-in watching: off` 的原因：Linux 版或沒有函式庫的建置是`watching for adapters being plugged in needs the Windows build of the IDE with the AutoDetectDevice library`；IDE 裡關掉設定時是`the setting live.hotplug is off (the list is made when asked)`。
- `state`：`free`（插著、沒人用）、`in use`（除錯、測試連線或掃描持有；括號裡是持有者 `debug`／`test`／`scan`）、`unplugged`（有人持有但已拔除）。`no-nack`＝這台收不到 NACK（CH341）。
- 掃描列（`formatScanLines`）：位址、`ack`（因為有 ACK 而找到）或 `read`（收不到 NACK 的轉接器：因為讀到的內容不是兩個 0xFF 而找到）、暫存器 0x00／0x01 讀到的值（`00=..`、`01=..`；NACK 時是 `-`）、對上的 sensor 名稱或 `(identity not known)`。掃描失敗時是一行 `failed: <原因>`；沒有任何位址回應時是 `no address answered`。
- **附在紀錄的方法**：每個 V 項目做完按 [儲存...]（或 `acide_hwcheck report --out V-n.txt`），檔名 `V-n_<日期>.txt`，貼在 `docs/EDGE_HW_RECORD.md` 第 2 節，或附檔並在「備註」寫檔名。失敗時一定要附。


---

## 3. `acide_hwcheck` 快速參考

`acide_hwcheck --help`（`AssemblyCoreIDE/tools/hwcheck/hwcheck.cpp` 的 `usageText`）：

```
usage: acide_hwcheck COMMAND [options]
  list                                   the USB-I2C adapters plugged in now, per connection type, and the types that
                                         cannot be listed (and why)
  watch [--seconds N]                    print each adapter plugged in or pulled out, with the time, for N seconds
                                         (default 30; Ctrl+C stops)
  scan --type T [--serial S | --index N] [--khz K] [--project X.acproj] [--sensors DIR]
                                         scan addresses 0x08..0x77 of one adapter, then show the plan the IDE would make
                                         from it (dry run: no file is written)
  report [--project X.acproj]            the adapter report (as Help > Adapter Diagnostics in the IDE)
common options:
  --out FILE                             also write the output to FILE
  --ch341-driver library|sdk             which code reaches a CH341 (default: library when this build has it)
  --help                                 this text
exit codes: 0 ok, 2 usage error, 3 no adapter of that type / serial / index, 4 scan failed or adapter could not be opened
```

| 指令 | 印出什麼 |
|---|---|
| `list` | 標頭（`acide_hwcheck list, <時間>`、`platform:`、`AutoDetectDevice library:`、`CH341 driver:`），每種類型一行：`<類型>: n adapter(s)` 加每台一行 `<標籤>  type=<類型> index=<n> serial=<序號或 -> [no-nack]`，或 `<類型>: none plugged in`，或 `<類型>: cannot be listed -- <原因>`；最後 `total: n adapter(s) listed, m type(s) cannot be listed, k type(s) registered` |
| `watch` | 標頭、`adapters now: n` 與目前的清單、`plug-in watching: on`、`watching for N s: plug in or pull out an adapter (Ctrl+C stops)`；之後每個事件一行 `<時間>  plugged in   <轉接器>` 或 `<時間>  pulled out   <轉接器>`；結束時 `time is up: a plugged in, b pulled out`（Ctrl+C 時 `stopped: …`）。不能監看時印 `plug-in watching: off -- <原因>` 與 `nothing to watch: …` 後結束 |
| `scan` | 標頭、`project:`、`sensor library:`（預設依 `ACIDE_HOME`、再從程式資料夾往上找 `lib/sensors/`）、`identities: n` 與每個識別碼（`<sensor>  register 0x75 reads 0x68  default address 0x68`）、`adapter: <轉接器>`；掃描列（第 2 節 `formatScanLines`，標頭是 `scan of <轉接器> … at <kHz> kHz, <時間>`）；然後 `plan (dry run: nothing is written)`：`connection <名稱>  type=… speed=… kHz  adapter=serial …／index …`、每個裝置 `device <名稱>  sensor=<sensor> DeviceMap=<n> address=<模擬位址> real=<實體位址> live over <連線>`（`(definition from the sensor library)`、`note: …`）、`unknown <位址>  00=.. 01=..  (identity not known: listed only)`、`skipped …`、`n device(s), m unknown, k skipped`、`check: the changes pass validateHardware`（或 `no known sensor: the IDE would offer nothing to add`） |
| `report` | 第 2 節的報告。**不讀 IDE 的設定**：`[settings]` 只有 `live.ch341_driver`；`--project` 的連線一律以 index 0 比對（最後一行註明），沒有 `[scans]`。要看 IDE 實際的設定、綁定與最近的掃描，用 IDE 的 Adapter Diagnostics |

- `scan` 不寫入任何檔案、不改專案：它只讀（與 IDE 掃描相同的 `scanConnection`），再用 `planEdge` 印出 P4 **會**加入什麼。所以可以在開 IDE 之前先確認硬體與驅動，失敗時也比較容易分出是硬體還是 IDE 的問題。
- `--sensors DIR`：識別碼來源的 sensor 定義資料夾（預設發佈資料夾的 `lib/sensors/`）；`--project`：加上專案 `.achw` 的定義，規劃時考慮專案已有的裝置（V-6）。
- `acide_hwcheck` 是另一個程式：它看不到 IDE 持有的轉接器（清單沒有 `state`），IDE 在除錯中持有的轉接器它開不起來（結束碼 4）；先停止除錯或關閉 IDE。`--type` 不認得、`--khz` 不是該類型的速度、同時給 `--serial` 與 `--index` 都是結束碼 2。

### 3.1 沒有硬體時（Linux 或沒插轉接器）

`acide_hwcheck list` 在 Linux 版列不出任何轉接器，每種類型一行 `<類型>: cannot be listed -- <原因>`（報告裡是 `[types that cannot be listed]`），原因是程式裡的文字：

- CH341：`listing CH341 adapters is not offered: it would open every index (choose the index in the connection's settings)`（`scan --type ch341` 改用 index 0 試，Linux 上失敗：`CH341 is supported on Windows only (docs/EDGE_SENSORS.md R-16)`，結束碼 4）
- 其他：`<類型> needs the Windows build of the IDE with the AutoDetectDevice library (it is not supported on this platform)`
- 插拔監看：`plug-in watching: off -- watching for adapters being plugged in needs the Windows build of the IDE with the AutoDetectDevice library`

Linux 版（沒有硬體）實際執行 `acide_hwcheck list` 的輸出（時間每次不同），結束碼 0：

```
acide_hwcheck list, 2026-12-15 13:05:37
platform: Linux x64 (GCC)
AutoDetectDevice library: not in this build
CH341 driver: sdk (default; acide_hwcheck reads no IDE settings)
ch341: cannot be listed -- listing CH341 adapters is not offered: it would open every index (choose the index in the connection's settings)
ch347: cannot be listed -- CH347 needs the Windows build of the IDE with the AutoDetectDevice library (it is not supported on this platform)
ftdi: cannot be listed -- FT2232H/FT4232H needs the Windows build of the IDE with the AutoDetectDevice library (it is not supported on this platform)
ft4222: cannot be listed -- FT4222 needs the Windows build of the IDE with the AutoDetectDevice library (it is not supported on this platform)
cp2112: cannot be listed -- CP2112 needs the Windows build of the IDE with the AutoDetectDevice library (it is not supported on this platform)
mcp2221: cannot be listed -- MCP2221 needs the Windows build of the IDE with the AutoDetectDevice library (it is not supported on this platform)
ft260: cannot be listed -- FT260 needs the Windows build of the IDE with the AutoDetectDevice library (it is not supported on this platform)
total: 0 adapter(s) listed, 7 type(s) cannot be listed, 7 type(s) registered
```

`acide_hwcheck watch` 在沒有插拔監看時列出目前清單、印出 `nothing to watch: plug-ins and pull-outs cannot be seen on this PC (list again with 'acide_hwcheck list')` 後立刻結束（結束碼 0）。

---

## 4. 逐項步驟

每一項：先跑表中的 `acide_hwcheck` 指令確認硬體與驅動（IDE 要先關閉，或至少不在除錯中），再在 IDE 裡操作。畫面文字以**繁體中文介面**為準，括號裡是英文介面的原文（`AssemblyCoreIDE/ui/main_window.cpp`、`ui/translations/acide_zh_TW.ts`）。`<轉接器>` 是 IDE 顯示的名稱：標籤，有序號且標籤沒有包含序號時加 `" (序號)"`，例如 `CH347 #0 (A1B2C3)`、`CH341 #0`（`ui/adapter_texts.h` 的 `adapterName`）。

| # | 先用的指令 | 自動測試（模擬） |
|---|---|---|
| V-1 | `acide_hwcheck list` | services `t_adapter_layer`、`t_adapter_watch`；UI `theAdapterListFollowsPlugIns`；`acide_hwcheck_tests` `t_list`、`t_report`、`t_usage`；UI `theAdapterDiagnosticsReportWhatThePcSees`、`theAdapterReportKeepsTheLastFiveScans` |
| V-2 | `acide_hwcheck watch --seconds 60` | services `t_adapter_watch`、`t_edge_p5`（V-2：綁序號換插孔、CH341 依 index、除錯中拔插）；UI `theAdapterListFollowsPlugIns`；`acide_hwcheck_tests` `t_watch` |
| V-3 | IDE 說明 > 轉接器診斷（拔之前、之後各存一次；`acide_hwcheck` 看不到 IDE 持有的轉接器） | services `t_edge_p5`（V-3）、`t_live_relay`；UI `theAdapterListFollowsPlugIns`（使用中被拔除）、`theCardOfAnAddedDeviceFollowsItsAdapter`（暫停中拔除卡片立即變紅） |
| V-4 | `acide_hwcheck list` | UI `theEdgeBarOffersToScanAPluggedInAdapter`（ask／off、[略過]）；services `t_edge_scan`（停止）；UI `theEdgeScanStopsFromTheBar`（提示列 [停止]） |
| V-5 | `acide_hwcheck scan --type <類型> --project A.acproj` | services `t_edge_plan`、`t_edge_scan`；UI `theEdgeBarOffersToScanAPluggedInAdapter`（確認視窗、`.achw` 與產生檔）；`acide_hwcheck_tests` `t_scan` |
| V-6 | `acide_hwcheck scan --type <類型> --project A.acproj` | services `t_edge_plan`（名稱衝突、位址分配）；UI `theEdgeBarOffersToScanAPluggedInAdapter`（`mpu6050_2` 在 0x69）；`acide_hwcheck_tests` `t_scan` |
| V-7 | — | UI `theCardOfAnAddedDeviceFollowsItsAdapter`（P4 加入的裝置：除錯中 source 1、拔除後 4、下次除錯回到 1）、`theRealDeviceCardsHaveTheirOwnColours`、`theLiveRelayTalksToARealSensor` |
| V-8 | — | UI `theEdgeOfferWaitsForTheDebugSessionToEnd` |
| V-9 | — | UI `theEdgeOfferCreatesAHardwareDescription` |
| V-10 | IDE 說明 > 轉接器診斷（看 `[settings]`） | UI `theEdgeBarOffersToScanAPluggedInAdapter`（`off`）；`auto`：UI `theEdgeScanStartsAtOnceWhenAutodetectIsAuto` |
| V-11 | `acide_hwcheck scan --type ch341 --index 0 --project A.acproj` | services `t_edge_p5`（V-11：沒有 NACK 的掃描與規劃）、`t_live_relay`（CH341 掃描）、`t_adapter_layer`（不回報 NACK）；`acide_hwcheck_tests` `t_scan` |

services＝`AssemblyCoreIDE/tests/services_tests.cpp`、UI＝`AssemblyCoreIDE/tests/ui_tests.cpp`、`acide_hwcheck_tests`＝`AssemblyCoreIDE/tests/hwcheck_tests.cpp`（用模擬的轉接器跑 `acide_hwcheck` 的指令）。


### V-1 每種轉接器各插一台

1. 一次插一台（CH341、CH347、FTDI、FT4222、CP2112、MCP2221、FT260），每插一台跑 `acide_hwcheck list`。
   *應有的輸出*：這個類型那一行是 `<類型>: 1 adapter(s)`，下面一行 `<標籤>  type=<類型> index=<n> serial=<序號或 ->`，CH341 行尾有 ` no-nack`；最後一行 `total:` 的台數加一。這個類型若是 `cannot be listed -- <原因>`，就是驅動、DLL 或平台的問題，記下原因。
2. 開 IDE 與專案 A。
   *應有的畫面*：狀態列「USB-I2C：n」（`USB-I2C: %1`），n＝插著的台數；滑鼠移上去每台一行`<轉接器>: 已插上`（`plugged in`），最後「按一下重新尋找轉接器。」（`Click to look for adapters again.`）。
3. IDE 開著時再插下一台。
   *應有的畫面*：輸出面板「[adapters] `<轉接器>` 已插上」（`[adapters] %1 plugged in`）；狀態列的數字加一。
4. 檔案 → 硬體(&H) → 開啟硬體設計器(&O) →「裝置資料來源」→「連線（轉接器）」表，把一條連線的「類型」改成這台的類型。
   *應有的畫面*：「轉接器（本機）」下拉列出它：`<轉接器>  -  已插上`（有序號時含序號）。
5. 說明 > 轉接器診斷... → [儲存...]。

**記錄**：每種類型一列：型號、序號（沒有寫“無”）、`list` 是否列出、狀態列數字、設計器是否列出、報告檔名。

### V-2 拔掉、再插回、換插孔

1. 先跑 `acide_hwcheck watch --seconds 60`，在 60 秒內：拔掉一台有序號的、插回**同一個**插孔、再拔掉插到**另一個**插孔；CH341 也做一次。
   *應有的輸出*：開頭 `plug-in watching: on`；每個事件一行 `<時間>  plugged in   <轉接器>` 或 `<時間>  pulled out   <轉接器>`（`<轉接器>` 含 `type=`、`index=`、`serial=`）；結束時 `time is up: a plugged in, b pulled out`。連續事件被合併、驅動就緒要等約 250 ms（函式庫做的，`docs/EDGE_SENSORS.md` 10.18）。
2. 在 IDE（專案 A）重做一次。
   *應有的畫面*：輸出面板「[adapters] `<轉接器>` 已拔除」（`[adapters] %1 pulled out`）、「[adapters] `<轉接器>` 已插上」；狀態列數字跟著變。
3. 在設計器把連線綁到有序號的那台（「轉接器（本機）」選它），存檔；拔掉、換插孔插回。
   *應有的畫面*：拔掉時「轉接器（本機）」顯示「序號（未插上）」、「狀態」欄「未插上」（`not plugged in`）；插到別的插孔後仍是**同一台**（同一個序號），狀態回到「已插上」。CH341（沒有序號）依 index：第一塊插上的是 #0。

**記錄**：`watch` 的輸出（貼上）、換插孔前後的 index 與序號、綁序號的連線是否仍找到同一台、CH341 的 index 是否照插入順序。

### V-3 除錯中拔掉使用中的轉接器

1. 專案 A 的 `mpu6050` 設成 live、這台轉接器（6.4、6.6），F5 開始除錯，確認卡片綠色。
2. 拔掉轉接器。
   *應有的畫面*：ISA Top 上用這台的卡片**立即**變紅，標籤「`<轉接器>`（已拔除）」（`%1 (pulled out)`），紅色粗外框；輸出面板：「[live] 連線 `<連線>`：`<轉接器>` 在模擬使用中被拔除。它的裝置卡片會標示，下一筆交易會失敗（docs/EDGE_SENSORS.md 10.6.1）；這次除錯中插回去不會接回，下次除錯才用。」；狀態列「USB-I2C：n，1 已拔除」（`USB-I2C: %1, %2 pulled out`），提示裡這台是「使用中被拔除（除錯）」。
3. 讓程式繼續跑到下一筆交易。
   *應有的畫面*：「連線失敗」（`Connection failed`）視窗，按鈕「改用虛擬 I2C 模組」／「停止模擬」（預設「停止模擬」）。
4. 除錯中插回。
   *應有的畫面*：輸出面板「[adapters] `<轉接器>` 已插上」後面接「 -- 連線 `<連線>` 下次除錯才用」；**不會**接回，卡片保持原狀。
5. 拔之前與之後各存一次 IDE 的診斷報告（說明 > 轉接器診斷... → [重新整理] → [儲存...]）。
   *應有的輸出*：`[adapters]` 裡這台拔之前 `state=in use (debug)`；拔之後（除錯中）`state=unplugged (debug)`。

**記錄**：卡片變紅花了多久（“立即”或幾秒）、輸出面板文字、連線失敗視窗是否出現、插回後的行為。

### V-4 開著專案插上一台沒用到的轉接器（`live.autodetect = ask`）

1. 先 `acide_hwcheck list` 確認這台列得出來。開 IDE、專案 A，**不要除錯**；確認設定「插入轉接器時加入 sensor」是「先詢問」。
2. 插上一台專案的連線**沒有**綁定的轉接器。
   *應有的畫面*：輸出面板「[adapters] `<轉接器>` 已插上」；編輯器分頁上方的提示列「已插入 `<轉接器>`：要掃描它匯流排上的 sensor 並加入硬體描述嗎？」，按鈕 [掃描並加入裝置] [略過]（`Scan and add devices`／`Not now`）。
3. 按 [略過]：提示列消失，什麼都不改。拔掉再插上：再問一次。
4. 按 [掃描並加入裝置]。
   *應有的畫面*：提示列「正在 `<轉接器>` 上尋找 sensor：位址 0x..」，位址從 0x08 往上數，右邊 [停止]。掃描期間可以繼續編輯。
5. 再做一次，掃描中按 [停止]。
   *應有的畫面*：停在下一個位址；已找到的照樣進確認視窗（各 sensor 預設位址的識別碼仍會讀一次，所以放在預設位址的 sensor 可能仍被找到）。
6. 插上**已經綁定**到專案連線的那台：**不**出現提示列。

**記錄**：提示列文字、掃描 0x08～0x77 花了多久、[停止] 多久生效。

### V-5 bus 上接已知 sensor 與一顆不認識的元件

1. bus 上接 MPU6050（0x68）與不認識的元件（例如 0x50），先跑 `acide_hwcheck scan --type <類型> [--serial S] --project A.acproj`。
   *應有的輸出*：掃描列（第 2 節）有 `0x68  ack   00=.. 01=..  MPU6050` 與 `0x50  ack   00=.. 01=..  (identity not known)`；之後 `plan (dry run: nothing is written)` 下有 `connection …`、`device mpu6050_2  sensor=MPU6050 …`、`unknown 0x50 …  (identity not known: listed only)`、`check: the changes pass validateHardware`；沒有寫任何檔案（專案資料夾的檔案時間不變）。
2. 在 IDE 插上轉接器 → [掃描並加入裝置]。
   *應有的畫面*：輸出面板「[adapters] `<轉接器>`：1 個已知 sensor，另有 1 個位址有回應」（`[adapters] %1: %2 known sensor(s), %3 other address(es) answered`）；確認視窗「加入在 `<轉接器>` 上找到的 sensor」，說明「以下變更會寫入硬體描述（board.achw）。取消勾選的裝置不會加入。」，三欄「新增」「位址」「內容」：
   - 第一列「連線 `<連線>`（`<類型>`，100 kHz），綁定到 `<轉接器>`」（沒有勾選框）；
   - 「新裝置 `<名稱>`：MPU6050，DeviceMap n，經由 `<連線>` 連到實體」，可勾選（預設勾選）；
   - 位址 0x50 一列「有回應（讀到 0x12 0x34），無法辨識（不加入）」（讀到的值是示意），沒有勾選框。
3. 按 [新增]。
   *應有的結果*：`board.achw` 多了 `[connection …]`、`[device …]`、`[datasource]` 一行 `… = live …`；產生的 `.inc`（多一個 `DEV_*` 常數）與環境檔一起更新；輸出面板每項一行「[adapters] 已加入 board.achw：…」（`[adapters] added to %1: %2`）；狀態列短暫「已把在 `<轉接器>` 上找到的 sensor 加入硬體描述」；自動重新建置。使用者的程式不變。
4. 再做一次，取消勾選 MPU6050 再按 [新增]：只加入連線（或回報 `nothing to add`）。

**記錄**：`scan` 的輸出（貼上）、確認視窗各列、加入後 `board.achw` 的差異（`git diff` 或貼上）、重新建置是否成功。

### V-6 專案已有同位址的模擬 `mpu6050`

專案 A 本來就有模擬的 `mpu6050`（0x68），所以 V-5 就是這個情況；若 V-5 已取消勾選，重新複製一份專案 A 再做。

1. `acide_hwcheck scan ... --project A.acproj` 的規劃應有一行 `device mpu6050_2  sensor=MPU6050 DeviceMap=1 address=0x69 real=0x68 live over <連線>  note: simulated at 0x69: 0x68 is mpu6050's`。
2. IDE 確認視窗那一列：「新裝置 mpu6050_2：MPU6050，DeviceMap 1，經由 `<連線>` 連到實體」，後面註明 ` -- simulated at 0x69: 0x68 is mpu6050's`。
3. [新增] 後 `board.achw`：`[device mpu6050_2]` 的 `addr = 0x69`、`index = 1`、`kind = virtual`、`sensor = MPU6050`；`[datasource]` 一行 `mpu6050_2 = live <連線> addr=0x68`；原本的 `mpu6050` 不變。

**記錄**：新裝置名稱、模擬位址、`[datasource]` 那一行。

### V-7 套用後 F5

1. V-5／V-6 套用後 F5。
   *應有的畫面*：新裝置的卡片**綠色**、**粗**外框、連到它的分支線**綠色**，來源標籤是 `<轉接器>`；數值是 sensor 實際回傳的（程式要讀 `DEV_MPU6050_2` 才會有交易）。其他虛擬裝置是細外框、灰色分支線。
2. 除錯中拔掉：卡片變**紅**（粗外框、紅色分支線），同 V-3。

**記錄**：截圖（ISA Top，含綠色與紅色兩張）、讀到的數值是否合理（WHO_AM_I 0x68）。

### V-8 除錯中插上

1. 專案 A 除錯中，插上一台沒用到的轉接器。
   *應有的畫面*：**沒有**提示列；輸出面板「[adapters] `<轉接器>`：除錯結束後會詢問是否掃描它的 sensor」。
2. 停止除錯。
   *應有的畫面*：提示列出現（同 V-4）。除錯中又拔掉的不問；同時插好幾台時一次問一台。

**記錄**：輸出面板文字、停止後多久出現提示列。

### V-9 專案沒有 `.achw`

1. 開專案 B（沒有硬體描述），插上轉接器。
   *應有的畫面*：提示列「已插入 `<轉接器>`。這個專案沒有硬體描述：要建立一份，並加入在這個轉接器匯流排上找到的 sensor 嗎？」，按鈕 [建立並加入裝置] [略過]。
2. 按 [建立並加入裝置]。
   *應有的結果*：專案資料夾多了 `<專案名>.achw`（名稱已被用時 `_2`…），輸出面板「已建立硬體描述 `<專案資料夾>/<專案名>.achw`」，接著掃描與確認視窗同 V-5。即使沒有找到 sensor，這個新描述也留著。

**記錄**：建立的檔名、之後的步驟是否同 V-5。

### V-10 `live.autodetect = auto`／`off`

1. 設定「插入轉接器時加入 sensor」改成「不詢問直接掃描」（`auto`），插上沒用到的轉接器。
   *應有的畫面*：不出現詢問的提示列，直接「正在 `<轉接器>` 上尋找 sensor：位址 0x..」；確認視窗照樣出現，按 [新增] 才改。
2. 改成「關閉」（`off`），再插一次。
   *應有的畫面*：只有輸出面板「[adapters] `<轉接器>` 已插上」，沒有提示列、沒有掃描。
3. IDE 診斷報告（說明 > 轉接器診斷...）的 `[settings]` 應顯示 `live.autodetect = auto`／`off`（`acide_hwcheck report` 不讀 IDE 設定）。
4. 做完改回「先詢問」。

**記錄**：兩種設定的行為、報告的 `[settings]` 段。

### V-11 CH341

1. bus 上接 MPU6050 與不認識的元件，`acide_hwcheck scan --type ch341 --index 0 --project A.acproj`。
   *應有的輸出*：掃描標頭行尾是 `-- this adapter cannot see a NACK: found by what the registers read`；找到的位址是 `read`（不是 `ack`）。判斷方式：暫存器 0x00／0x01 不是兩個都讀到 0xFF，或某個 sensor 的識別碼相符，才算有裝置。
2. 在 IDE 用 CH341 做一次 V-5。
   *應有的畫面*：確認視窗的內容同 V-5；設計器的 [掃描匯流排] 結果下方說明 CH341 收不到 NACK：暫存器 0x00／0x01 不是都讀到 0xFF，或 sensor 的識別碼相符，才算有裝置；那兩個暫存器剛好讀到 0xFF 的裝置會漏掉。
3. 拔掉一顆 sensor 再掃描一次：那個位址應消失（讀到 0xFF 0xFF）。

**記錄**：**實際找到哪些位址**（與 bus 上真正接的比較：有沒有漏掉、有沒有多出來的）、各位址讀到的 byte、使用的 `live.ch341_driver`（`library` 或 `sdk`；`sdk` 時另做一次）。

---

## 5. 失敗時

- 先存診斷報告（[儲存...] 或 `acide_hwcheck report --out`），看 `[types that cannot be listed]`（驅動、DLL、平台）、`[adapters]` 的 `state`（被別的程式或除錯占用）、`[scans]` 的 `failed:` 原因。
- `acide_hwcheck` 也失敗 → 硬體、驅動或函式庫的問題（記下結束碼：3 找不到轉接器、4 掃描失敗或開不起來）；`acide_hwcheck` 正常但 IDE 不對 → IDE 的問題，附報告與輸出面板的內容。
- 結果填 `docs/EDGE_HW_RECORD.md`，失敗的列「備註」寫現象與報告檔名。

相關：`docs/EDGE_SENSORS.md` 10.17～10.20；手冊第 6 章 6.5、6.6，第 10 章 10.6；`AssemblyCoreIDE/docs/IDE_PLAN.md`“P5 實機驗證清單”。
