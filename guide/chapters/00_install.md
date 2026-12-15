# 第 0 章 安裝與啟動

本章說明怎麼把 AssemblyCoreIDE 裝到電腦上、第一次啟動時會看到什麼、介面語言怎麼切換，以及 IDE 把設定存在哪裡。

本章所有步驟都以「乾淨的狀態」為起點：這台電腦從來沒有執行過 AssemblyCoreIDE，所以沒有設定檔、沒有「最近的專案」。

## 0.1 Windows：解壓縮（複製）即可使用

Windows 版**沒有安裝程式**，整個發佈資料夾（名稱是 `msvc2026`，由開發團隊提供）複製過去就能用。

### 0.1.1 發佈資料夾裡有什麼

| 項目 | 內容 | 說明 |
|---|---|---|
| `AssemblyCoreIDE.exe` | IDE 本體 | 雙擊它啟動 |
| `asmc.exe` | 組譯器 | 命令列工具，IDE 內部用的是同一個引擎 |
| `asmsim.exe` | 模擬器 | 命令列執行、追蹤、驗證燒錄檔 |
| `asmdis.exe` | 反組譯器 | 由邏輯映像檔（`.main.bin`、`.peri.bin`）或 EEPROM 燒錄檔還原組合語言 |
| `asmhw.exe`、`asmblk.exe` | 硬體描述工具、積木檔工具 | 命令列 |
| `acide_hwcheck.exe` | USB-I2C 轉接器檢查工具 | 命令列：列出轉接器、監看插拔、掃描匯流排、輸出診斷報告（第 10 章 10.6） |
| `Qt6Core.dll`、`Qt6Gui.dll`、`Qt6Widgets.dll`、`Qt6Network.dll` | Qt 6 執行環境 | 不可刪 |
| `platforms\`、`styles\`、`imageformats\`、`tls\`、`networkinformation\`、`generic\` | Qt 外掛 | 不可刪；少了 `platforms\qwindows.dll`，IDE 完全打不開 |
| `msvcp140.dll`、`msvcp140_1.dll`、`msvcp140_2.dll`、`vcruntime140.dll`、`vcruntime140_1.dll` | VC++ 執行階段 | 見 0.1.3 |
| `sample\` | 範例專案（01～25） | 歡迎頁與新專案精靈從這裡列出範例 |
| `docs\` | 說明文件（`.md`） | 「說明」選單與歡迎頁從這裡開文件 |
| `Guide_Manual.md`、`Guide_Manual.pdf` | 本手冊 | |
| `guide\` | 本手冊用到的範例檔案（例如第 3 章的完整專案 `guide\example\temp_alarm\`）與檢查腳本 | 手冊的步驟會指到這裡；手冊本身也列出每個需要的檔案，沒有它也能照做 |
| `conformance\`、`output\`、`lib\sensors\` | 一致性測試套件、測試用的 EEPROM 燒錄檔、感測器定義 | 進階用途 |

> **為什麼 `sample\` 與 `docs\` 要跟著 exe？** IDE 啟動時從 exe 所在的資料夾開始，往上最多找 5 層，找一個名叫 `sample`（裡面要有 `README.md`）與 `docs`（裡面要有 `V24_UPGRADE.md`）的資料夾。找不到時，歡迎頁會顯示「在 IDE 旁邊找不到範例專案（名為 "sample" 的資料夾）」之類的灰色文字，新專案精靈的「範例專案」群組也是空的。所以**請整個資料夾一起複製，不要只複製 exe**。

### 0.1.2 安裝步驟

1. 在檔案總管打開取得的 `msvc2026` 資料夾。
   → 你會看到上表列出的檔案與資料夾。
2. 把整個 `msvc2026` 資料夾複製到你要放的位置，例如 `D:\Tools\AssemblyCore`（資料夾名稱可以自取，路徑可以有中文以外的任何字；建議放在 D 槽或其他資料槽）。
   → 新位置的內容和原資料夾相同，共約 45 MB。
3. （可選）在 `AssemblyCoreIDE.exe` 上按右鍵 →「傳送到」→「桌面 (建立捷徑)」。
   → 桌面出現捷徑，之後雙擊捷徑即可啟動。

要移除時，直接刪除整個資料夾即可（設定檔在另一個位置，見 0.5）。

### 0.1.3 VC++ 執行階段

IDE 與命令列工具是用 Visual Studio 2026（MSVC）編譯的，執行時需要 VC++ 執行階段。發佈資料夾**已經附上**需要的 5 個檔案（`msvcp140.dll`、`msvcp140_1.dll`、`msvcp140_2.dll`、`vcruntime140.dll`、`vcruntime140_1.dll`，取自 VS 2026 的 `Microsoft.VC145.CRT` 14.52.36815），所以目標電腦**不需要**另外安裝「Visual C++ 可轉散發套件」。

注意事項：

- 這 5 個檔案必須和 exe 放在同一個資料夾，不可刪除或搬走。
- 發佈資料夾另外附上 10 個 USB 轉 I2C 轉接器的廠商 DLL（`CH341DLLA64.DLL`、`CH347DLLA64.DLL`、`ftd2xx.dll`、`FTD2XX64.dll`、`libmpsse.dll`、`LibFT4222-64.dll`、`LibFT260.dll`、`SLABHIDtoSMBus.dll`、`SLABHIDDevice.dll`、`mcp2221_dll_um_x64.dll`），只有接真實感測器（第 6 章）時才會用到；同樣要和 exe 放在同一個資料夾。轉接器本身的 USB 驅動仍要另外安裝（第 6 章 C-3）。
- （未確認）在完全沒有安裝過 Visual Studio 或 VC++ 可轉散發套件的電腦上實際開啟，開發團隊尚未測試過。如果雙擊後跳出「找不到 MSVCP140.dll」之類的訊息，請確認上面 5 個檔案確實在 exe 旁邊。

### 0.1.4 確認命令列工具可用（可選）

命令列工具與 IDE 用的是同一個組譯／模擬引擎，第 2 章會用它們對照 IDE 的結果。

1. 在發佈資料夾的網址列輸入 `cmd` 後按 Enter。
   → 開啟一個「命令提示字元」視窗，目前資料夾就是發佈資料夾。
2. 輸入 `asmc --help` 後按 Enter。
   → 第一行是 `usage: asmc [options] file.asm [file2.asm ...]`，接著列出所有選項（`-o PREFIX`、`--call-model M`、`--list`、`--map`、`--summary` …）。
3. 要在**任何資料夾**都能直接打 `asmc`、`asmsim`（本手冊的指令都這樣寫），在命令提示字元先執行一次 `set PATH=D:\Tools\AssemblyCore;%PATH%`（換成你的發佈資料夾）；只對這個視窗有效。詳見第 10 章 10.0。

## 0.2 Rocky Linux 8：安裝 RPM

Rocky Linux 8.10（x86_64）使用單一 RPM：`assemblycore-ide-2026.12.14-1.el8.x86_64.rpm`（約 21 MB，由開發團隊提供）。它包含 IDE、5 個命令列工具、範例與文件，並**自帶 Qt 6.5.3 執行環境**，所以目標電腦**不需要網路**，也不需要另外安裝 Qt。

### 0.2.1 安裝步驟（需要 root 權限）

1. 把 RPM 檔複製到目標電腦，例如家目錄。
2. 開啟終端機，切換到 RPM 所在的資料夾，執行：

   <!-- check: skip reason="rpm install on Rocky Linux 8 (root, another computer)" -->
   ```
   sudo dnf install ./assemblycore-ide-2026.12.14-1.el8.x86_64.rpm
   ```

   → `dnf` 列出要安裝的套件 `assemblycore-ide`，確認（輸入 `y`）後完成安裝。相依的只有 Rocky 8 桌面本來就有的系統函式庫（glibc、libstdc++、libX11、libxcb、libGL、fontconfig、freetype、glib2 等），不會去網路下載。
3. 啟動 IDE：在終端機輸入 `assemblycore-ide`，或從應用程式選單點「AssemblyCoreIDE」。
4. 命令列工具已放在 `/usr/bin`，可直接執行，例如 `asmc --help`。

### 0.2.2 RPM 安裝了哪些檔案

| 位置 | 內容 |
|---|---|
| `/usr/lib64/assemblycore-ide/bin/` | `AssemblyCoreIDE` 與 `asmc`、`asmsim`、`asmdis`、`asmhw`、`asmblk` |
| `/usr/lib64/assemblycore-ide/lib/` | 自帶的 Qt 6.5.3、ICU、xcb 相關函式庫 |
| `/usr/lib64/assemblycore-ide/plugins/` | Qt 外掛（platforms、xcbglintegrations、imageformats、platforminputcontexts） |
| `/usr/lib64/assemblycore-ide/sample/`、`docs/` | 範例專案與文件（歡迎頁、新專案精靈、說明選單用） |
| `/usr/lib64/assemblycore-ide/Guide_Manual.md`、`Guide_Manual.pdf` | 本手冊 |
| `/usr/lib64/assemblycore-ide/guide/` | 本手冊用到的範例檔案與檢查腳本 |
| `/usr/bin/assemblycore-ide`、`/usr/bin/asmc` … | 啟動捷徑 |
| `/usr/share/applications/assemblycore-ide.desktop` | 應用程式選單項目 |

> 範例與 `guide/` 在 `/usr/lib64/...` 底下，一般使用者沒有寫入權限。這沒有關係：從範例建立新專案時，IDE 會把範例**複製**到你指定的資料夾（第 2 章），範例本身不會被修改；手冊要你用 `guide/` 裡的檔案時，也一律先複製到自己的資料夾。

### 0.2.3 移除

<!-- check: skip reason="rpm removal on Rocky Linux 8 (root, another computer)" -->
```
sudo dnf remove assemblycore-ide
```

### 0.2.4 已知事項

- `ldd /usr/bin/assemblycore-ide` 會誤報找不到 Qt（它把捷徑所在的資料夾當成程式所在的資料夾），實際執行正常。
- Qt 啟動失敗時印出的「xcb-cursor0 or libxcb-cursor0 is needed」不一定代表真的缺：Qt 只在系統路徑找，不看套件自帶的資料夾。
- （未確認）在真正的 Rocky 8.10 桌面上開視窗、中文字型、輸入法，開發團隊尚未實機確認；打包時只在沒有螢幕的環境（offscreen）驗證過。

## 0.3 第一次啟動

以下以 Windows 為例；Rocky Linux 的畫面內容相同。

1. 雙擊 `AssemblyCoreIDE.exe`。
   → 開啟一個約 1280×800 的主視窗，標題列是 `AssemblyCoreIDE`。
   → 因為沒有開啟任何專案，且設定「啟動時顯示歡迎頁」預設為開，中央分頁區的第一個分頁是 **歡迎**（Welcome）頁。
2. 看一下歡迎頁的內容（由上到下）：
   - 大標題 `AssemblyCoreIDE`，下方一句說明「撰寫、組譯、模擬與除錯 Main 和 Peri sequencer 的程式，並建置 EEPROM 映像。」
   - **開始**（Start）：兩個按鈕 **新增專案...**（New Project...）、**開啟專案...**（Open Project...）。
   - **最近的專案**（Recent projects）：第一次啟動時顯示灰字「還沒有最近的專案」。
   - **範例專案**（Sample projects）：列出 `sample` 資料夾中的範例（`01 hello csr`、`02 imu gyro` …），下方灰字「按兩下範例，會複製一份成為新專案（範例本身不會被修改）。」
   - **文件**（Documents）：連結 **快速上手**、**組合語言語法**、**從規格 v24 升級**、**常見錯誤與修法**、**規格 v24 與 v31 的差異**（點了會用系統預設的程式開啟 `.md` 檔）。
   - 最下方是勾選框 **啟動時顯示這一頁**（Show this page at startup），預設已勾選。
3. 看主視窗下方的狀態列（右側由左到右）：
   - **就緒等級：L0**（橘色粗體）——建置結果可以信任到什麼程度，見第 8 章。
   - **參數：初始值**——模擬器用的硬體參數都還是初始值。
   - **除錯：未啟動**
   - **尚未建置**
   → 這些就是沒有專案時的正常狀態。開啟檔案之後，最右邊還會多一個游標位置欄位（例如 `行 12，欄 5`），見 1.6。

![第一次啟動的歡迎頁](figures/first_start_welcome.png)

> 歡迎頁不想每次出現：取消勾選「啟動時顯示這一頁」即可（與「工具 > 設定」中的「啟動時顯示歡迎頁」是同一個設定 `welcome.show`）。之後要再看，用「說明 > 歡迎頁」。

### 0.3.1 用命令列直接開專案

`AssemblyCoreIDE.exe` 可以帶一個參數：專案檔（`.acproj`）的路徑。例如：

<!-- check: skip reason="starts the GUI on Windows" -->
```
AssemblyCoreIDE.exe D:\acwork\first_sum\first_sum.acproj
```

→ IDE 啟動後直接開啟該專案，不顯示歡迎頁。

## 0.4 介面語言

介面語言由設定 `ui.language` 決定，有三個值：

| 值 | 意思 |
|---|---|
| `auto`（預設） | 依作業系統的語言：系統是中文且為繁體（或地區為台灣、香港、澳門）時用繁體中文，其他一律英文 |
| `en` | English |
| `zh_TW` | 繁體中文 |

本手冊的畫面文字都是繁體中文，英文原文寫在括號裡。如果你的 IDE 啟動後是英文：

1. 點選單 **View**（檢視）→ **Language**（語言）。
   → 子選單有三個可勾選的項目：`Automatic (system language)`（自動（系統語言））、`English`、`繁體中文`；目前選中的是 `Automatic (system language)`。
2. 點 **繁體中文**。
   → 如果有未存檔的修改，會先問要不要存檔（「尚有未儲存的變更／要儲存所有變更嗎？」）；選「取消」則什麼都不變。
   → 主視窗**重建**一次：選單、面板標題、狀態列都換成中文。目前開著的專案會自動重新開啟。
   → 沒有開啟專案時，重建後中央仍是歡迎頁（同 0.3）。

同一個設定也可以在「工具 > 設定 > 一般 > 語言」修改（第 8 章）。

已翻譯的範圍：選單、面板、對話框、狀態列。組譯器的錯誤訊息、模擬器的停止原因、指令說明文字仍是英文（例如錯誤 `E301: undefined label 'lop'`）。

## 0.5 設定存在哪裡

IDE 的設定是一個純文字檔 `settings.ini`，每行一個 `key = value`：

| 系統 | 位置 |
|---|---|
| Windows | `%LOCALAPPDATA%\AssemblyCore\AssemblyCoreIDE\settings.ini`（例如 `C:\Users\<使用者>\AppData\Local\AssemblyCore\AssemblyCoreIDE\settings.ini`） |
| Rocky Linux | `~/.config/AssemblyCore/AssemblyCoreIDE/settings.ini` |

要點：

- 設定在**結束 IDE 時**寫入這個檔案。第一次啟動、什麼都沒改就關掉，也會產生這個檔案（內容可能只有視窗位置）。
- 裡面除了「工具 > 設定」可以改的項目，還有 IDE 自己記住的狀態：視窗位置與面板配置（`window.*`）、最近的專案（`recent.*`）、每個專案上次開著的分頁（`session.*`）、每個專案的中斷點與監看運算式（`breakpoints.*`、`watchexprs.*`、`datawatches.*`）等。
- **要回到「乾淨的狀態」**（例如照本手冊從頭練習）：先關閉 IDE，再刪除（或改名）這個 `settings.ini`。下次啟動就和第一次一樣。
- 專案自己的選項（呼叫模型、資料流檢查、輸出資料夾…）不存在這裡，而是存在專案檔 `.acproj` 裡，跟著專案走（第 2 章）。
- 未存檔修改的復原草稿也不在這裡，而在各專案資料夾的 `.acide\drafts\`（第 8 章）。
