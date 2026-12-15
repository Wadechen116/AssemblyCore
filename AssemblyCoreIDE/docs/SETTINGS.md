# 設定（Settings 對話框）

IDE_PLAN A7（v31 易用性項目 U8）。所有使用者設定集中在一個對話框：**Tools > Settings**（快捷鍵 **Ctrl+,**）。
對話框分頁列出每個設定的說明、預設值與範圍；不合法的值會被擋下，有風險的值會顯示警告。

- 設定存在使用者的 `settings.ini`（`key = value` 一行一個）；Bool 一律存成 `1` / `0`（讀取時也接受 `true` / `false`）。
- 預設值只寫在一個地方：`services/settings_catalog.cpp` 的表格。讀設定的程式都透過 `settingValue()` / `settingInt()` / `settingBool()` 取用，
  沒有存值或存的值不合法（不是數字、不是選項之一）時用預設值；整數超出範圍時夾到範圍內。
- 「重設為預設值」會把該 key 從 `settings.ini` 移除（`Settings::remove()`），之後就跟著程式的預設值走。

## 一般（general）

| key | 說明 | 預設值 | 範圍 / 選項 | 備註 |
|---|---|---|---|---|
| `ui.language` | 介面語言。「自動」依系統語言選擇 | `auto` | `auto`（自動）、`en`（English）、`zh_TW`（繁體中文） | 變更後主視窗會重建（會先詢問是否存檔） |
| `theme` | 編輯器的深色 / 淺色配色 | `dark` | `dark`、`light` | **只套用到之後開啟的分頁**；重新開啟分頁或重啟 IDE 才會全部套用 |
| `welcome.show` | 沒有開專案時，啟動（以及切換介面語言而重建視窗）時顯示 Welcome 頁（最近專案、範例） | `1` | `1` / `0` | Welcome 頁上的勾選框也是這個設定 |
| `build.debounceMs` | 停止打字後多久重新建置以顯示錯誤 | `300` ms | 0 .. 5000 ms | 大程式打字卡頓時調高 |
| `recovery.draftSeconds` | 未存檔的修改多久複製一次到復原草稿，當機後可還原 | `30` s | 0 .. 3600 s | **`0` = 關閉草稿，會警告：當機後無法救回未存檔的工作** |

## 編輯器（editor）

| key | 說明 | 預設值 | 範圍 / 選項 | 備註 |
|---|---|---|---|---|
| `blocks.zoom` | 積木程式開啟時的縮放 | `66` % | 25 .. 300 % | 66 % 約可看到 100 % 時兩倍的程式；「1:1」和 Ctrl+0 仍回到 100 % |
| `blocks.animate` | 積木吸附、移動時的柔和彈跳效果 | `1` | `1` / `0` | 電腦較慢或覺得干擾時關掉 |
| `blocks.exec.values` | 執行時每個積木顯示它剛做了什麼（讀寫的值） | `1` | `1` / `0` | 與積木編輯器「執行檢視」選單同一設定 |
| `blocks.exec.flash` | 執行時正在執行的積木閃爍並畫出流向 | `1` | `1` / `0` | 同上 |
| `blocks.exec.heat` | 依執行次數替積木上色（熱圖） | `1` | `1` / `0` | 同上 |

## 除錯（debug）

| key | 說明 | 預設值 | 範圍 / 選項 | 備註 |
|---|---|---|---|---|
| `sim.fetch_default` | 新除錯工作階段的取指模型：從 EEPROM 映像解碼（如晶片開機），或經 front end 送入 | `eeprom` | `eeprom`、`frontend` | 專案自己的模擬器參數（.simparams）優先 |
| `debug.runCycles` | Debug > Run for N cycles 預設的週期數 | `1000` cycles | 1 .. 2000000000 | 也會記住上次輸入的數字 |
| `execution.live` | 除錯時，執行時序圖的時間軸跟著正在執行的模擬器（兩個 sequencer 最近的指令） | `1` | `1` / `0` | 與執行時序圖上的「live」勾選框是同一個開關 |
| `simulator.timeline` | 在模擬器分頁的架構圖下方顯示執行控制、週期滑桿與 sequencer | `1` | `1` / `0` | 隱藏時架構圖占滿整頁；與架構圖上的「Time line」按鈕是同一個開關 |
| `autodebug.auto` | 每次建置成功後自動執行 Auto debug（只看不改） | `0` | `1` / `0` | 可及早發現執行期錯誤，但每次建置多花時間 |
| `autodebug.cycles` | Auto debug 執行程式的週期數 | `200000` cycles | 1000 .. 200000000 | 程式要跑很久才到關鍵處時調高 |
| `live.autodetect` | 插入轉接器時加入 sensor | `ask` | `ask`（先詢問：編輯器上方的提示列）／`auto`（不詢問直接掃描）／`off`（關閉） | 插上一台專案的連線都沒用到的 USB-I2C 轉接器時，掃描它的 bus，找到的 sensor 經確認後加入硬體描述；除錯中不提示，除錯結束後才提示（`docs/EDGE_SENSORS.md` 10.19） |
| `live.hotplug` | 監看 USB-I2C 轉接器插拔 | 開 | 開／關 | 轉接器清單（狀態列、硬體設計器）隨插拔更新；關掉時只在按狀態列的轉接器數量時重新列出。需要有 AutoDetectDevice 的 Windows 版（`docs/EDGE_SENSORS.md` 10.18） |
| `live.ch341_driver` | CH341 驅動 | `library` | `library`（AutoDetectDevice 函式庫）／`sdk`（WCH 的 CH341DLLA64.DLL） | 真實 I2C 裝置經 CH341 時用哪一套程式；之後開啟的連線生效。只有 Windows 版有函式庫，其他情況一律用 SDK（`docs/EDGE_SENSORS.md` 10.17） |

## 目前專案（寫入 .acproj）

這一頁只在有開專案時出現；值寫入專案檔 `.acproj`，不是 `settings.ini`，所以跟著專案走。

| key | 說明 | 預設值 | 選項 | 備註 |
|---|---|---|---|---|
| `call_model` | CALL / RET 的產生方式：inline 在每個呼叫處複製一份 subroutine；softret 只產生一份，由呼叫端存返回代號、RET 依它返回（只限 Main），程式較小 | `inline` | `inline`、`softret` | |
| `dataflow` | 組譯器是否檢查「值在讀之前已寫入」 | `warn` | `off`、`warn`、`error` | **`off` 會警告：組譯器不再檢查先寫後讀，這類錯誤只能在執行時才發現** |
| `werror` | 把警告當錯誤：有任何警告建置就失敗 | `0` | `1` / `0` | |
| `suppress` | 要隱藏的警告代碼，以空白或逗號分隔 | （空） | 文字 | 被隱藏的警告不會再顯示，只用於已確認過的警告；.acproj 中每個代碼一行 `suppress = ...` |
| `output_dir` | 建置輸出資料夾（相對於專案檔） | `out` | 文字 | |

## 刻意不放進設定對話框的 key

以下是 IDE 自己保存的狀態，不是使用者的選擇，不會出現在對話框：

- `window.*`：視窗位置、大小、docking 版面
- `recent.*`：最近開啟的專案 / 檔案清單
- `session.*`：上次開啟的分頁等工作階段狀態
- `simparams.pinned*`：模擬參數面板釘選的項目
- `isatop.*`：ISA top view 的檢視狀態
- `blocks.custom*`、`blocks.toolbox`：自訂積木與積木工具箱的狀態
- `paths.*`：測試用的路徑掛鉤
- `trace.rows` 等進階 / 內部數值

**配色覆寫** `theme.<colour>`（例如 `theme.background`、`theme.error`）與 `theme.token.*` 只能直接編輯 `settings.ini`；
對話框只提供 `theme`（dark / light）。
