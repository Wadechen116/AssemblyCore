# AssemblyCoreIDE 操作手冊

從無到有，一步一步操作 AssemblyCoreIDE：手敲代碼、積木拼接、虛擬與真實 I2C Edge 裝置、ISA Top 與模擬器參數、EEPROM 燒錄檔與命令列工具。每一步都寫出操作、會看到的結果與原因；手冊裡的指令與 IDE 步驟由自動測試逐步重現（guide/check_guide.py、guide/check_example.py、ctest acide_guide_a / acide_guide_b）。

本檔由 guide/build_manual.py 從 guide/chapters/ 產生，請修改章節檔，不要直接改這個檔。

## 目錄

- [第 0 章 安裝與啟動](#第-0-章-安裝與啟動)
    - [0.1 Windows：解壓縮（複製）即可使用](#01-windows解壓縮複製即可使用)
    - [0.2 Rocky Linux 8：安裝 RPM](#02-rocky-linux-8安裝-rpm)
    - [0.3 第一次啟動](#03-第一次啟動)
    - [0.4 介面語言](#04-介面語言)
    - [0.5 設定存在哪裡](#05-設定存在哪裡)
- [第 1 章 畫面導覽](#第-1-章-畫面導覽)
    - [1.1 主視窗的配置](#11-主視窗的配置)
    - [1.2 選單](#12-選單)
    - [1.3 工具列](#13-工具列)
    - [1.4 面板](#14-面板)
    - [1.5 中央分頁區](#15-中央分頁區)
    - [1.6 狀態列](#16-狀態列)
    - [1.7 設定對話框（工具 > 設定…，Ctrl+,）](#17-設定對話框工具--設定ctrl)
    - [1.8 歡迎頁](#18-歡迎頁)
- [第 2 章 第一個專案（手敲代碼）](#第-2-章-第一個專案手敲代碼)
    - [2.1 我們要寫的程式](#21-我們要寫的程式)
    - [2.2 用新專案精靈建立專案](#22-用新專案精靈建立專案)
    - [2.3 專案檔 `.acproj`](#23-專案檔-acproj)
    - [2.4 手敲程式](#24-手敲程式)
    - [2.5 建置（F7）與輸出檔](#25-建置f7與輸出檔)
    - [2.6 讀懂錯誤與快速修正](#26-讀懂錯誤與快速修正)
    - [2.7 補完、說明、跳轉、重新命名](#27-補完說明跳轉重新命名)
    - [2.8 除錯](#28-除錯)
- [第 3 章　完整專案從無到有](#第-3-章完整專案從無到有)
    - [3.0　開始之前](#30開始之前)
    - [3.1　新增專案：精靈與它建立的資料夾](#31新增專案精靈與它建立的資料夾)
    - [3.2　硬體設計器：用 .achw 描述板子](#32硬體設計器用-achw-描述板子)
    - [3.3　寫 Peri 與 Main 程式（多個檔案、.include）](#33寫-peri-與-main-程式多個檔案include)
    - [3.4　建置與建置摘要](#34建置與建置摘要)
    - [3.5　模擬：虛擬 sensor 與自動檢查的情境腳本](#35模擬虛擬-sensor-與自動檢查的情境腳本)
    - [3.6　除錯：在 Main 和 Peri 各設一個中斷點](#36除錯在-main-和-peri-各設一個中斷點)
    - [3.7　虛擬 TMP102：確認程式讀得到它、改它的值](#37虛擬-tmp102確認程式讀得到它改它的值)
    - [3.8　EEPROM 燒錄檔與反組譯驗證](#38eeprom-燒錄檔與反組譯驗證)
    - [3.9　一鍵重新檢查整個範例](#39一鍵重新檢查整個範例)
    - [3.10　這一章用到的東西](#310這一章用到的東西)
- [第 4 章 積木拼接](#第-4-章-積木拼接)
    - [4.1 先弄懂三件事](#41-先弄懂三件事)
    - [4.2 開啟積木編輯器](#42-開啟積木編輯器)
    - [4.3 畫布上看到什麼](#43-畫布上看到什麼)
    - [4.4 工具箱：每一個抽屜](#44-工具箱每一個抽屜)
    - [4.5 拖曳、吸附與連接規則](#45-拖曳吸附與連接規則)
    - [4.6 改參數（欄位）](#46-改參數欄位)
    - [4.7 各類積木的意思與產生的文字](#47-各類積木的意思與產生的文字)
    - [4.8 文字 ⇄ 積木](#48-文字--積木)
    - [4.9 建置與錯誤徽章](#49-建置與錯誤徽章)
    - [4.10 執行時在積木上看得到什麼](#410-執行時在積木上看得到什麼)
    - [4.11 實作：從零拼一個「累加四次再判斷」的程式](#411-實作從零拼一個累加四次再判斷的程式)
    - [4.12 練習與疑難排解](#412-練習與疑難排解)
    - [4.13 快速鍵總表](#413-快速鍵總表)
- [第 5 章 虛擬 I2C Edge 裝置](#第-5-章-虛擬-i2c-edge-裝置)
    - [5.1 先弄懂三件事](#51-先弄懂三件事)
    - [5.2 建立虛擬裝置的三種方法](#52-建立虛擬裝置的三種方法)
    - [5.3 方法 A：在 IDE 的硬體設計器裡從零建立](#53-方法-a在-ide-的硬體設計器裡從零建立)
    - [5.4 方法 B：手寫 `.achw`，用命令列產生、跑、驗證](#54-方法-b手寫-achw用命令列產生跑驗證)
    - [5.5 完整檔案格式](#55-完整檔案格式)
    - [5.6 能不能自己做一種新的裝置模型？](#56-能不能自己做一種新的裝置模型)
    - [5.7 讓數值動起來](#57-讓數值動起來)
    - [5.8 錯誤、NACK 與延遲注入](#58-錯誤nack-與延遲注入)
    - [5.9 看 bus 上發生了什麼](#59-看-bus-上發生了什麼)
    - [5.10 現成的範例](#510-現成的範例)
    - [5.11 疑難排解](#511-疑難排解)
    - [5.12 本章小結](#512-本章小結)
- [第 6 章 真實 I2C Edge 裝置](#第-6-章-真實-i2c-edge-裝置)
    - [6.1 支援什麼、不支援什麼](#61-支援什麼不支援什麼)
    - [6.2 接線、驅動與安全 【未實機驗證】](#62-接線驅動與安全-未實機驗證)
    - [6.3 設定：`[connection]` 與 `[datasource]`](#63-設定connection-與-datasource)
    - [6.4 在硬體設計器裡設定 【未實機驗證】](#64-在硬體設計器裡設定-未實機驗證)
    - [6.5 插上轉接器時自動加入裝置 【未實機驗證】](#65-插上轉接器時自動加入裝置-未實機驗證)
    - [6.6 實機驗證與診斷 【未實機驗證】](#66-實機驗證與診斷-未實機驗證)
    - [6.7 即時轉送的流程 【未實機驗證】](#67-即時轉送的流程-未實機驗證)
    - [6.8 錄製與重播（已用 asmsim 實際驗證）](#68-錄製與重播已用-asmsim-實際驗證)
    - [6.9 疑難排解](#69-疑難排解)
- [第 7 章 模擬器分頁與 ISA Top](#第-7-章-模擬器分頁與-isa-top)
    - [7.1 先弄懂三件事](#71-先弄懂三件事)
    - [7.2 打開模擬器分頁](#72-打開模擬器分頁)
    - [7.3 分頁的版面](#73-分頁的版面)
    - [7.4 ISA Top 架構圖：每個方塊](#74-isa-top-架構圖每個方塊)
    - [7.5 「所有參數」視窗（模擬器參數）](#75-所有參數視窗模擬器參數)
    - [7.6 快速參數與速度](#76-快速參數與速度)
    - [7.7 `.simparams` 檔與全部參數](#77-simparams-檔與全部參數)
    - [7.8 編輯版面（拖曳方塊、繞線）](#78-編輯版面拖曳方塊繞線)
    - [7.9 除錯時的 ISA Top（一步一步）](#79-除錯時的-isa-top一步一步)
    - [7.10 執行狀態（時間軸）](#710-執行狀態時間軸)
    - [7.11 執行時序：週期怎麼算](#711-執行時序週期怎麼算)
    - [7.12 倒轉（回到過去的某個週期）](#712-倒轉回到過去的某個週期)
    - [7.13 軌跡環形緩衝與連線](#713-軌跡環形緩衝與連線)
    - [7.14 裝置狀態（卡片）](#714-裝置狀態卡片)
    - [7.15 用命令列證明：參數一改，週期就變](#715-用命令列證明參數一改週期就變)
    - [7.16 本章小結](#716-本章小結)
- [第 8 章 進階功能](#第-8-章-進階功能)
    - [8.1 自動除錯](#81-自動除錯)
    - [8.2 建置摘要、WCET 與 map 檔](#82-建置摘要wcet-與-map-檔)
    - [8.3 呼叫模型（CALL／RET）](#83-呼叫模型callret)
    - [8.4 EEPROM 燒錄檔與反組譯](#84-eeprom-燒錄檔與反組譯)
    - [8.5 從規格 v24 升級](#85-從規格-v24-升級)
    - [8.6 設定對話框：每一個設定](#86-設定對話框每一個設定)
    - [8.7 當機復原（草稿）](#87-當機復原草稿)
- [第 9 章 範例導覽](#第-9-章-範例導覽)
    - [9.1 共同的開法與注意事項](#91-共同的開法與注意事項)
    - [9.2 範例總表](#92-範例總表)
    - [9.3 各範例詳細說明](#93-各範例詳細說明)
    - [9.4 一次驗證全部範例：check_samples.py](#94-一次驗證全部範例check_samplespy)
- [第 10 章 命令列工具](#第-10-章-命令列工具)
    - [10.0 本手冊的指令慣例（所有章節通用）](#100-本手冊的指令慣例所有章節通用)
    - [10.1 asmc（組譯器）](#101-asmc組譯器)
    - [10.2 asmsim（模擬器）](#102-asmsim模擬器)
    - [10.3 asmdis（反組譯器）](#103-asmdis反組譯器)
    - [10.4 asmhw（硬體描述）](#104-asmhw硬體描述)
    - [10.5 asmblk（積木檔）](#105-asmblk積木檔)
    - [10.6 acide_hwcheck（USB-I2C 轉接器驗證工具）](#106-acide_hwcheckusb-i2c-轉接器驗證工具)
    - [10.7 本章指令的實測環境](#107-本章指令的實測環境)
    - [10.8 本章重點](#108-本章重點)
- [第 11 章 常見錯誤與疑難排解](#第-11-章-常見錯誤與疑難排解)
    - [11.1 怎麼查一個診斷碼](#111-怎麼查一個診斷碼)
    - [11.2 全部 51 個診斷碼](#112-全部-51-個診斷碼)
    - [11.3 常見組譯錯誤（實例）](#113-常見組譯錯誤實例)
    - [11.4 模擬器的 fault 與燒錄檔的問題](#114-模擬器的-fault-與燒錄檔的問題)
    - [11.5 命令列的常見錯誤](#115-命令列的常見錯誤)
    - [11.6 IDE 的常見問題](#116-ide-的常見問題)
- [附錄](#附錄)
    - [A. 快捷鍵](#a-快捷鍵)
    - [B. 檔案類型](#b-檔案類型)
    - [C. 名詞解釋](#c-名詞解釋)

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

![第一次啟動的歡迎頁](guide/figures/first_start_welcome.png)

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

# 第 1 章 畫面導覽

本章逐一介紹主視窗的每個部分：選單、工具列、面板（dock）、中央分頁區、狀態列、歡迎頁、說明選單與設定對話框。這裡只說「在哪裡、是什麼」；實際操作在第 2 章以後一步一步做。

畫面上的文字以繁體中文介面為準，括號內是英文介面的原文。快捷鍵以 Windows 為準（Linux 上標準快捷鍵可能依桌面環境不同，見附錄）。

![主視窗全貌（已開啟範例 18_tmp102_temperature 的副本）](guide/figures/tour_main_window.png)

## 1.1 主視窗的配置

主視窗由上到下、由左到右分成：

| 區域 | 內容 |
|---|---|
| 選單列 | 檔案、編輯、建置、除錯、工具、檢視、說明 |
| 工具列 | 「積木」工具列、「除錯」工具列；除錯時另外出現「游標」列（Main／Peri 兩個游標） |
| 左側面板 | 專案、大綱 |
| 中央分頁區 | 開啟的檔案、歡迎頁、模擬器頁、積木程式、硬體設計器；分頁可拖曳換位置，每個分頁右邊有關閉鈕 |
| 尋找列 | 分頁區下方，按 Ctrl+F 時出現 |
| 右側面板 | 組譯清單；除錯面板（狀態、記憶體、訊號、CSR、監看）疊在同一區，以分頁切換 |
| 下方面板 | 問題、輸出、建置摘要、參照、Decoder 解碼、程式 SRAM、呼叫堆疊、中斷點、事件、自動除錯，疊成分頁 |
| 狀態列 | 暫時訊息（左）與固定的欄位（右；開著編輯器時五個，否則四個，見 1.6） |

面板可以拖曳到別處、浮動成獨立視窗或關閉。關閉的面板從「檢視」選單再打開。視窗大小與面板配置在結束時記住，下次啟動還原。

## 1.2 選單

### 1.2.1 檔案（File）

| 項目 | 快捷鍵 | 做什麼 |
|---|---|---|
| 新增專案(N)…（New Project...） | Ctrl+Shift+N | 開啟新專案精靈（第 2 章） |
| 開啟專案(P)…（Open Project...） | Ctrl+Shift+O | 選一個 `.acproj` 開啟；檔案對話框的篩選是「AssemblyCore 專案 (*.acproj)」 |
| 最近的專案（Recent Projects） | — | 子選單，列出最近開啟的專案 |
| 關閉專案(P)（Close Project） | Ctrl+Shift+W | 關閉目前專案（有未存檔的修改會先問）；沒有專案時是灰色 |
| 積木程式(B)（Block Program）▸ 將目前檔案以積木顯示(B)（Show Current File as Blocks） | Ctrl+Alt+B | 把目前的組合語言檔轉成積木程式（同名 `.acblk`）並開啟 |
| 積木程式 ▸ 轉成文字（解除積木管理）(T)（Convert to Text (Detach)） | — | 只在目前分頁是積木程式時可用 |
| 積木程式 ▸ 開啟積木程式(O)...（Open Block Program...） | — | 開啟 `.acblk` |
| 積木程式 ▸ 新增空白積木程式(N)...（New Empty Block Program...） | — | 建立新的 `.acblk` |
| 硬體(H)（Hardware）▸ 新增硬體描述(N)...（New Hardware Description...） | — | 建立 `.achw`；沒有開專案時會提示「請先開啟或建立專案。」 |
| 硬體 ▸ 開啟硬體設計器(O)（Open Hardware Designer） | — | 專案有指定硬體描述時才可用 |
| 硬體 ▸ 接手既有的定義(A)...（Adopt Existing Definitions...） | — | 把既有的 `.inc`（與環境檔）轉成硬體描述 |
| 開啟檔案(O)…（Open File...） | Ctrl+O | 開啟 `.asm`／`.inc`／`.s`／`.acblk` 或任何檔案 |
| 新增檔案(F)…（New File...） | Ctrl+N | 建立新的組合語言檔；副檔名是 `.asm` 時自動加入專案的原始碼清單 |
| 儲存(S)（Save） | Ctrl+S | 儲存目前分頁 |
| 全部儲存(A)（Save All） | Ctrl+Shift+S | 儲存所有修改過的檔案 |
| 關閉分頁(C)（Close Tab） | Ctrl+W | 關閉目前分頁 |
| 結束(X)（Exit） | Ctrl+Q | 結束 IDE |

### 1.2.2 編輯（Edit）

| 項目 | 快捷鍵 | 做什麼 |
|---|---|---|
| 復原(U)（Undo） | Ctrl+Z | 文字或積木都有各自的復原記錄 |
| 重做(R)（Redo） | Ctrl+Y | |
| 剪下(T)／複製(C)／貼上(P) | Ctrl+X／Ctrl+C／Ctrl+V | 文字或積木 |
| 尋找／取代(F)（Find / Replace） | Ctrl+F | 開啟分頁區下方的尋找列；在模擬器頁時改為搜尋參數 |
| 找下一個(N)（Find Next） | F3 | |
| 在專案中尋找(J)…（Find in Project...） | Ctrl+Shift+F | 結果列在「參照」面板 |
| 跳到行(G)…（Go to Line...） | Ctrl+G | |
| 切換註解(C)（Toggle Comment） | Ctrl+/ | 文字：加上／移除 `;`；積木：停用／啟用 |
| 複製此行(D)（Duplicate Line） | Ctrl+D | |
| 上移此行(U)／下移此行(N)（Move Line Up / Down） | Alt+Up／Alt+Down | |
| 跳到定義(D)（Go to Definition） | F12 | 也可按住 Ctrl 點符號 |
| 尋找所有參照(R)（Find All References） | Shift+F12 | 結果列在「參照」面板 |
| 重新命名符號(R)…（Rename Symbol...） | F2 | 在所有檔案中一起改名 |

尋找列的元件：「尋找」「取代」兩個輸入框、勾選框 `Aa`（區分大小寫）與 `.*`（規則運算式）、按鈕「下一個」「上一個」「取代」「全部」。

### 1.2.3 建置（Build）

| 項目 | 快捷鍵 | 做什麼 |
|---|---|---|
| 建置(B)（Build） | F7 | 先全部儲存，再建置並把輸出檔寫到專案的輸出資料夾（第 2 章） |
| 產生 EEPROM 燒錄檔…（Build the EEPROM Image...） | — | 開啟 EEPROM 視窗的「產生燒錄檔」頁（第 8 章） |
| 驗證 EEPROM 燒錄檔…（Verify an EEPROM Image...） | — | 同一視窗的「驗證燒錄檔」頁 |
| 反組譯 EEPROM 燒錄檔…（Disassemble an EEPROM Image...） | — | 同一視窗的「反組譯燒錄檔」頁 |
| 呼叫模型（Call model）▸ `inline`／`softret` | — | 單選；寫入專案檔（第 8 章） |
| 資料流檢查（Data-flow check）▸ `off`／`warn`／`error` | — | 單選；選 `off` 時會先跳出警告確認 |

> 不必每次按 F7：編輯時 IDE 會在你停止打字 300 毫秒後自動在背景建置，錯誤立刻顯示。背景建置**不寫檔**，按 F7 才寫出輸出檔。

### 1.2.4 除錯（Debug）

| 項目 | 快捷鍵 | 做什麼 |
|---|---|---|
| 開始除錯（Start Debugging）／繼續（Continue） | F5 | 未除錯時：建置後開始並執行；已暫停時：繼續執行 |
| 暫停（Pause） | F6 | 執行中才可用 |
| 停止（Stop） | Shift+F5 | 結束除錯工作階段 |
| 重新開始（Restart） | Ctrl+Shift+F5 | 從週期 0 重新開始 |
| 單步進入（Step Into） | F11 | 未除錯時：開始除錯並停在第一道指令 |
| 單步跳過（Step Over） | F10 | CALL 會一次執行到返回 |
| 單步跳出（Step Out） | Shift+F11 | |
| 單步 Main（Step Main） | Ctrl+F11 | 讓 Main 執行一道指令 |
| 單步 Peri（Step Peri） | Ctrl+Shift+F11 | 讓 Peri 執行一道指令 |
| 執行到游標處（Run to Cursor） | Ctrl+F10 | |
| 切換中斷點（Toggle Breakpoint） | F9 | 在游標所在行加上或移除中斷點 |
| 移除所有中斷點（Remove All Breakpoints） | — | |
| 模擬器（Simulator） | Ctrl+Shift+M | 開啟「模擬器」頁（架構圖、參數、時間軸） |
| 預設取指方式（Default Fetch Model）▸ 兩個選項 | — | 「每道指令都從 I2C EEPROM 讀出（依硬體的口述說明）」或「開機時把程式載入 SRAM（依規格 v31）」；最下面一行灰字顯示目前使用的方式 |
| 快速參數...（Quick Parameters...） | Ctrl+Shift+P | 在工具列旁跳出常用參數 |
| 自動除錯（Auto Debug） | Ctrl+Shift+D | 開啟「自動除錯」面板並立刻執行「找出並修復」（第 8 章） |
| 從 EEPROM 映像除錯…（Debug from an EEPROM Image...） | — | 選一份燒錄檔，Decoder 改從它取指令 |
| 使用建置產生的 EEPROM 除錯（Debug from the Build's EEPROM） | — | 換回本次建置產生的燒錄檔 |
| 加快（Faster）／減慢（Slower） | Ctrl+Alt+Up／Ctrl+Alt+Down | 調整模擬速度 |
| 執行 N 個週期…（Run for N Cycles...） | — | 需要先開始除錯並暫停 |
| 執行到運算式成立…（Run Until Expression...） | — | 例如 `csr[0x120] == 5` |
| 單步焦點（Step focus）▸ Main 定序器／Peri 定序器 | — | F10／F11 作用在哪個 sequencer |
| 編輯環境檔…（Edit Environment File...） | — | |

### 1.2.5 工具（Tools）

| 項目 | 快捷鍵 | 做什麼 |
|---|---|---|
| 從規格 v24 升級...（Upgrade from Spec v24...） | — | 把 v24 寫法的程式轉成 v31，寫到專案的副本（第 8 章） |
| 設定(S)...（Settings...） | Ctrl+, | 開啟設定對話框（1.7 與第 8 章） |

### 1.2.6 檢視（View）

列出每一個面板，可勾選＝顯示中。順序：專案、大綱、問題、輸出、建置摘要、參照、組譯清單、狀態、記憶體、訊號、CSR、監看、Decoder 解碼、程式 SRAM、呼叫堆疊、中斷點、事件、自動除錯。最下面是 **語言(L)**（Language）子選單：自動（系統語言）、English、繁體中文（第 0 章）。

### 1.2.7 說明（Help）

| 項目 | 快捷鍵 | 做什麼 |
|---|---|---|
| 歡迎頁(W)（Welcome Page） | — | 在分頁區最前面開啟歡迎頁（已開著就切過去） |
| 指令速查(I)（Instruction Quick Reference） | F1 | 開一個獨立視窗，列出所有指令、指示字、區域、條件，可用名稱或說明中的字篩選 |
| 快捷鍵(K)（Keyboard Shortcuts） | — | 開一個獨立視窗，三欄「選單／命令／快捷鍵」，列出所有有快捷鍵的命令 |
| 快速上手(Q)（Quick Start） | — | 開 `docs/QUICK_START.md`：從安裝到除錯的最短路徑 |
| 常見錯誤與修法（Common Errors and Fixes） | — | 開 `docs/COMMON_ERRORS.md`：「看到什麼 → 原因 → 怎麼修」 |
| 規格 v24 與 v31 的差異 | — | 用系統預設程式開 `docs/SPEC_V24_VS_V31.md` |
| 從規格 v24 升級 | — | 開 `docs/UPGRADE_FROM_V24.md`：給有 v24 程式的使用者的升級步驟 |
| v24 升級規則（U01～U06） | — | 開 `docs/V24_UPGRADE.md`：升級工具的完整規則 |
| 文件資料夾 | — | 用檔案總管開 `docs` 資料夾 |
| 轉接器診斷(D)...（Adapter Diagnostics...） | — | 這台電腦看到的 USB-I2C 轉接器報告，可複製或存檔（第 6 章 6.6） |
| 關於(A)（About） | — | 顯示「AssemblyCoreIDE」與一句說明 |

## 1.3 工具列

- **積木**（Blocks）工具列：只有一個按鈕「將目前檔案以積木顯示」。
- **除錯**（Debug）工具列：開始除錯／繼續、暫停、停止、重新開始｜單步進入、單步跳過、單步跳出、執行到游標處｜切換中斷點｜模擬器、快速參數、自動除錯｜**速度：**（Speed:）下拉框。
  - 速度下拉框的選項：全速、每秒 100000 週期、每秒 10000 週期、每秒 1000 週期、每秒 100 週期、每秒 10 週期、每秒 1 週期；也可以直接輸入數字（0 或 `full` = 全速）。預設是每秒 1000 週期（模擬器參數 `sim.speed`）。
- **游標**（Cursors）列：只在除錯時出現，位於除錯工具列下方。左邊是黃色的 `MAIN`、右邊是青色的 `PERI`，每個顯示「檔名:行號 指令」，以及「單步」「跨過」兩個按鈕。目前單步作用的那一個標 `▶ STEP`。

## 1.4 面板

### 1.4.1 左側

| 面板 | 內容 |
|---|---|
| **專案**（Project） | 專案的檔案樹，分組：原始碼、積木、情境、硬體、模擬器參數、Profile、環境。原始碼依清單順序組譯（可拖曳或右鍵「上移／下移」排序）。右鍵選單：開啟、新增原始碼檔案...、加入現有的原始碼檔案...、新增積木程式...、新增情境...、設定硬體描述...、設定模擬器參數...、設定 Profile...、設定環境...、重新命名...、從專案移除、複製路徑、開啟所在資料夾、開啟專案資料夾 等（依點的項目而不同） |
| **大綱**（Outline） | 依類別列出符號：程序、標籤、常數、CSR、服務、資料、裝置、WCET 查詢；兩欄「符號」「詳細」。雙擊跳到定義 |

### 1.4.2 下方

| 面板 | 內容 |
|---|---|
| **問題**（Problems） | 建置的錯誤與警告。上方勾選框「錯誤」「警告」與篩選框「篩選（代碼、文字、檔案）」；表格五欄「類別、代碼、訊息、檔案、行」；最下面一行統計「N 個錯誤、M 個警告」。雙擊一列跳到該行 |
| **輸出**（Output） | 文字記錄：開啟／關閉專案、F7 建置寫了哪些檔、自動修正改了哪一行、除錯開始等 |
| **建置摘要**（Build Summary） | 程式大小、描述子表用量、WCET、呼叫模型（第 8 章） |
| **參照**（References） | 「尋找所有參照」「在專案中尋找」的結果；尚無結果時標題顯示「沒有結果」 |
| **Decoder 解碼**（Decoder） | 除錯時，Decoder 從 EEPROM 解出的每道指令與原始碼對照（第 8 章） |
| **程式 SRAM**（Program SRAM） | 共用程式 SRAM 的 32-bit word 內容 |
| **呼叫堆疊**（Call Stack） | 除錯時的呼叫鏈 |
| **中斷點**（Breakpoints） | 表格「啟用、行、條件、命中次數」，按鈕「移除」「全部移除」；下方「資料監看（值改變時停止）：」輸入框與「新增」按鈕 |
| **事件**（Events） | 除錯時發生的事件記錄 |
| **自動除錯**（Auto Debug） | 「找出並修復」「只看不改」按鈕與結果清單（第 8 章） |

第一次啟動時顯示的下方面板是：問題、輸出、建置摘要（疊成分頁，最前面是問題）。其餘預設隱藏，從「檢視」打開；開始除錯時會自動顯示「呼叫堆疊」「中斷點」「監看」「狀態」。

### 1.4.3 右側

| 面板 | 內容 |
|---|---|
| **組譯清單**（Listing） | 最新一次建置的每道指令：欄位「（標記）、域、PC、位元組、週期、次數、指令、行」。除錯時 M／P 標出 Main／Peri 目前的位置，「次數」是本次除錯每道指令執行過幾次 |
| **狀態**（State） | 樹狀：時間（週期）、Main／Peri（PC、狀態、指令數）、ALU（ALU_OPA、ALU_OPB、ALU_OUT、ALU_STATUS）、結果槽 |
| **記憶體**（Memory） | 上方下拉選區域（`scratch`、`csrbuf`、`slot`、`meta`、`rx`、`const`、`opa`、`opb`、`out`、`status`），表格「位移、+0～+7、ASCII」。剛改變的位元組以紅底標出；`scratch`、`csrbuf`、`rx`、`slot` 可以直接編輯 |
| **訊號**（Signals） | 模擬器內部訊號，表格「訊號、值」，上方篩選框 |
| **CSR** | 程式以 `.csr` 命名的 CSR，表格「CSR、位址、值」；編輯「值」即寫入該 CSR |
| **監看**（Watch） | 表格「運算式、值、十六進位」；例如 `scratch[0..1]`、`csr[0x120]` |

## 1.5 中央分頁區

可能出現的分頁：

| 分頁 | 怎麼出現 |
|---|---|
| 歡迎 | 啟動時沒有專案；或「說明 > 歡迎頁」 |
| 組合語言檔（`.asm`、`.inc`） | 開啟專案時自動開第一個原始碼；或在專案樹雙擊 |
| 積木程式（`.acblk`） | 「將目前檔案以積木顯示」或開啟 `.acblk` |
| 硬體設計器（`.achw`） | 「開啟硬體設計器」或開啟 `.achw` |
| 模擬器 | 「除錯 > 模擬器」（Ctrl+Shift+M）或點狀態列的參數欄位；開啟 `.simparams` 檔也會切到這裡 |

修改過、尚未儲存的分頁，標題後面有 ` *`；視窗標題也會加上 ` *`（例如 `first_sum - AssemblyCoreIDE *`）。

### 1.5.1 組合語言編輯器

- 左側行號欄：點一下切換該行的中斷點（紅點）。那一行沒有程式碼時，中斷點移到下一個有程式碼的行，狀態列說明移到第幾行。
- 錯誤以紅色波浪線、警告以黃色波浪線標出；滑鼠停在上面顯示訊息。
- 滑鼠停在指令、區域、符號上，會顯示說明（見第 2 章）。
- 右鍵選單：在波浪線上時最上方有「修正 …」項目（第 2 章、第 8 章），最下方固定有「跳到定義 F12」「尋找所有參照 Shift+F12」「重新命名符號 F2」。
- 輸入時自動出現補完清單；Ctrl+Space 手動叫出。
- Tab 縮排 4 格（有選取時整段縮排），Shift+Tab 取消縮排；在 `標籤:` 那一行按 Enter，下一行自動縮排 4 格。
- 除錯時，目前執行的行旁邊顯示 `◀ MAIN` 或 `◀ PERI` 標籤；單步作用的那個加上 `· STEP`。

## 1.6 狀態列

右側的固定欄位（由左到右）。前四個一直都在；第五個「游標位置」要等開啟一個文字編輯器（例如 `.asm` 檔）、游標移動過之後才有內容，所以第 0 章剛啟動、只有歡迎頁時只看得到四個：

| 欄位 | 例子 | 意思／點了會怎樣 |
|---|---|---|
| 就緒等級 | `就緒等級：L0` | 建置輸出可信任的程度（L0 結構、L1 二進位核准、L2 時序核准）。點一下開啟說明視窗，列出還缺什麼 |
| 參數 | `參數：初始值`、`參數：1 項已更改 *` | 模擬器用的硬體參數；點一下開啟模擬器頁 |
| 除錯 | `除錯：未啟動`、`除錯：建置中…`、`除錯：執行中（全速）`、`除錯：已暫停於週期 N` | 除錯工作階段的狀態 |
| 建置 | `尚未建置`、`建置中…`、`成功 - 12 毫秒`、`成功，1 個警告 - 12 毫秒`、`1 個錯誤、0 個警告` | 最近一次（背景或 F7）建置的結果 |
| 游標位置 | `行 12，欄 5` | 目前編輯器的游標；沒有開啟編輯器時是空白 |

左側則短暫顯示訊息（數秒後消失），例如「模擬器速度：全速」「該行沒有程式碼：中斷點已移到第 N 行」。

## 1.7 設定對話框（工具 > 設定…，Ctrl+,）

![設定對話框](guide/figures/settings_dialog_general.png)

1. 點選單 **工具 > 設定(S)...**（或按 Ctrl+,）。
   → 開啟標題為「設定」的對話框（約 760×560）。左邊是頁面清單：**一般**、**編輯器與積木**、**模擬與除錯**、**目前專案**；右邊是所選頁面的設定。
2. 每個設定的顯示方式：
   - 開／關的設定是一個勾選框；數字是一個數字框（後面有單位，例如 `ms`、`s`、`%`、`週期`）；選項是一個下拉框。
   - 下面灰字是說明，再下面灰字「預設值：…」。
   - 「色彩主題」另外有灰字「之後新開的分頁才會套用。」
   - 選了有風險的值（例如把「復原草稿的儲存間隔」設成 0）時，下面出現紅字警告。
3. 每一頁右下角有「還原預設值」按鈕：把該頁的設定都恢復成預設（從 `settings.ini` 移除那些 key）。
4. 對話框下方是「確定」「取消」「套用」。按「套用」或「確定」時：
   - 每個值先檢查是否合法（數字框本身已限制在範圍內）；不合法時，對話框下方顯示紅字「設定名稱：原因」，並切到那一頁，什麼都不寫入。
   - 剛改成有風險的值，會跳出「確認設定」對話框，按「否」則全部不寫入，並顯示紅字「沒有套用任何設定：「…」未確認。」
   - 改了語言時，對話框關閉後主視窗重建。
5. 「目前專案」頁只有開著專案時才有內容；沒有專案時顯示「開啟專案後才能修改專案選項。」

每個設定的意義、預設值與範圍見第 8 章 8.6。

## 1.8 歡迎頁

歡迎頁的各區塊已在第 0 章 0.3 介紹。補充：

- 「最近的專案」清單中按兩下一個專案即開啟。
- 「範例專案」清單中按兩下一個範例：開啟新專案精靈，並預先選好該範例（第 2 章）。範例**不會被直接開啟或修改**，而是複製一份成為新專案。
- 關閉專案（Ctrl+Shift+W）後，如果「啟動時顯示歡迎頁」是開的，歡迎頁會再出現。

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

![新專案精靈第 1 頁：選了「最小程式」，下方是它的說明](guide/figures/ch2_wizard_start_from.png)

![新專案精靈第 3 頁（摘要）：位置是 D:/acwork 時](guide/figures/ch2_wizard_summary.png)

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

![停在中斷點的除錯畫面](guide/figures/debug_breakpoint_first_sum.png)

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

# 第 3 章　完整專案從無到有

本章從一個空的資料夾開始，做出一個**真的能跑**的專案：Peri 定期經 I2C 讀一顆 TMP102 溫度 sensor，把原始讀值經結果槽交給 Main；Main 換算成 0.0625 °C 一格的整數寫進 CSR，再和門檻 30 °C 比較，決定「過熱警報」CSR 是 1 還是 0。

每一步都寫兩種做法：**IDE**（點哪裡、輸入什麼、會看到什麼、為什麼）和**命令列**（同一件事的指令與它真正的輸出）。本章所有指令都實際執行過，輸出原樣貼上；本章完整列出每一個專案檔（程式碼區塊上方的「**檔案 `名稱`**」標出它是哪個檔案；檔名不屬於檔案內容，不要貼進去），所以只看手冊就能做完。完成的專案也放在 `guide/example/temp_alarm/`，內容和本章列出的逐字相同（`guide/check_example.py` 會檢查，見 3.9 節）。`guide/` 資料夾隨安裝提供：Windows 在發佈資料夾的 `guide\`（例如 `D:\Tools\AssemblyCore\guide\`），Rocky Linux 的 RPM 在 `/usr/lib64/assemblycore-ide/guide/`（唯讀；要修改請先複製出來）。

| 角色 | 做什麼 | 用到的硬體 |
|---|---|---|
| Peri | 清除上一輪的 latch → `EXEC_XFER` 從 TMP102 讀 2 byte → 沒有 NACK 才 `EXEC_PUB` → 設 done → 用 Peri Timer 休息約 4.85 ms → 重來 | DeviceMap 第 0 項（I2C 0x48）、`PERI_CTRL`、Peri Timer |
| Main | 等結果槽 → 用 ALU 確認 service id → 取出 2 byte、交換高低位元組、`SHR 4 signed` → 寫 `TEMP_Q4_L/H` → 和 480（30 °C）比較 → 寫 `TEMP_ALARM` | 結果槽、ALU、Const Pool、CSR |
| 模擬的 TMP102 | 虛擬 I2C 模組：25 °C，第 20,000,000 週期起 35 °C，第 40,000,000 週期起 22 °C | `board.achw` 的 `gen temp = table …` |

做完後的資料夾（`out/` 是建置產生的，`.acide/` 是 IDE 自己用的）：

```text
temp_alarm/
├── temp_alarm.acproj      專案檔
├── board.achw             硬體描述（唯一的事實來源）
├── board.gen.inc          ← 由 board.achw 產生：組譯器的定義
├── board.gen.env.cfg      ← 由 board.achw 產生：模擬器的環境
├── app.inc                程式自己的設定（警報門檻），main.asm 用 .include 引入
├── peri.asm               Peri 程式
├── main.asm               Main 程式
├── temp_alarm.scn         情境腳本：自動檢查整條鏈
├── breakpoints.scn        情境腳本：3.6 節的除錯過程
├── .acide/drafts/         IDE 的當機復原資料夾（精靈建立）
└── out/                   建置輸出（F7 之後才有）
```

**本章步驟一覽**（每一步完成時的檢查點寫在括號裡）：

1. 3.1 用精靈建立專案（F7 建置成功）。
2. 3.2 用硬體設計器建立 `board.achw`（「問題」分頁：沒有問題）。
3. 3.3 寫 `peri.asm`、`app.inc`、`main.asm`（0 個錯誤、0 個警告）。
4. 3.4 F7 建置，讀建置摘要（WCET `convert` 52905 週期）。
5. 3.5 情境腳本 `temp_alarm.scn`（`scenario: PASS (14 checks, 0 failures)`）。
6. 3.6 在 Main 和 Peri 各設中斷點、單步（週期 67477、178110、263214）。
7. 3.7 看虛擬 TMP102 的卡片，把溫度改成 31 °C 再改回來（警報 1 → 0）。
8. 3.8 產生、反組譯、驗證 EEPROM 燒錄檔（134 byte，0 differ）。
9. 3.9 （可選）用 `check_example.py` 一次重新檢查全部。

## 3.0　開始之前

**起始狀態**：本章假設 IDE 是第一次執行（沒有設定、沒有「最近的專案」）。如果你的 IDE 用過，結果只有一處不同：3.1 節第 2 頁的「位置：」會預先填入最近一個專案的上一層資料夾，照本章改掉即可。

1. 啟動 AssemblyCoreIDE。第一次啟動會開「歡迎」頁籤（設定 `welcome.show` 預設開啟）。
2. 介面語言：本章用繁體中文的標籤，英文寫在括號裡。語言預設「自動（系統語言）」(Automatic (system language))；系統不是繁體中文時，選 **檢視(&V) → 語言(&L) → 繁體中文**（View → Language → 繁體中文）。切換後整個視窗以新語言重建。
3. 命令列：本章的指令都在專案資料夾裡執行，並假設 `asmc`、`asmsim`、`asmdis`、`asmhw` 在 `PATH` 上（第 10 章 10.0）。Rocky Linux 的 RPM 已經把它們放在 `/usr/bin`，不必設定；Windows 在「命令提示字元」先執行一次下面這行（`D:\Tools\AssemblyCore` 換成你的發佈資料夾），這個視窗之後就能直接打 `asmc`：

<!-- check: skip reason="setup only: the checker runs the tools of --bin-dir" -->
```bat
set PATH=D:\Tools\AssemblyCore;%PATH%
```

   本章的指令照 Linux 的寫法列出（`$ ` 是提示符號，不用輸入）。工具本身的參數在 Windows 完全一樣；少數用到的系統指令（`grep`、`cp`）在出現的地方會說明 Windows 的寫法。`asmc -o out/…` 的輸出資料夾不存在時，`asmc` 會自己建立。

> **重做本章時的資料夾**：成品已經在 `guide/example/temp_alarm/`（位置見本章開頭）。新增專案精靈不接受「已存在且不是空的」資料夾，所以請在**另一個空的位置**照做（本章用 `D:/work`），做完和 `guide/example/temp_alarm/` 比較，內容應該相同。

## 3.1　新增專案：精靈與它建立的資料夾

### IDE

1. **檔案(&F) → 新增專案(&N)…**（File → New Project…，`Ctrl+Shift+N`；歡迎頁的「新增專案...」是同一個精靈）。出現「新增專案」(New Project) 視窗，第 1 頁標題「起點」(Start from)，副標題「選擇一個範本，或複製一個範例專案。」。
2. 清單有兩組：**範本**(Templates)——「最小程式」「Peri 讀取、Main 使用」「硬體事件與 handler」；**範例專案**(Sample projects)——`sample/` 裡的 27 個專案（每個 `.acproj` 一項；`07_errors` 有 4 個）（IDE 旁邊找不到 `sample` 資料夾時，這組只有一行「在 IDE 旁邊找不到範例專案。」）。一開始選的是第一項「最小程式」。
3. 點 **Peri 讀取、Main 使用**（Peri reads, Main uses）。清單下方的說明變成「Peri 讀感測器並發佈數值；Main 取用後處理。」。選它是因為它已經是「Peri 讀、Main 用」的骨架，最接近我們要做的東西。按 **下一個(N) ＞**（Next >）。

![新增專案精靈第 1 頁，選了「Peri 讀取、Main 使用」](guide/figures/wizard_start_from.png)

4. 第 2 頁「名稱與位置」(Name and location)。「專案名稱：」已經自動填了範本的代號 `peri_main`；「位置：」是空的，下面一行提示「請選擇專案要放的資料夾」。
   - 「專案名稱：」改成 `temp_alarm`（只能用英文字母、數字、`_`、`-`、`.`，不能以 `.` 開頭）。
   - 「位置：」輸入 `D:/work`（或按「瀏覽...」選一個資料夾）。
   - 下方立刻顯示「專案資料夾會是：D:/work/temp_alarm」。按 **下一個(N) ＞**。
   - 如果 `D:/work/temp_alarm` 已存在且不是空的，這頁會用紅字顯示 `The folder 'D:/work/temp_alarm' exists and is not empty.`，不會往下走。

![精靈第 2 頁：名稱 temp_alarm、位置 D:/work](guide/figures/wizard_name_location.png)

5. 第 3 頁「摘要」(Summary)，副標題「按「建立」才會寫入這些檔案，在那之前什麼都不會寫。」。上方寫出資料夾、專案檔與「檔案（2 個）：」，下方列出兩個檔案：`D:/work/temp_alarm/temp_alarm.acproj` 和 `D:/work/temp_alarm/main.asm`。按 **建立**（Create）。
6. 精靈建立資料夾、寫入這兩個檔案，另外建立空的 `.acide/drafts/`（IDE 的當機復原用），然後**自動開啟專案**：
   - 「輸出」(Output) 面板出現 `已開啟專案 D:/work/temp_alarm/temp_alarm.acproj`。
   - 歡迎頁關閉，編輯區開啟 `main.asm`。
   - 「專案」(Project) 面板顯示 `temp_alarm` → `原始碼`(Sources) → `main.asm`。

精靈寫出的專案檔（純文字，一行一個 `鍵 = 值`，`#` 開頭是註解）：

```ini
# AssemblyCoreIDE project
name = temp_alarm
source = main.asm
call_model = inline
dataflow = warn
output_dir = out
```

| 鍵 | 意思 |
|---|---|
| `name` | 專案名稱，也是輸出檔名的前綴（`out/temp_alarm.*`） |
| `source` | 原始碼，**依列出的順序**組譯；前面檔案的定義後面的檔案看得到 |
| `call_model` | `CALL`／`RET` 的展開方式（本章沒有程序，不影響） |
| `dataflow` | 資料流檢查：`warn` = 有問題時給 W5xx 警告 |
| `output_dir` | 建置輸出的資料夾 |

精靈寫出的 `main.asm`（範本 `peri_main`，第一行帶入專案名稱）：

```asm
; temp_alarm - AssemblyCore project
; Peri reads a sensor and publishes the bytes; Main picks them up from the result slot.

.service SVC = 1                    ; service id shared by Main and Peri
.devmap 0, I2C, 0x68, sensor        ; DeviceMap entry 0

.main
wait:
    BR.COND PERI_RESULT_VALID, check
    JMP wait
check:
    MOV PERI_RESULT_META[0..1] -> ALU_OPA       ; the service id
    MOV CONST(SVC) -> MAIN_SCRATCHPAD[20..21]   ; constants go to the scratchpad first
    MOV MAIN_SCRATCHPAD[20..21] -> ALU_OPB
    ALU CMP.EQ unsigned
    BR.COND ALU_CMP_TRUE, handle
    MOV PERI_RESULT_SLOT[0..0] -> MAIN_SCRATCHPAD[31]   ; an unknown service: consume and drop
    JMP wait
handle:
    MOV PERI_RESULT_SLOT[0..5] -> MAIN_SCRATCHPAD[0..5]
    JMP wait

.peri
poll:
    EXEC_XFER READ dev=0, len=6, ptr=0, ext=[0x10]
    EXEC_PUB service=SVC, src=0, len=6
    JMP poll
```

7. 按 **F7**（建置(&B) → 建置(&B)，Build → Build）。「輸出」面板出現 `建置成功：0 個錯誤、0 個警告`，接著一串 `  已寫出 D:/work/temp_alarm/out/temp_alarm.main.bin` 之類的行；狀態列顯示 `成功 - N 毫秒`。這一步只是確認範本本身是好的：範本的 `.devmap 0` 指向 0x68 的假 sensor，下一節會換成真正的板子描述。

### 命令列

精靈沒有命令列版本；它做的事就是建立資料夾和上面兩個檔案。範本的程式可以直接組譯：

<!-- check: write file=main.asm session=wizard text='; temp_alarm - AssemblyCore project\n; Peri reads a sensor and publishes the bytes; Main picks them up from the result slot.\n\n.service SVC = 1                    ; service id shared by Main and Peri\n.devmap 0, I2C, 0x68, sensor        ; DeviceMap entry 0\n\n.main\nwait:\n    BR.COND PERI_RESULT_VALID, check\n    JMP wait\ncheck:\n    MOV PERI_RESULT_META[0..1] -> ALU_OPA       ; the service id\n    MOV CONST(SVC) -> MAIN_SCRATCHPAD[20..21]   ; constants go to the scratchpad first\n    MOV MAIN_SCRATCHPAD[20..21] -> ALU_OPB\n    ALU CMP.EQ unsigned\n    BR.COND ALU_CMP_TRUE, handle\n    MOV PERI_RESULT_SLOT[0..0] -> MAIN_SCRATCHPAD[31]   ; an unknown service: consume and drop\n    JMP wait\nhandle:\n    MOV PERI_RESULT_SLOT[0..5] -> MAIN_SCRATCHPAD[0..5]\n    JMP wait\n\n.peri\npoll:\n    EXEC_XFER READ dev=0, len=6, ptr=0, ext=[0x10]\n    EXEC_PUB service=SVC, src=0, len=6\n    JMP poll' -->
<!-- check: run session=wizard -->
```console
$ asmc --fetch-time main.asm -o out/temp_alarm
Main: code 11 bytes, image 41 bytes -> out/temp_alarm.main.bin
Peri: code 4 bytes, image 11 bytes -> out/temp_alarm.peri.bin
```

## 3.2　硬體設計器：用 .achw 描述板子

規格只**命名** CSR、裝置、服務，沒有給位址與意義；這些是「這塊板子」的事實。硬體描述 `.achw` 是它們**唯一**的來源：組譯器用的 `board.gen.inc` 和模擬器用的 `board.gen.env.cfg` 都由它產生，所以兩者不會不一致（詳見 `docs/HARDWARE.md`）。

```text
board.achw ──設計器 / asmhw gen──►  board.gen.inc      （.equ .csr .csrbit .service .devmap，給 asmc）
                                └►  board.gen.env.cfg  （[csr] [device]，給 asmsim / 除錯）
```

### 3.2.1　建立描述檔

1. **檔案(&F) → 硬體(&H) → 新增硬體描述(&N)...**（File → Hardware → New Hardware Description…）。出現存檔對話框「新增硬體描述」，位置是專案資料夾，類型「硬體描述 (*.achw)」。檔名輸入 `board`，按「存檔」（沒有寫副檔名時 IDE 自動補 `.achw`）。
2. 結果：
   - 寫出三個檔案：`board.achw`（名稱 `board`，其餘是空的）、`board.gen.inc`、`board.gen.env.cfg`。
   - 專案改成使用它們，並且存檔：`board.gen.inc` 插到原始碼**第一個**（板子的名稱要在程式之前定義），`board.gen.env.cfg` 成為專案的環境檔。
   - 「輸出」面板：`已建立硬體描述 D:/work/temp_alarm/board.achw`。
   - 開啟頁籤「硬體: board.achw」（Hardware: board.achw）：左邊是元件樹（`板子: board`、`常數`、`CSR 暫存器`、`I2C 裝置`、`Sensor 定義`、`服務`、`模擬器環境`、`裝置資料來源`、`目標 profile`、`組譯器行 (0)`），右邊是選到的元件的表單，下方是「問題」「產生的定義檔（.inc）」「產生的環境檔」三個分頁。
   - 「專案」面板多了 `硬體`(Hardware) → `board.achw`、`環境`(Environment) → `board.gen.env.cfg`，`原始碼`變成 `board.gen.inc`、`main.asm`。

這時的 `temp_alarm.acproj`：

```ini
# AssemblyCoreIDE project
name = temp_alarm
source = board.gen.inc
source = main.asm
environment = board.gen.env.cfg
hardware = board.achw
call_model = inline
dataflow = warn
output_dir = out
```

### 3.2.2　填入元件

設計器的每個修改**立即生效**：右下的預覽馬上更新，產生的兩個檔案在工作區裡也跟著變（還沒存檔），下一次建置就用新的。「問題」分頁即時列出錯誤與警告；做到一半時出現的暫時性問題（例如兩個 CSR 都還是預設位址）在填完後會消失。新增的元件會被自動選取，右邊直接是它的表單。下面依序做，**順序會影響檔案裡的順序**（要和 `guide/example` 完全相同就照這個順序）。

**(a) 三個具名數值**：`PERI_CTRL` 各位元的遮罩，程式用名稱而不是魔術數字。

| 動作 | 表單欄位 | 輸入 | 樹上顯示 |
|---|---|---|---|
| 「新增」(Add) → 「具名數值（.equ）」 | 名稱 ／ 數值（運算式） | `PERI_DONE` ／ `0x01` | `PERI_DONE  =  0x01` |
| 同上 | 同上 | `PERI_RESET` ／ `0x04` | `PERI_RESET  =  0x04` |
| 同上 | 同上 | `PERI_TIMER_START` ／ `0x08` | `PERI_TIMER_START  =  0x08` |

（新增時預設是 `NEW_VALUE` ＝ `0`，把兩欄改掉即可。）

**(b) 六個 CSR**：「新增」→「CSR 暫存器」(CSR register)。新的 CSR 叫 `NEW_CSR`、位址從 0x010 起找空位、種類 `ram`。

| 名稱 | 位址 | 種類 | 其他欄位 | 為什麼 |
|---|---|---|---|---|
| `PERI_CTRL` | `0x302` | action - 對位元寫 1 會觸發動作 | 位元表：位元 0 的「模擬器：動作／運算式」選 `done_set`、位元 2 選 `service_reset`、位元 3 選 `timer_start`；位元 3 的「組譯器角色（.csrbit）」選 `timer_start` | Peri 寫 1 到這些位元時，模擬器設 done、清 latch、啟動計時器；角色讓組譯器知道哪一位啟動計時器（檢查 `BR.IF_TIMER_*` 的流程） |
| `PERI_TPER` | `0x310` | value - 讀寫模擬器的某個訊號 | 訊號（bind）選 `timer_period`；訊號的位元組數 `2` | Peri Timer 的週期（2 byte，低位元組在 0x310） |
| `PERI_TPER_H` | `0x311` | ram（預設） | **取消勾選**「模擬器有這個暫存器（…）」 | 只是給組譯器的名字（`PERI_TPER` 的第二個 byte，模擬器已經由 `PERI_TPER` 涵蓋） |
| `TEMP_Q4_L` | `0x130` | ram | 說明 `temperature in 0.0625 degC steps, low byte` | 溫度低位元組 |
| `TEMP_Q4_H` | `0x131` | ram | 說明 `temperature in 0.0625 degC steps, high byte` | 溫度高位元組 |
| `TEMP_ALARM` | `0x132` | ram | 重置值 `255`；說明 `0xFF until the first reading, then 1 at or above the limit, else 0` | 警報。開機值 0xFF 表示「還沒有讀值」，這樣情境腳本才分得出「Main 寫了 0」和「還沒寫」 |

樹上每個 CSR 顯示成 `名稱  位址  (種類)`，例如 `PERI_CTRL  0x302  (action)`。說明欄位**不要用分號**：`;` 在 `.achw` 裡是註解起點，後面的字會不見。

![硬體設計器：PERI_CTRL 的表單與位元表](guide/figures/hw_designer_peri_ctrl.png)

**(c) Sensor 定義**：「新增」→「從檔案匯入 Sensor 定義...」(Sensor definition from file…)。對話框「匯入 Sensor 定義」預設開在安裝資料夾的 `lib/sensors`（Windows：發佈資料夾的 `lib\sensors\`；Rocky Linux：`/usr/lib64/assemblycore-ide/lib/sensors/`）；選 `TMP102.achw`。樹上的「Sensor 定義」下出現 `TMP102  (溫度)`，表單顯示：類型 `溫度`、輸出單位 `degC`、預設 I2C 位址 `0x48`、欄位表一列 `temp | 0x00 | s16be | 0.00390625 | | | ramp from=20 to=30 time=27000000 hold + noise amp=0.05`，其他鍵 `measure = continuous period=6750000`（每 6,750,000 週期 = 250 ms 取樣一次，和真的 TMP102 一樣每秒 4 次）。`s16be` 加倍率 0.00390625（= 0.0625 ÷ 16）描述了 TMP102「12 位元值左對齊放在 16 位元裡」的格式。

**(d) I2C 裝置**：「新增」→「I2C 裝置」(I2C device)。新的裝置是 `new_device  0x50  - DeviceMap 0`。在表單：

| 欄位 | 輸入 | 為什麼 |
|---|---|---|
| 名稱 | `tmp102` | 環境檔的 `[device tmp102]`；暫存器名稱的前綴（`TMP102_TEMP`） |
| DeviceMap 名稱（EXEC_XFER dev=...） | 把 `DEV_NEW_DEVICE` 改成 `DEV_TMP102` | 程式裡 `EXEC_XFER dev=DEV_TMP102` 用的名字 |
| DeviceMap | `DeviceMap 項目 0`（預設） | `.devmap 0, I2C, 0x48, DEV_TMP102` |
| 種類 | `virtual` | 虛擬 I2C 模組：值由產生器隨模擬時間變化（`docs/SIM.md` 4b） |
| Sensor 定義 | `TMP102` | 選了之後「I2C 位址（7 位元）」自動變成 `0x48`（定義的預設位址） |

接著在暫存器表按「新增一列」(Add row)：出現一列 `init | 0x00 | 0x00`。把「類型」改成 `gen`、「暫存器／名稱」改成 `temp`、「數值」改成 `table 0:25, 20000000:35, 40000000:22 step`。這一列**蓋過**定義的斜坡產生器（裝置自己的鍵優先）：25 °C，第 20,000,000 週期跳到 35 °C，第 40,000,000 週期降到 22 °C（`step` = 保持到下一點，不內插）。固定的數值才能手算、才能讓情境腳本比對。樹上變成 `tmp102  0x48  - DeviceMap 0`。

![硬體設計器：tmp102 裝置，種類 virtual，gen temp 一列](guide/figures/hw_designer_device_tmp102.png)

**這個虛擬 sensor 在檔案裡長什麼樣子**：(c)、(d) 兩步在 `board.achw` 寫下 `[device tmp102]` 與 `[sensor TMP102]` 兩段。下面是**加了逐行註解**的版本，只用來說明（設計器寫檔時不保留註解，所以 3.2.3 節的真正檔案沒有這些註解）；若你不用設計器、用文字編輯器手寫，可以照抄這兩段，註解保留也沒關係——`;` 之後是註解，`asmhw gen` 產生的兩個檔案和不加註解時逐字相同（已用 `asmhw check`、`asmhw gen` 驗證）。

```ini
[device tmp102]                                       ; 一個 I2C 裝置；名稱 tmp102 = 環境檔的 [device tmp102]、暫存器名稱的前綴
addr = 0x48                                           ; 7 位元 I2C 位址：EXEC_XFER 經 DeviceMap 送到這個位址
index = 0                                             ; DeviceMap 第 0 項 -> .devmap 0, I2C, 0x48, DEV_TMP102
symbol = DEV_TMP102                                   ; 程式裡的名字：EXEC_XFER READ dev=DEV_TMP102
kind = virtual                                        ; 虛擬 I2C 模組：值由產生器依模擬時間算出（不是 scripted 的固定回答）
sensor = TMP102                                       ; 用 [sensor TMP102] 的定義：field、measure、預設的 gen
gen temp = table 0:25, 20000000:35, 40000000:22 step  ; 蓋過定義的 gen：週期 0 起 25 degC，2e7 起 35，4e7 起 22；step = 不內插

[sensor TMP102]                                       ; sensor 定義（從 lib/sensors/TMP102.achw 匯入）
description = TI TMP102 temperature sensor: 12-bit value left-justified in 16 bits, 0.0625 degC per step, 4 conversions per second. The virtual module addresses bytes, so the temperature takes 0x00..0x01 and the configuration register is not modelled
type = 溫度                                           ; 分類，只用於顯示（樹上的「TMP102  (溫度)」）
unit = degC                                           ; 欄位數值的單位（ISA Top 卡片顯示「25.00 degC」）
addr = 0x48                                           ; 預設位址：裝置選了這個定義時，位址自動填 0x48
field temp = 0x00 s16be scale=0.00390625              ; 欄位 temp 在暫存器 0x00 起，有號 16 位元、高位元組先；原始值 = 數值 / 0.00390625
gen temp = ramp from=20 to=30 time=27000000 hold + noise amp=0.05   ; 定義的預設產生器（本專案被裝置的 gen 蓋過，不使用）
measure = continuous period=6750000                   ; 每 6,750,000 週期（27 MHz 下 250 ms）取樣一次；兩次之間讀到同一個值
```

（`description` 那一行沒有註解：說明文字本身就是那一行的內容，加 `;` 會把後面當成註解。）

產生器把「溫度」換成 TMP102 會回的 byte：原始值 = round(數值 ÷ 0.00390625)，以有號 16 位元、高位元組先放在暫存器 0x00、0x01。25 °C → 6400 = 0x1900 → Peri 讀到 `19 00`。

**確認設計器接受了它**（還沒寫程式也能看）：

- 「問題」分頁：沒有 `tmp102` 的錯誤或警告（全部填完時摘要是「沒有問題」）。產生器的值超出 `s16be` 的範圍時這裡會有警告。
- 「產生的定義檔（.inc）」分頁有 `.devmap 0, I2C, 0x48, DEV_TMP102` 與 `.equ TMP102_TEMP = 0x00    ; tmp102: TMP102`——程式要用的兩個名字。
- 「產生的環境檔」分頁有 `[device tmp102]` 一段：`addr = 0x48`、`kind = virtual`、`measure = …`、`field temp = 0x00 s16be scale=0.00390625 unit=degC`、`gen temp = table …`。這就是模擬器看到的裝置：sensor 定義的鍵已經展開進來，裝置自己的 `gen` 取代了定義的 `gen`。

程式真的讀得到它、改它的值會怎樣，要等程式寫好：見 3.7 節。所有裝置模型（`scripted`、`virtual`）、每個鍵、每種產生器與錯誤注入的完整說明，詳見第 5 章。

**(e) 服務**：「新增」→「服務」(Service)。新的服務是 `NEW_SERVICE`、id 1。改：名稱 `SID_TEMP_RAW`、服務 id（1..15）`1`、資料位元組數 `2`、線上位元組序「big - 高位元組先（感測器送出的順序）」、說明 `TMP102 temperature register, hi lo (12-bit value left-justified)`。這是 Peri 與 Main 之間的契約：組譯器據此檢查發佈與取用的長度（W517、W507），以及高位元組在前的值沒交換就進 ALU（W514）。

**(f) 板子**：點樹最上面的 `板子: board`，名稱改 `temp_alarm_board`，說明填 `TMP102 on I2C, Main converts the reading and raises an over-temperature alarm`。

做完時下方「問題」分頁的摘要是「沒有問題」(No problems)。按 **Ctrl+S**（檔案 → 儲存，硬體設計器頁籤在前面時會存描述檔和兩個產生檔；`Ctrl+Shift+S`「全部儲存」也可以）。

此時「問題」面板會有 **1 個錯誤**：`main.asm` 第 5 行 `E104 DeviceMap[0] is already defined`。原因是範本 `main.asm` 自己也有 `.devmap 0, I2C, 0x68, sensor`，和板子描述的 DeviceMap 第 0 項重複。3.3 節換掉 `main.asm` 後就消失。

### 3.2.3　結果：三個檔案

描述檔（設計器寫檔時不保留手寫的註解，說明請寫在 `description` 欄位）：

**檔案 `board.achw`**

<!-- file: board.achw -->
```ini
; AssemblyCore hardware description. Edited with the Hardware Designer (or by hand); `asmhw` generates the .inc and the environment file from it.

[hardware]
name = temp_alarm_board
description = TMP102 on I2C, Main converts the reading and raises an over-temperature alarm

[equ PERI_DONE]
value = 0x01

[equ PERI_RESET]
value = 0x04

[equ PERI_TIMER_START]
value = 0x08

[csr PERI_CTRL]
addr = 0x302
kind = action
bit0 = done_set
bit2 = service_reset
bit3 = timer_start
role3 = timer_start

[csr PERI_TPER]
addr = 0x310
kind = value
bind = timer_period
bytes = 2

[csr PERI_TPER_H]
addr = 0x311
simulated = false
kind = ram

[csr TEMP_Q4_L]
description = temperature in 0.0625 degC steps, low byte
addr = 0x130
kind = ram

[csr TEMP_Q4_H]
description = temperature in 0.0625 degC steps, high byte
addr = 0x131
kind = ram

[csr TEMP_ALARM]
description = 0xFF until the first reading, then 1 at or above the limit, else 0
addr = 0x132
kind = ram
reset = 255

[device tmp102]
addr = 0x48
index = 0
symbol = DEV_TMP102
kind = virtual
sensor = TMP102
gen temp = table 0:25, 20000000:35, 40000000:22 step

[sensor TMP102]
description = TI TMP102 temperature sensor: 12-bit value left-justified in 16 bits, 0.0625 degC per step, 4 conversions per second. The virtual module addresses bytes, so the temperature takes 0x00..0x01 and the configuration register is not modelled
type = 溫度
unit = degC
addr = 0x48
field temp = 0x00 s16be scale=0.00390625
gen temp = ramp from=20 to=30 time=27000000 hold + noise amp=0.05
measure = continuous period=6750000

[service SID_TEMP_RAW]
id = 1
len = 2
wire = big
description = TMP102 temperature register, hi lo (12-bit value left-justified)
```

產生的定義檔（每個 `description` 變成行尾註解；`.csrbit` 來自位元 3 的角色；`TMP102_TEMP` 是「裝置名稱＿欄位名稱」）：

**檔案 `board.gen.inc`**

<!-- file: board.gen.inc -->
```asm
; Generated by the AssemblyCore Hardware Designer from board.achw -- do not edit; change the description and generate again.
; Hardware: temp_alarm_board

.equ PERI_DONE = 0x01
.equ PERI_RESET = 0x04
.equ PERI_TIMER_START = 0x08

.csr PERI_CTRL = 0x302
.csr PERI_TPER = 0x310
.csr PERI_TPER_H = 0x311
.csr TEMP_Q4_L = 0x130    ; temperature in 0.0625 degC steps, low byte
.csr TEMP_Q4_H = 0x131    ; temperature in 0.0625 degC steps, high byte
.csr TEMP_ALARM = 0x132    ; 0xFF until the first reading, then 1 at or above the limit, else 0

; which CSR bits start / clear the timer and arm / clear the poll evaluator (lets the assembler check the flows)
.csrbit PERI_CTRL[3] = timer_start

.service SID_TEMP_RAW = 1, len=2, big    ; TMP102 temperature register, hi lo (12-bit value left-justified)

; DeviceMap: the physical endpoints EXEC_XFER dev=... selects
.devmap 0, I2C, 0x48, DEV_TMP102

; sensor registers: DEVICE_FIELD = register (from the [sensor] definitions)
.equ TMP102_TEMP = 0x00    ; tmp102: TMP102
```

產生的環境檔（只有模擬器需要的：CSR 的行為、虛擬裝置展開後的鍵——sensor 定義的 `measure`、`field` 加上裝置自己的 `gen`；`PERI_TPER_H` 因為取消了「模擬器有這個暫存器」所以不在這裡）：

**檔案 `board.gen.env.cfg`**

<!-- file: board.gen.env.cfg -->
```ini
; Generated by the AssemblyCore Hardware Designer from board.achw -- do not edit; change the description and generate again.

[csr PERI_CTRL]
addr = 0x302
kind = action
bit0 = done_set
bit2 = service_reset
bit3 = timer_start

[csr PERI_TPER]
addr = 0x310
kind = value
bind = timer_period
bytes = 2

[csr TEMP_Q4_L]
addr = 0x130
kind = ram

[csr TEMP_Q4_H]
addr = 0x131
kind = ram

[csr TEMP_ALARM]
addr = 0x132
kind = ram
reset = 255

[device tmp102]
addr = 0x48
kind = virtual
measure = continuous period=6750000
field temp = 0x00 s16be scale=0.00390625 unit=degC
gen temp = table 0:25, 20000000:35, 40000000:22 step
```

![硬體設計器下方「產生的定義檔（.inc）」分頁](guide/figures/hw_designer_generated_inc.png)

### 命令列

沒有 IDE 時，用文字編輯器寫 `board.achw`（格式見 `docs/HARDWARE.md`），再用 `asmhw` 檢查與產生：

<!-- check: run session=ta copy=guide/example/temp_alarm cd=guide/example/temp_alarm rc=0 -->
```console
$ asmhw check board.achw
board.achw: ok
$ asmhw gen board.achw
wrote board.gen.inc and board.gen.env.cfg
```

`asmhw check` 除了檢查描述本身，也會把產生的檔案交給真的組譯器與模擬器跑一次（設計器的「安全網」是同一件事）。結束碼 0 = 正常、1 = 描述有錯誤、2 = 用法或讀寫錯誤。

## 3.3　寫 Peri 與 Main 程式（多個檔案、.include）

專案最後有三個原始碼（依序組譯）和一個被引入的檔案：

| 檔案 | 怎麼進專案 | 內容 |
|---|---|---|
| `board.gen.inc` | 原始碼第 1 個（3.2 節自動加入） | 板子的名稱：CSR、裝置、服務、遮罩 |
| `main.asm` | 原始碼第 2 個（精靈建立） | `.main` 程式；第 3 行 `.include "app.inc"` |
| `peri.asm` | 原始碼第 3 個（本節加入） | `.peri` 程式 |
| `app.inc` | **不是**原始碼，由 `main.asm` 引入 | 程式自己的設定：警報門檻 |

為什麼這樣分：`board.gen.inc` 是產生的，不能手改，而且兩個程式都要用，所以放在原始碼第一個；門檻是「程式」的選擇而不是「板子」的事實，不該放進 `.achw`，只有 Main 用，所以由 `main.asm` 引入。`.include` 會先找引入它的檔案所在的資料夾，再找 `-I` 指定的資料夾。

### 3.3.1　peri.asm

**IDE**：在「專案」面板對最上面的 `temp_alarm` 按右鍵 → **新增原始碼檔案...**（New Source File…）。存檔對話框「在專案中新增檔案」開在專案資料夾，輸入 `peri.asm`，存檔。結果：建立空的 `peri.asm`，加到原始碼**最後**，專案存檔；「輸出」面板 `已把 peri.asm 加進專案`；編輯區開啟 `peri.asm`。輸入（或貼上）下面的內容，按 `Ctrl+S`。

**檔案 `peri.asm`**

<!-- file: peri.asm -->
```asm
; peri.asm - the Peri sequencer: read the TMP102 again and again and hand each raw reading to Main.
; DEV_TMP102, TMP102_TEMP, SID_TEMP_RAW, PERI_CTRL ... come from board.gen.inc (the first source of the project).

.peri
service_start:
    EXEC_CSR SET8 PERI_CTRL, PERI_RESET                              ; clear the done / error latches of the previous round
    EXEC_XFER READ dev=DEV_TMP102, len=2, ptr=0, ext=[TMP102_TEMP]   ; 2 bytes from register 0x00 -> PERI_RX_BUF[0..1]
    BR.IF_ERROR finish                                               ; no answer (NACK): PERI_RX_BUF still holds old bytes, do not publish
publish:
    EXEC_PUB service=SID_TEMP_RAW, src=0, len=2                      ; PERI_RX_BUF[0..1] -> result slot, service id SID_TEMP_RAW
finish:
    EXEC_CSR SET8 PERI_CTRL, PERI_DONE                               ; this round is over
    EXEC_CSR WRITE8 PERI_TPER, 0xFF                                  ; rest 0xFFFF timer ticks (about 4.85 ms at 13.5 MHz) ...
    EXEC_CSR WRITE8 PERI_TPER_H, 0xFF
    EXEC_CSR SET8 PERI_CTRL, PERI_TIMER_START                        ; ... starting now
rest:
    BR.IF_TIMER_NOT_DONE rest                                        ; wait here until the timer has run out
    JMP service_start                                                ; then read again
```

| 行 | 指令 | 做什麼、為什麼 |
|---|---|---|
| 4 | `.peri` | 之後的指令屬於 Peri sequencer |
| 5 | `service_start:` | 每一輪的起點 |
| 6 | `EXEC_CSR SET8 PERI_CTRL, PERI_RESET` | 寫 1 到 bit 2 → 模擬器動作 `service_reset`：清掉上一輪的 poll／error／done latch（規格 13.2）。不清的話，上一輪的錯誤會讓這一輪的 `BR.IF_ERROR` 誤判 |
| 7 | `EXEC_XFER READ dev=DEV_TMP102, len=2, ptr=0, ext=[TMP102_TEMP]` | 經 DeviceMap 第 0 項（I2C 0x48）送出暫存器位址 0x00，再讀 2 byte 放進 `PERI_RX_BUF[0..1]`。TMP102 先送高位元組 |
| 8 | `BR.IF_ERROR finish` | 裝置沒有回 ACK 時，交易以 NACK 結束、設 `peri.error`，而 `PERI_RX_BUF` **保留舊資料**；這時跳過發佈，免得 Main 拿到舊值 |
| 9–10 | `publish:` `EXEC_PUB service=SID_TEMP_RAW, src=0, len=2` | 把 `PERI_RX_BUF[0..1]` 複製到結果槽，帶 service id 1。長度 2 和 `.service … len=2` 一致（否則 W517）。`publish:` 標籤給 3.6 節設中斷點用 |
| 11–12 | `finish:` `EXEC_CSR SET8 PERI_CTRL, PERI_DONE` | 這一輪結束（bit 0 → `done_set`） |
| 13–14 | `EXEC_CSR WRITE8 PERI_TPER, 0xFF` ／ `PERI_TPER_H, 0xFF` | 計時器週期 0xFFFF tick。計時器時脈 13.5 MHz，0xFFFF tick ≈ 4.85 ms，是 2 byte 週期暫存器的最大值 |
| 15 | `EXEC_CSR SET8 PERI_CTRL, PERI_TIMER_START` | 啟動計時器（bit 3 → `timer_start`）；**只啟動一次**，在等待迴圈外 |
| 16–17 | `rest:` `BR.IF_TIMER_NOT_DONE rest` | 計時器還沒到就跳回自己：等待。Peri 沒有 ALU、不能數迴圈，等待一律靠計時器 |
| 18 | `JMP service_start` | 下一輪 |

Peri 讀得比 sensor 更新得快（每 250 ms 才有新樣本），這沒有關係：每次讀到的是最新樣本。休息 4.85 ms 是為了讓 Main 有時間在下一筆發佈之前取走結果——結果槽只有一格，規則是「保留舊的、丟掉新的」（`slot.overrun`）。

### 3.3.2　app.inc

**IDE**：**檔案(&F) → 新增檔案(&F)…**（File → New File…，`Ctrl+N`）。存檔對話框「新增檔案」開在專案資料夾，檔名 `app.inc`。IDE 建立空檔並開啟；**副檔名不是 `.asm` 的檔案不會加進原始碼**——這正是我們要的（它由 `.include` 引入，若同時是原始碼，定義會重複）。輸入內容，`Ctrl+S`。

**檔案 `app.inc`**

<!-- file: app.inc -->
```asm
; app.inc - the program's own settings (not facts of the board: those are in board.achw).
; main.asm includes this file with .include "app.inc".

.equ TEMP_LIMIT_C  = 30                    ; the alarm limit in degC
.equ TEMP_LIMIT_Q4 = TEMP_LIMIT_C * 16     ; the same limit in the CSR unit (0.0625 degC per step): 30 x 16 = 480
```

`.equ` 可以用前面定義過的名稱寫運算式：30 × 16 = 480，也就是 30 °C 換成 CSR 的單位（每格 0.0625 °C）。要改門檻只改這一行。

### 3.3.3　main.asm

**IDE**：切到 `main.asm` 頁籤，`Ctrl+A` 全選，換成下面的內容，`Ctrl+S`。存檔後自動建置，「問題」面板的 E104 消失，狀態列 `成功 - N 毫秒`（0 個錯誤、0 個警告）。

**檔案 `main.asm`**

<!-- file: main.asm -->
```asm
; main.asm - the Main sequencer: take each temperature from the result slot, convert it, write it to a CSR and compare it
; with the alarm limit. The board's names come from board.gen.inc (the first source); the limit comes from app.inc.
.include "app.inc"

.main
.wcet convert, take, check                               ; ask the build: worst-case cycles from take: to check:

wait:
    BR.COND PERI_RESULT_VALID, dispatch                  ; has Peri published something?
    JMP     wait

dispatch:                                                ; which service is it? (a branch cannot compare ids: the ALU does)
    MOV PERI_RESULT_META[0..1]  -> ALU_OPA                ; the service id of the result
    MOV CONST(SID_TEMP_RAW)     -> MAIN_SCRATCHPAD[20..21]
    MOV MAIN_SCRATCHPAD[20..21] -> ALU_OPB
    ALU CMP.EQ unsigned
    BR.COND ALU_CMP_TRUE, take
    JMP     drop

take:                                                    ; consume the 2 bytes: temp_hi temp_lo, in the order of the bus
    MOV PERI_RESULT_SLOT[0..1]  -> MAIN_SCRATCHPAD[0..1]
    MOV MAIN_SCRATCHPAD[1..1]   -> MAIN_SCRATCHPAD[8..8]  ; the ALU is little-endian: swap the bytes
    MOV MAIN_SCRATCHPAD[0..0]   -> MAIN_SCRATCHPAD[9..9]
    MOV MAIN_SCRATCHPAD[8..9]   -> ALU_OPA
    ALU SHR 4 signed                                     ; 12-bit value, left-justified: >> 4 gives 0.0625 degC steps, sign kept
    MOV ALU_OUT[0..1]           -> MAIN_SCRATCHPAD[10..11]
    EXEC_CSR WRITE_SP TEMP_Q4_L, len=2, ptr=10           ; TEMP_Q4_L / TEMP_Q4_H = the temperature

check:                                                   ; the threshold: temperature >= limit ?
    MOV MAIN_SCRATCHPAD[10..11] -> ALU_OPA
    MOV CONST(TEMP_LIMIT_Q4)    -> MAIN_SCRATCHPAD[16..17]
    MOV MAIN_SCRATCHPAD[16..17] -> ALU_OPB
    ALU CMP.GE signed
    BR.COND ALU_CMP_TRUE, too_hot
    EXEC_CSR WRITE8 TEMP_ALARM, 0                        ; below the limit: alarm off
    JMP     wait
too_hot:
    EXEC_CSR WRITE8 TEMP_ALARM, 1                        ; at or above the limit: alarm on
    JMP     wait

drop:                                                    ; an id Main does not know: consume it and drop it (spec 12.7)
    MOV PERI_RESULT_SLOT[0..0]  -> MAIN_SCRATCHPAD[12..12]
    JMP     wait
```

| 行 | 指令 | 做什麼、為什麼 |
|---|---|---|
| 3 | `.include "app.inc"` | 引入門檻；`board.gen.inc` 不必引入，它是第一個原始碼 |
| 5 | `.main` | 之後屬於 Main |
| 6 | `.wcet convert, take, check` | 請組譯器算出從 `take:` 到 `check:` 的最壞週期數（3.4 節的建置摘要會列出），不產生任何指令 |
| 8–10 | `wait:` `BR.COND PERI_RESULT_VALID, dispatch` ／ `JMP wait` | 等 Peri 發佈。分支只能看條件旗標 |
| 12–18 | `dispatch:` … `BR.COND ALU_CMP_TRUE, take` ／ `JMP drop` | 確認是哪個服務。分支不能比較數值，要經過 ALU：service id（`PERI_RESULT_META[0..1]`）進 `ALU_OPA`；常數 1 不能直接進 ALU，先由 Const Pool 搬到 scratchpad（`CONST(SID_TEMP_RAW)`）再進 `ALU_OPB`；`CMP.EQ` 後看 `ALU_CMP_TRUE`。這是組譯器認得的固定寫法，認得才會做 W507／W510 的跨 domain 檢查 |
| 21 | `MOV PERI_RESULT_SLOT[0..1] -> MAIN_SCRATCHPAD[0..1]` | **取用**結果：讀結果槽的 MOV 會在完成時清掉 `valid`，Peri 才能發佈下一筆 |
| 22–23 | 兩條 1 byte 的 `MOV` | 交換高低位元組：線上先送高位元組，ALU 運算元是 little-endian（byte 0 = 低位元組）。少了這兩行，組譯器會給 W514 |
| 24 | `MOV MAIN_SCRATCHPAD[8..9] -> ALU_OPA` | 25 °C 時是 0x1900 |
| 25 | `ALU SHR 4 signed` | 12 位元值左對齊在 16 位元裡：算術右移 4 位得到 0.0625 °C 的格數（0x1900 → 0x0190 = 400 = 25.0 °C）；`signed` 讓零下溫度保持負號 |
| 26 | `MOV ALU_OUT[0..1] -> MAIN_SCRATCHPAD[10..11]` | ALU 結果要再搬回 scratchpad 才能用 |
| 27 | `EXEC_CSR WRITE_SP TEMP_Q4_L, len=2, ptr=10` | 從 scratchpad[10..11] 寫 2 個 CSR：`TEMP_Q4_L`(0x130) = 0x90、`TEMP_Q4_H`(0x131) = 0x01 |
| 29–33 | `check:` … `ALU CMP.GE signed` | 門檻判斷：溫度（scratchpad[10..11]）≥ 480？門檻 `TEMP_LIMIT_Q4` 同樣經 Const Pool → scratchpad → `ALU_OPB` |
| 34–36 | `BR.COND ALU_CMP_TRUE, too_hot` ／ `EXEC_CSR WRITE8 TEMP_ALARM, 0` ／ `JMP wait` | 低於門檻：警報 0 |
| 37–39 | `too_hot:` `EXEC_CSR WRITE8 TEMP_ALARM, 1` ／ `JMP wait` | 到達或超過門檻：警報 1。兩條 `WRITE8` 只差在內嵌的資料 byte，共用一個描述子 |
| 41–43 | `drop:` … | 不認得的 service id 也要取用並丟掉（規格 12.7），否則結果槽一直滿著 |

**命令列**：用編輯器寫同樣的三個檔案，依專案的原始碼順序組譯：

<!-- check: run session=ta rc=0 -->
```console
$ asmc board.gen.inc main.asm peri.asm -o out/temp_alarm
Main: code 29 bytes, image 101 bytes -> out/temp_alarm.main.bin
Peri: code 16 bytes, image 33 bytes -> out/temp_alarm.peri.bin
WCET convert: 21 cycles
the WCET is planning-only, not a guarantee: readiness is L0 structural (asmc --readiness says what is missing)
```

（沒有 `--fetch-time` 時 WCET 只算執行的 21 週期；IDE 和 3.4 節的指令會把從 EEPROM 取指的時間也算進去。）

## 3.4　建置與建置摘要

### IDE

按 **F7**（建置(&B) → 建置(&B)）。F7 先存所有檔案再建置；成功時把整組產物寫到 `out/`：

- 「輸出」面板：`建置成功：0 個錯誤、0 個警告`，接著 22 行 `  已寫出 …/out/temp_alarm.…`（`main.bin`、`main.layout.json`、`main.hex`、`peri.bin`、`peri.layout.json`、`peri.hex`、`eeprom.bin`、`eeprom.hex`、`eeprom.json`、`eeprom.sym`、`lst`、`map`、`dbg.json`、`sram.hex`、`boot.json`、`memory.json`、`sections.json`、`descriptors.json`、`services.json`、`events.json`、`validation.json`、`manifest.json`），然後
  `  WCET convert：52905 個週期（執行 21 ＋ 取指 52884）`、
  `  WCET 僅供規劃，不是保證值：就緒等級為 L0 …`、
  `  取指時間的算法：I2C EEPROM, one read per region, 400000 Hz。不含等待另一個 sequencer（共用匯流排、仲裁器）的時間。`
- 狀態列：`成功 - N 毫秒`。
- 「建置摘要」(Build Summary) 面板（和「問題」「輸出」並排）：標題「建置成功・0 個錯誤、0 個警告…」，三個區塊：
  - **程式大小**：Main 映像 101 / 2048 byte、Main 程式碼 29 / 256、Peri 映像 33 / 2048、Peri 程式碼 16 / 256、兩個 SRAM 視窗、程式 SRAM 35 / 1024 word、EEPROM 134 / 65536 byte。
  - **描述子表（最滿的排前面）**：最滿的是 `MainMoveDesc_32b` 12 / 64 格。
  - **WCET（規劃值）**：`convert` 52905 週期（執行 21 + 取指 52884）。
  - 最後一行「全部放得下。」。用到上限 90% 以上的列會變黃、超過的變紅；滑鼠停在一列上會說明數字的意思、上限來自哪個 profile 鍵、超過時報哪個錯誤碼。

![建置摘要面板](guide/figures/build_summary.png)

**怎麼讀這些數字**：

- 程式碼 29 byte 對上限 256：每條指令 1 byte（`EXEC_CSR WRITE8` 之類多 1 個內嵌 byte）；實際的位址、長度都在描述子表裡。
- 描述子表：相同的描述子共用一格（例如兩條 `WRITE8 TEMP_ALARM` 只占 `MainCsrOneByteDesc_16b` 的 1 格）。表滿了是 E207。
- WCET 52,905 週期裡只有 21 個是執行，其餘是**取指**：每條指令執行前，Decoder 要先經 400 kHz 的 I2C 從 EEPROM 讀出它的 byte（一條約 6,000～11,500 週期，見 3.8 節的 `--decoded`）。WCET 不含等另一個 sequencer 讓出匯流排的時間，所以 3.6 節實際量到的 `take:`→`check:` 比它長。
- 就緒等級 L0：profile 的數值（ALU 編碼、描述子位元組序……）還是規劃值，尚未對照硬體確認（`asmc --readiness`、`docs/HARDWARE.md`「目標 profile」）。

### 命令列

和 F7 寫出同一組檔案、用同樣的方式算 WCET（`--fetch-time`：把取指時間算進 WCET，IDE 一律這樣算），並印出同一份摘要：

<!-- check: run session=ta rc=0 -->
```console
$ asmc --artifacts --eeprom --list --map --dbg --hex --fetch-time --summary board.gen.inc main.asm peri.asm -o out/temp_alarm
build summary (profile planning-default)
  result: built, 0 error(s), 0 warning(s)
  readiness: L0, 16 item(s) missing for L2 (asmc --readiness)

sizes
  Main image                             101 / 2048    bytes     4%  ok    (main_capacity_bytes)
  Main code                               29 / 256     bytes    11%  ok    (max_code_bytes)
  Peri image                              33 / 2048    bytes     1%  ok    (peri_capacity_bytes)
  Peri code                               16 / 256     bytes     6%  ok    (max_code_bytes)
  Main SRAM window                        26 / 512     words     5%  ok    (main_image_base_word / main_capacity_bytes)
  Peri SRAM window                         9 / 512     words     1%  ok    (peri_image_base_word / peri_capacity_bytes)
  SRAM (both images)                      35 / 1024    words     3%  ok    (sram_depth_words)
  EEPROM                                 134 / 65536   bytes     0%  ok    (eeprom_capacity)

tables (the fullest first)
  Main MainMoveDesc_32b                   12 / 64      entries  18%  ok    (main_move_depth)
  Peri DeviceMap                           1 / 8       entries  12%  ok    (device_map_depth)
  Peri PeriCsrOneByteDesc_16b              3 / 32      entries   9%  ok    (peri_csr1_depth)
  Main MainBranchDesc_16b                  5 / 64      entries   7%  ok    (main_branch_depth)
  Main MainAluDesc_8b                      3 / 64      entries   4%  ok    (main_alu_depth)
  Peri PeriBranchDesc_16b                  3 / 64      entries   4%  ok    (peri_branch_depth)
  Main MainCsrOneByteDesc_16b              1 / 32      entries   3%  ok    (main_csr1_depth)
  Main MainCsrMultiByteDesc_16b            1 / 32      entries   3%  ok    (main_csrm_depth)
  Peri PeriXferMultiByteDesc_16b           1 / 32      entries   3%  ok    (peri_xferm_depth)
  Main MAIN_CONST_POOL                     4 / 256     bytes     1%  ok    (const_pool_max)
  Peri PeriPublishDesc_16b                 1 / 64      entries   1%  ok    (peri_pub_depth)
  Peri PeriXferOneByteDesc_16b             0 / 32      entries   0%  ok    (peri_xfer1_depth)

WCET (planning values, not a timing signoff)
  convert  take -> check  52905 cycles (21 executing + 52884 fetching)

calls: model inline, max depth 0, 0 procedure(s)

everything fits
Main: code 29 bytes, image 101 bytes -> out/temp_alarm.main.bin
Peri: code 16 bytes, image 33 bytes -> out/temp_alarm.peri.bin
note: 10 profile group(s) are unconfirmed planning values, so the images and timing are planning-only (asmc --profile-gaps)
EEPROM: 134 bytes -> out/temp_alarm.eeprom.bin (main.code @0x0000 32, main.desc @0x0020 65, main.const @0x0061 4, peri.code @0x0065 16, peri.desc @0x0075 16, peri.devmap @0x0085 1)
WCET convert: 52905 cycles (21 executing + 52884 fetching the instructions)
the WCET is planning-only, not a guarantee: readiness is L0 structural (asmc --readiness says what is missing)
readiness: L0 structural (asmc --readiness)
fetch time counted as: I2C EEPROM, one read per region, 400000 Hz; waiting for the other sequencer (shared bus, arbiters) is not counted
```

## 3.5　模擬：虛擬 sensor 與自動檢查的情境腳本

TMP102 的數值來自 3.2 節的虛擬 I2C 模組（`gen temp = table …`），不需要硬體。要確認「整條鏈是對的」，不用自己盯著畫面：**情境腳本**（`.scn`）把模擬跑到某個條件、再檢查數值，全部通過才算 PASS。語法見 `docs/SIM.md` 第 7 節：`run until 運算式 max 週期數`、`expect 運算式 :: 說明`、`inject`……；運算式裡可以用 `slot[i]`、`slot.valid`、`slot.service_id`、`csr[位址]`、`rx[i]`、`scratch[a..b]`、`peri.error`、`now`（目前週期）等。

### 手算預期值

| 溫度 | 暫存器（s16be，0.00390625 °C／格） | 線上順序 | `SHR 4 signed` | `TEMP_Q4_H` `TEMP_Q4_L` | 警報（≥ 480） |
|---|---|---|---|---|---|
| 25 °C | 25 ÷ 0.00390625 = 6400 = 0x1900 | `19 00` | 0x0190 = 400 | `01` `90` | 0 |
| 35 °C | 8960 = 0x2300 | `23 00` | 0x0230 = 560 | `02` `30` | 1 |
| 22 °C | 5632 = 0x1600 | `16 00` | 0x0160 = 352 | `01` `60` | 0 |

### IDE

1. 「專案」面板對 `temp_alarm` 按右鍵 → **新增情境...**（New Scenario…）。存檔對話框「在專案中新增檔案」，輸入 `temp_alarm.scn`。結果：「專案」面板多了 `情境`(Scenarios) → `temp_alarm.scn`，檔案開在編輯區，「輸出」面板 `已把 temp_alarm.scn 加進專案`。輸入下面的內容，`Ctrl+S`。
2. 同樣再新增 `breakpoints.scn`（內容在 3.6 節）。

> IDE 目前**沒有執行情境腳本的按鈕**（「專案」面板只列出它們、可以開啟編輯）。執行請用下面「命令列」的 `asmsim … --scenario temp_alarm.scn`，或 3.9 節的檢查腳本。

**檔案 `temp_alarm.scn`**

<!-- file: temp_alarm.scn -->
```ini
; temp_alarm.scn - checks the whole chain automatically: asmsim --scenario temp_alarm.scn (see the guide, chapter 3).
; The TMP102 of board.achw reads 25 degC, 35 degC from cycle 20,000,000 and 22 degC from cycle 40,000,000 (gen temp = table ... step).

; 1. Peri reads the sensor and publishes the raw register
run until slot.valid max 2000000
expect slot.service_id == 1 :: the result is SID_TEMP_RAW
expect slot[0] == 0x19 && slot[1] == 0x00 :: 25 degC = 6400 = 0x1900, high byte first

; 2. Main converts it, writes the CSRs and decides the alarm (TEMP_ALARM is 0xFF until then)
run until csr[0x132] != 0xFF max 2000000
expect csr[0x130] == 0x90 && csr[0x131] == 0x01 :: 0x1900 >> 4 = 400 = 0x0190 (400 x 0.0625 = 25.0 degC)
expect csr[0x132] == 0 :: 400 < 480 (30 degC): no alarm

; 3. the sensor jumps to 35 degC: the alarm comes on
run until csr[0x132] == 1 max 30000000
expect now >= 20000000 :: not before the sensor changed
expect csr[0x130] == 0x30 && csr[0x131] == 0x02 :: 35 degC = 0x2300 >> 4 = 560 = 0x0230
; 4. back to 22 degC: the alarm goes off again
run until csr[0x132] == 0 max 30000000
expect now >= 40000000 :: not before the sensor changed
expect csr[0x130] == 0x60 && csr[0x131] == 0x01 :: 22 degC = 0x1600 >> 4 = 352 = 0x0160
expect slot.overrun == 0 :: Main took every reading before the next one came
expect peri.error == 0

; 5. the sensor does not answer once (NACK): Peri reports the error and publishes nothing, the next round reads again
inject in 0 nack addr=0x48 count=1
run until peri.error max 1000000
expect peri.error == 1 :: the NACK set the error latch
expect slot.valid == 0 :: and nothing was published
run until slot.valid max 1000000
expect peri.error == 0 :: the next round cleared the latch (PERI_RESET) ...
expect slot[0] == 0x16 && slot[1] == 0x00 :: ... and read 22 degC again
```

| 段落 | 檢查什麼 |
|---|---|
| 1 | Peri 第一次發佈：service id 1、線上 `19 00`（25 °C，高位元組先） |
| 2 | Main 換算後寫的 CSR：0x90、0x01；警報從開機的 0xFF 變成 0（低於門檻）。等「`!= 0xFF`」而不是等「`== 0`」，才能確定 Main 真的寫過 |
| 3 | sensor 跳到 35 °C 後警報變 1，而且**不早於**第 20,000,000 週期 |
| 4 | 降到 22 °C 後警報回到 0；全程沒有掉資料（`slot.overrun == 0`）、沒有 I2C 錯誤 |
| 5 | `inject in 0 nack addr=0x48 count=1`：讓 0x48 的下一筆交易回 NACK。`in 0` 是**相對**時間：從現在（第 4 段停下的週期）起 0 個週期後生效；寫 `inject at 週期` 則是**絕對**週期（第 5 章 5.8 用的寫法）。這裡用相對時間，因為停下的週期事先不知道。Peri 設 error、沒有發佈；下一輪 `PERI_RESET` 清掉 error 並讀到 22 °C |

專案檔現在是最終版：

**檔案 `temp_alarm.acproj`**

<!-- file: temp_alarm.acproj -->
```ini
# AssemblyCoreIDE project
name = temp_alarm
source = board.gen.inc
source = main.asm
source = peri.asm
environment = board.gen.env.cfg
hardware = board.achw
scenario = temp_alarm.scn
scenario = breakpoints.scn
call_model = inline
dataflow = warn
output_dir = out
```

### 命令列

`asmsim` 的參數和專案檔一一對應：原始碼（依序）、`--env` 環境檔、`--scenario`。

<!-- check: run session=ta rc=0 -->
```console
$ asmsim board.gen.inc main.asm peri.asm --env board.gen.env.cfg --scenario temp_alarm.scn
     stop: condition at cycle 67477 (until slot.valid)
ok   line 6: the result is SID_TEMP_RAW
ok   line 7: 25 degC = 6400 = 0x1900, high byte first
     stop: condition at cycle 351357 (until csr[0x132] != 0xFF)
ok   line 11: 0x1900 >> 4 = 400 = 0x0190 (400 x 0.0625 = 25.0 degC)
ok   line 12: 400 < 480 (30 degC): no alarm
     stop: condition at cycle 20691047 (until csr[0x132] == 1)
ok   line 16: not before the sensor changed
ok   line 17: 35 degC = 0x2300 >> 4 = 560 = 0x0230
     stop: condition at cycle 41030737 (until csr[0x132] == 0)
ok   line 20: not before the sensor changed
ok   line 21: 22 degC = 0x1600 >> 4 = 352 = 0x0160
ok   line 22: Main took every reading before the next one came
ok   line 23: peri.error == 0
     stop: condition at cycle 41300636 (until peri.error)
ok   line 28: the NACK set the error latch
ok   line 29: and nothing was published
     stop: condition at cycle 41585132 (until slot.valid)
ok   line 31: the next round cleared the latch (PERI_RESET) ...
ok   line 32: ... and read 22 degC again
scenario: PASS (14 checks, 0 failures)
```

每個 `stop:` 行是一次 `run` 停下的原因與週期；`ok`／`FAIL` 行是一次 `expect`。結束碼：0 = 全部通過，1 = 有檢查失敗（或組譯錯誤、fault）。從週期數可以看出時間：第一筆結果在 67,477 週期（約 2.5 ms，27 MHz），35 °C 的警報在 20,691,047 週期（sensor 在 20,000,000 變化，下一次取樣在 20,250,000，之後 Peri 讀到、Main 處理完）。

**試試看**：把 `app.inc` 的 `TEMP_LIMIT_C` 改成 `20`，重跑：第 2 段的 `400 < 480 (30 degC): no alarm` 會失敗（400 ≥ 320，Main 寫了 1）。改回 30。

## 3.6　除錯：在 Main 和 Peri 各設一個中斷點

### IDE

1. **速度**：除錯工具列有一個速度下拉框（預設 1,000 週期／秒，讓畫面看得到在動）。本專案每條指令要先從 EEPROM 讀數千週期，1,000 週期／秒要等好幾分鐘才到中斷點，所以先選 **全速**（Full speed）。這個設定只影響畫面跑多快，不影響程式的行為與週期數；它是這次 IDE 工作階段的參數，沒有存進專案（要存，用「模擬器參數」視窗存成 `.simparams`）。
2. **Peri 的中斷點**：在「專案」面板雙擊 `peri.asm`，`Ctrl+G` 輸入 `10`（`EXEC_PUB` 那行），按 **F9**（除錯(&D) → 切換中斷點，Debug → Toggle Breakpoint）。行號左邊出現紅點。
3. **Main 的中斷點**：開 `main.asm`，`Ctrl+G` 輸入 `21`（`MOV PERI_RESULT_SLOT[0..1] …`），**F9**。（在沒有程式碼的行——例如 `take:` 那行——按 F9，中斷點會移到下一個有程式碼的行，狀態列左側短暫顯示「該行沒有程式碼：中斷點已移到第 21 行」。）
4. 開面板：**檢視(&V) → 狀態**、**記憶體**、**CSR**（View → State / Memory / CSRs）。
5. 按 **F5**（除錯(&D) → 開始除錯，Debug → Start Debugging）。IDE 先建置，再啟動模擬器；兩個 sequencer 一起跑。**先停在 Peri 的中斷點**：編輯器切到 `peri.asm` 第 10 行，以青色標示（Peri 的目前行；Main 是黃色）。「狀態」面板：
   - 時間 → 週期 `67477`
   - Peri → PC `0x05   peri.asm:10`
   - 結果槽 → 有效 `否`（還沒發佈）
   - 「記憶體」面板選 `rx`：第一列 `19 00 …`——`EXEC_XFER` 已經把 25 °C 的原始值放進 `PERI_RX_BUF`。

![停在 Peri 的中斷點：peri.asm 第 10 行、狀態面板、記憶體面板 rx](guide/figures/debug_peri_breakpoint.png)

6. 再按 **F5**（現在叫「繼續」(Continue)）。**停在 Main 的中斷點**：`main.asm` 第 21 行黃色標示。「狀態」面板：週期 `178110`；Main → PC `0x08   main.asm:21`；結果槽 → 有效 `是`、服務編號 `1`。這表示 Peri 已經發佈、Main 已經用 ALU 確認過 id。
7. **單步 Main**：除錯(&D) → 單步焦點 預設就是「Main 定序器」(Main sequencer)。按 **F10**（單步跳過）7 次，每按一次 Main 前進一行（Peri 同時也在跑）。7 次之後：
   - 編輯器停在 `main.asm` 第 30 行（`check:` 底下第一條 `MOV`）；「狀態」面板 Main → PC `0x10   main.asm:30`，週期 `263214`。
   - 「狀態」面板 ALU → ALU_OUT `0x00000190  (400)`：右移的結果，400 × 0.0625 = 25.0 °C。
   - 「記憶體」面板選 `scratch`：位移 08 那一列是 `00 19 90 01 …`（交換後的 0x1900、換算後的 0x0190）。
   - 「CSR」面板：`TEMP_Q4_L  0x130  0x90`、`TEMP_Q4_H  0x131  0x01`，`TEMP_ALARM  0x132  0xFF`（還沒判斷門檻）。
   - 結果槽 → 有效 `否`：第 21 行的 MOV 已經取用了結果。
   - 從第 6 步到這裡花了 263,214 − 178,110 = 85,104 週期，比 3.4 節的 WCET 52,905 長：差的就是 Main 等 Peri 用完共用 I2C 匯流排的時間（WCET 不算它）。
8. 想看門檻判斷，可以用 **除錯(&D) → 執行到運算式成立…**（Run Until Expression…），輸入 `csr[0x132] != 0xFF`：停下時 CSR 面板的 `TEMP_ALARM` 是 `0x00`。最後按 **停止**（Shift+F5，除錯(&D) → 停止）。中斷點保留著，3.7 節還要用。

![停在 Main 單步 7 次之後：State 面板 ALU_OUT 400、CSR 面板](guide/figures/debug_main_stepped.png)

### 命令列

情境腳本也能設中斷點、單步：`break main:標籤`／`break peri:標籤`、`run`（碰到中斷點就停）、`expect_stop breakpoint`、`expect_pc`、`step main 7`、`delete 編號`。下面這個檔案就是上面的 IDE 操作：

**檔案 `breakpoints.scn`**

<!-- file: breakpoints.scn -->
<!-- check@2: run session=ta rc=0 -->
```ini
; breakpoints.scn - the debugging session of the guide (chapter 3, step 6) as a script: a breakpoint in Peri and one in Main,
; stop, look at the state, step, go on. In the IDE the same is F9 on the two lines, F5, F10 / F11 and the State / Memory panels.

break peri:publish                                ; Peri: before EXEC_PUB
break main:take                                   ; Main: before it consumes the result slot

run 5000000
expect_stop breakpoint
expect_pc peri publish
expect rx[0] == 0x19 && rx[1] == 0x00 :: EXEC_XFER has put the raw temperature into PERI_RX_BUF
expect slot.valid == 0 :: not published yet

run 5000000
expect_stop breakpoint
expect_pc main take
expect slot.valid == 1 && slot.service_id == 1 :: Peri has published, Main has checked the id
step main 7
expect_pc main check
expect scratch[10..11] == 400 :: after the conversion: 400 steps of 0.0625 degC = 25.0 degC
expect csr[0x130] == 0x90 && csr[0x131] == 0x01 :: and WRITE_SP has written the CSRs
expect slot.valid == 0 :: the MOV from the slot consumed the result

delete 1
delete 2
run until csr[0x132] != 0xFF max 2000000
expect csr[0x132] == 0 :: 25 degC is below the limit
```

```console
$ asmsim board.gen.inc main.asm peri.asm --env board.gen.env.cfg --scenario breakpoints.scn
     breakpoint 1 at peri:publish (pc 5)
     breakpoint 2 at main:take (pc 8)
     stop: breakpoint at cycle 67477 (Peri breakpoint at pc 5)
ok   line 8: stop reason is breakpoint (was breakpoint)
ok   line 9: Peri pc is publish (was 5)
ok   line 10: EXEC_XFER has put the raw temperature into PERI_RX_BUF
ok   line 11: not published yet
     stop: breakpoint at cycle 178110 (Main breakpoint at pc 8)
ok   line 14: stop reason is breakpoint (was breakpoint)
ok   line 15: Main pc is take (was 8)
ok   line 16: Peri has published, Main has checked the id
     stop: instr_limit at cycle 178110 (stepped)
     stop: instr_limit at cycle 192699 (stepped)
     stop: instr_limit at cycle 207288 (stepped)
     stop: instr_limit at cycle 221877 (stepped)
     stop: instr_limit at cycle 234644 (stepped)
     stop: instr_limit at cycle 249233 (stepped)
     stop: instr_limit at cycle 263214 (stepped)
ok   line 18: Main pc is check (was 16)
ok   line 19: after the conversion: 400 steps of 0.0625 degC = 25.0 degC
ok   line 20: and WRITE_SP has written the CSRs
ok   line 21: the MOV from the slot consumed the result
     stop: condition at cycle 351357 (until csr[0x132] != 0xFF)
ok   line 26: 25 degC is below the limit
scenario: PASS (12 checks, 0 failures)
```

停下的週期（67477、178110、263214）和 IDE 的「狀態」面板一樣：兩邊用的是同一個模擬器。

## 3.7　虛擬 TMP102：確認程式讀得到它、改它的值

3.2 節建立的虛擬 sensor 是 `[device tmp102]`（`kind = virtual`）。本節用三種方式確認 Peri 真的在讀它，再把溫度改掉，看整條鏈跟著變。（裝置模型與所有鍵的完整參考詳見第 5 章；本節只用到 `gen` 一個鍵。）

### IDE：ISA Top 的裝置卡片

1. 按 **Ctrl+Shift+M**（除錯(&D) → 模擬器，Debug → Simulator）。多出「模擬器」(Simulator) 分頁，上半是 ISA Top 架構圖；圖的下方有一張 **tmp102 的卡片**（環境檔裡每個 `kind = virtual` 的裝置一張，一條線從 i2cm_top 接到卡片區）。還沒開始除錯時卡片寫：標題 `tmp102  0x48`、標記「虛擬」、`TMP102 (溫度)`、「最近」`-`、`temp  - degC`、最下面「開始 Debug（F5）後顯示數值」。
2. 3.6 節的兩個中斷點還在。按 **F5**：停在 Peri 的中斷點（`peri.asm` 第 10 行，週期 67477）。卡片變成：
   - 「最近」`R 0x00 x2 : 19 00`——Peri 剛才那筆 `EXEC_XFER`：讀（R）、暫存器 0x00、2 byte、裝置回了 `19 00`。
   - `temp  25.00 degC`——**如果現在讀**會得到的溫度。
   - `XFER 1 次   NACK 0   @40729`——這個位址被讀過 1 次、沒有 NACK，最近一筆在週期 40729 完成。
   - 同時「記憶體」面板選 `rx`，第一列是 `19 00`：程式收到的就是卡片上的那兩個 byte。
   - 滑鼠停在卡片上，提示列出 `temp = 25.00 degC   (table)`（產生器種類）。
3. 按 **Shift+F5** 停止。

![模擬器分頁：ISA Top 下方的 tmp102 卡片，最近 R 0x00 x2 : 19 00、temp 25.00 degC](guide/figures/isatop_tmp102_card.png)

### IDE：把溫度改成 31 °C

25 °C 低於門檻 30 °C，所以開機後警報是 0。把開始的溫度改成 31 °C，警報應該一開始就是 1：31 ÷ 0.00390625 = 7936 = 0x1F00 → Peri 讀到 `1F 00` → `SHR 4` = 0x01F0 = 496 ≥ 480。

1. 點 ISA Top 上的 tmp102 卡片（提示「點一下：在硬體設計器中顯示」），或切到「硬體: board.achw」頁籤點樹上的 `tmp102  0x48  - DeviceMap 0`。右邊是裝置表單。
2. 在暫存器表 `gen | temp | table 0:25, 20000000:35, 40000000:22 step` 那一列，雙擊「數值」，把 `0:25` 改成 `0:31`，按 Enter。「產生的環境檔」分頁的那一行立刻變成 `gen temp = table 0:31, 20000000:35, 40000000:22 step`；「問題」仍是「沒有問題」。按 **Ctrl+S**。
3. 按 **F5**（IDE 先重新建置，模擬器用新的環境）。停在 Peri 的中斷點：卡片「最近」`R 0x00 x2 : 1F 00`、`temp  31.00 degC`；「記憶體」面板 `rx` 是 `1F 00`。
4. **除錯(&D) → 移除所有中斷點**（Remove All Breakpoints），然後 **除錯(&D) → 執行到運算式成立…**，輸入 `csr[0x132] != 0xFF`、確定。停在週期 351357，「CSR」面板：`TEMP_Q4_L  0x130  0xF0`、`TEMP_Q4_H  0x131  0x01`、`TEMP_ALARM  0x132  0x01`——Main 換算成 0x01F0 = 496（31.0 °C），≥ 480，警報 1。
5. **Shift+F5** 停止。**改回來**：數值改回 `table 0:25, 20000000:35, 40000000:22 step`，**Ctrl+S**。（後面的步驟與 `guide/example` 都是 25 °C 的版本；不改回來，3.9 節的檢查會說 `board.achw` 和範例不同。）

### 命令列：錄下交易、看結果

`asmsim --record` 把裝置回答的每一筆 I2C 交易寫進一個錄製檔（`docs/SIM.md` 4e），`--dump` 印出停下時的狀態。在 25 °C 的版本（3.4 節建置後已有 `out/`）：

<!-- check: run session=ta -->
```console
$ asmsim board.gen.inc main.asm peri.asm --env board.gen.env.cfg --cycles 400000 --record out/tmp102.rec
stopped: cycle limit at cycle 400000
$ grep tmp102 out/tmp102.rec
#! device = tmp102 addr=0x48 kind=virtual
40729 tmp102 R 0x00/1 2 ack 19 00 src=sim
330689 tmp102 R 0x00/1 2 ack 19 00 src=sim
$ asmsim board.gen.inc main.asm peri.asm --env board.gen.env.cfg --until "csr[0x132] != 0xFF" --dump | grep "csr\[0x13"
stopped: condition at cycle 351357 - until csr[0x132] != 0xFF
csr[0x130]: 144
csr[0x131]: 1
csr[0x132]: 0
```

`grep tmp102 out/tmp102.rec` 只列出錄製檔裡含 `tmp102` 的行（Windows 的命令提示字元用 `findstr tmp102 out\tmp102.rec`）；最後一條指令的 `| grep "csr\[0x13"` 只留下 `--dump` 輸出中 CSR 0x130～0x13F 那幾行（Windows：`| findstr "csr\[0x13"`）。錄製檔每列是「完成的週期、裝置、R／W、暫存器／位址長度、長度、ack、回傳的 byte、來源」：週期 40729 那一筆和 ISA Top 卡片的「最近」一樣。`--dump` 的 CSR 是十進位：144 = 0x90、1，警報 0。

改值：用編輯器把 `board.achw` 裡裝置那一行的 `0:25` 改成 `0:31`，**重新產生**兩個檔案（模擬器讀的是 `board.gen.env.cfg`，不是 `.achw`），再跑一次：

<!-- check: edit session=ta file=board.achw replace="table 0:25," with="table 0:31," -->
<!-- check: run session=ta -->
```console
$ asmhw gen board.achw
wrote board.gen.inc and board.gen.env.cfg
$ asmsim board.gen.inc main.asm peri.asm --env board.gen.env.cfg --cycles 400000 --record out/tmp102.rec
stopped: cycle limit at cycle 400000
$ grep tmp102 out/tmp102.rec
#! device = tmp102 addr=0x48 kind=virtual
40729 tmp102 R 0x00/1 2 ack 1F 00 src=sim
330689 tmp102 R 0x00/1 2 ack 1F 00 src=sim
$ asmsim board.gen.inc main.asm peri.asm --env board.gen.env.cfg --until "csr[0x132] != 0xFF" --dump | grep "csr\[0x13"
stopped: condition at cycle 351357 - until csr[0x132] != 0xFF
csr[0x130]: 240
csr[0x131]: 1
csr[0x132]: 1
```

交易變成 `1F 00`，CSR 是 240 = 0xF0、1，警報 1。情境腳本是用 25 °C 寫的，現在當然失敗——這也表示腳本真的在檢查 sensor 的值：

<!-- check: run session=ta rc=1 -->
```console
$ asmsim board.gen.inc main.asm peri.asm --env board.gen.env.cfg --scenario temp_alarm.scn
     stop: condition at cycle 67477 (until slot.valid)
ok   line 6: the result is SID_TEMP_RAW
FAIL line 7: 25 degC = 6400 = 0x1900, high byte first   [slot[0] == 0x19 && slot[1] == 0x00 is false]
     stop: condition at cycle 351357 (until csr[0x132] != 0xFF)
FAIL line 11: 0x1900 >> 4 = 400 = 0x0190 (400 x 0.0625 = 25.0 degC)   [csr[0x130] == 0x90 && csr[0x131] == 0x01 is false]
FAIL line 12: 400 < 480 (30 degC): no alarm   [csr[0x132] == 0 is false]
     stop: condition at cycle 358044 (until csr[0x132] == 1)
FAIL line 16: not before the sensor changed   [now >= 20000000 is false]
FAIL line 17: 35 degC = 0x2300 >> 4 = 560 = 0x0230   [csr[0x130] == 0x30 && csr[0x131] == 0x02 is false]
     stop: cycle_limit at cycle 30358044
FAIL line 20: not before the sensor changed   [now >= 40000000 is false]
FAIL line 21: 22 degC = 0x1600 >> 4 = 352 = 0x0160   [csr[0x130] == 0x60 && csr[0x131] == 0x01 is false]
ok   line 22: Main took every reading before the next one came
ok   line 23: peri.error == 0
     stop: condition at cycle 30549657 (until peri.error)
ok   line 28: the NACK set the error latch
ok   line 29: and nothing was published
     stop: condition at cycle 30834153 (until slot.valid)
ok   line 31: the next round cleared the latch (PERI_RESET) ...
FAIL line 32: ... and read 22 degC again   [slot[0] == 0x16 && slot[1] == 0x00 is false]
scenario: FAIL (14 checks, 8 failures)
```

（第 3 段 `run until csr[0x132] == 1` 在 358044 就成立，因為警報從一開始就是 1；第 4 段等不到 0，跑滿 3000 萬週期後停在 `cycle_limit`。）把 `0:31` 改回 `0:25`、再 `asmhw gen board.achw` 一次，情境腳本又全部 PASS。

## 3.8　EEPROM 燒錄檔與反組譯驗證

硬體的兩個 Decoder 從 I2C EEPROM 讀指令：opcode、描述子、常數、DeviceMap 分在六個區域（`docs/EEPROM.md`）。建置（F7 或 `asmc --eeprom`）已經寫出燒錄檔；本節確認它**正確**（反組譯得回同一個程式、符合規格）而且**就是我們的程式**（逐 byte 比對）。

### IDE

1. **建置(&B) → 產生 EEPROM 燒錄檔…**（Build → Build the EEPROM Image…）。開啟「EEPROM」視窗的「產生燒錄檔」頁：表格列出六個區域與位址暫存器——`main.code` 0x0000 32 byte、`main.desc` 0x0020 65、`main.const` 0x0061 4、`peri.code` 0x0065 16、`peri.desc` 0x0075 16、`peri.devmap` 0x0085 1；上方 `EEPROM 使用 134 / 65536 byte · I2C 位址 0x50 · 記憶體位址 2 byte`；「寫到：」預設 `…/out/temp_alarm.eeprom.bin`。按「產生燒錄檔」：下方列出「已寫出：」與四個檔案（`.eeprom.bin`、`.eeprom.hex`、`.eeprom.json`、`.eeprom.sym`）。

![EEPROM 視窗「產生燒錄檔」頁](guide/figures/eeprom_build.png)

2. 切到「反組譯燒錄檔」頁（Disassemble an image）。按「瀏覽…」選 `out/temp_alarm.eeprom.bin`（旁邊要有 `.eeprom.json`），「使用符號檔的名稱」預設已勾選，按「反組譯」。上方綠字「✔ 符合規格的程式：每個 byte 都正確解碼，組譯器沒有發現錯誤，而且組回完全相同的燒錄檔。」與「Main：程式碼 29 byte，位於 0x0000 · Peri：程式碼 16 byte，位於 0x0065 · 名稱來自 temp_alarm.eeprom.sym。」；文字區是從燒錄檔反推回來的 Main 與 Peri 組合語言（標籤、CSR、服務、裝置都還原了名稱）。
3. 切到「驗證燒錄檔」頁（Verify an image），選同一個檔案，按「驗證」：綠字「✔ 燒錄檔和程式一致：比對了 134 byte，沒有不同，每條指令都解回原始碼。」。
4. **故意弄壞一份**看看驗證抓不抓得到（這一步用命令列做，IDE 不改燒錄檔）：

<!-- check: edit session=ta file=board.achw replace="table 0:31," with="table 0:25," -->
<!-- check: cmd session=ta before="asmhw gen board.achw" outputs=0 -->
```bash
python3 -c "d=bytearray(open('out/temp_alarm.eeprom.bin','rb').read()); d[0x63]=0x40; open('out/broken.eeprom.bin','wb').write(d)"
cp out/temp_alarm.eeprom.json out/broken.eeprom.json
```

   這兩行做的事：把 `out/temp_alarm.eeprom.bin` 複製成 `out/broken.eeprom.bin`，並把位址 0x63 的 byte 改成 0x40；再把位址對照表 `.eeprom.json` 也複製一份給它。第一行用 Python 3（Windows 的發佈資料夾不附 Python；沒有的話，用任何十六進位編輯器複製檔案後改那一個 byte 也一樣），第二行在 Windows 的命令提示字元寫成 `copy out\temp_alarm.eeprom.json out\broken.eeprom.json`。

   0x63 是 Const Pool 裡門檻 480（0x01E0，little-endian `E0 01`）的低位元組；改成 0x40 之後門檻變成 0x0140 = 320（20 °C）。在「驗證燒錄檔」頁選 `out/broken.eeprom.bin` → 「驗證」：紅字「✘ 燒錄檔和程式不一致：134 byte 中有 1 byte 不同，1 條指令解出的內容不一樣。」；表格第一列是那條指令（Main 011，應該是 `… ; const E0 01`，燒錄檔裡是 `… ; const 40 01`），第二列是那個 byte（`main.const`、`0x0063`、`E0`、`40`）。雙擊指令那一列會跳到 `main.asm` 第 31 行。

![EEPROM 視窗「驗證燒錄檔」頁：broken.eeprom.bin 不一致](guide/figures/eeprom_verify_broken.png)

> 注意：這份壞掉的燒錄檔**反組譯檢查仍然會通過**——它還是一個合法、符合規格的程式，只是門檻不同。「反組譯」回答「這是不是一個正確的程式」，「驗證」回答「這是不是**我的**程式」，兩個都要做。

### 命令列

反組譯並做三項檢查（解碼、規格、組回同一份燒錄檔）；旁邊的 `.eeprom.sym` 提供名稱：

<!-- check: run session=ta rc=0 -->
```console
$ asmdis --eeprom out/temp_alarm.eeprom.bin --check
check: OK - 0 decode error(s), 0 spec error(s), 0 warning(s), it assembles to the identical image
; disassembled from out/temp_alarm.eeprom.bin, names from out/temp_alarm.eeprom.sym
; names from the symbol file
.csr TEMP_Q4_L = 0x130
.csr TEMP_ALARM = 0x132
.csr PERI_CTRL = 0x302
.csr PERI_TPER = 0x310
.csr PERI_TPER_H = 0x311
.service SID_TEMP_RAW = 1
; asmcore disassembly: Main, 29 bytes of code
.main
.const __pool db 0x01, 0x00, 0xE0, 0x01
wait:
    BR.COND PERI_RESULT_VALID, dispatch
    JMP wait
dispatch:
    MOV PERI_RESULT_META[0..1] -> ALU_OPA
    MOV MAIN_CONST_POOL[0..1] -> MAIN_SCRATCHPAD[20..21]
    MOV MAIN_SCRATCHPAD[20..21] -> ALU_OPB
    ALU CMP.EQ unsigned
    BR.COND ALU_CMP_TRUE, take
    JMP drop
take:
    MOV PERI_RESULT_SLOT[0..1] -> MAIN_SCRATCHPAD[0..1]
    MOV MAIN_SCRATCHPAD[1] -> MAIN_SCRATCHPAD[8]
    MOV MAIN_SCRATCHPAD[0] -> MAIN_SCRATCHPAD[9]
    MOV MAIN_SCRATCHPAD[8..9] -> ALU_OPA
    ALU SHR 4 signed
    MOV ALU_OUT[0..1] -> MAIN_SCRATCHPAD[10..11]
    EXEC_CSR WRITE_SP TEMP_Q4_L, len=2, ptr=10
check:
    MOV MAIN_SCRATCHPAD[10..11] -> ALU_OPA
    MOV MAIN_CONST_POOL[2..3] -> MAIN_SCRATCHPAD[16..17]
    MOV MAIN_SCRATCHPAD[16..17] -> ALU_OPB
    ALU CMP.GE signed
    BR.COND ALU_CMP_TRUE, too_hot
    EXEC_CSR WRITE8 TEMP_ALARM, 0x00
    JMP wait
too_hot:
    EXEC_CSR WRITE8 TEMP_ALARM, 0x01
    JMP wait
drop:
    MOV PERI_RESULT_SLOT[0] -> MAIN_SCRATCHPAD[12]
    JMP wait

; asmcore disassembly: Peri, 16 bytes of code
.peri
.devmap 0, I2C, 0x48, DEV_TMP102
service_start:
    EXEC_CSR SET8 PERI_CTRL, 0x04
    EXEC_XFER READ dev=DEV_TMP102, len=2, ptr=0, ext=[0x00]
    BR.IF_ERROR finish
publish:
    EXEC_PUB service=SID_TEMP_RAW, src=0, len=2
finish:
    EXEC_CSR SET8 PERI_CTRL, 0x01
    EXEC_CSR WRITE8 PERI_TPER, 0xFF
    EXEC_CSR WRITE8 PERI_TPER_H, 0xFF
    EXEC_CSR SET8 PERI_CTRL, 0x08
rest:
    BR.IF_TIMER_NOT_DONE rest
    JMP service_start
```

逐 byte 驗證（不一致時結束碼 1，可放進燒錄前後的檢查腳本）：

<!-- check@2: run session=ta rc=1 -->
<!-- check: run session=ta rc=0 -->
```console
$ asmsim board.gen.inc main.asm peri.asm --verify-eeprom out/temp_alarm.eeprom.bin
EEPROM image out/temp_alarm.eeprom.bin (134 bytes) against board.gen.inc:
OK: 134 byte(s) compared, 0 differ, 0 instruction(s) differ
```

```console
$ asmsim board.gen.inc main.asm peri.asm --verify-eeprom out/broken.eeprom.bin
EEPROM image out/broken.eeprom.bin (134 bytes) against board.gen.inc:
  main.const   @0063  expected E0, burned 40
  Main 011 @0011: decodes to  MOV MAIN_CONST_POOL[2..3] -> MAIN_SCRATCHPAD[16..17]   ; const 40 01
               should be   MOV MAIN_CONST_POOL[2..3] -> MAIN_SCRATCHPAD[16..17]   ; const E0 01   ; MOV CONST(TEMP_LIMIT_Q4)    -> MAIN_SCRATCHPAD[16..17]
MISMATCH: 134 byte(s) compared, 1 differ, 1 instruction(s) differ
```

讓模擬器**直接執行燒錄檔**（Decoder 從這些 byte 取指令，原始碼只用來對照）：好的燒錄檔通過情境腳本，壞的那份在門檻相關的檢查上失敗——20 °C 的門檻讓 25 °C 就觸發警報：

<!-- check@2: run session=ta rc=1 -->
<!-- check: run session=ta rc=0 -->
```console
$ asmsim board.gen.inc main.asm peri.asm --env board.gen.env.cfg --eeprom out/temp_alarm.eeprom.bin --scenario temp_alarm.scn
...
ok   line 31: the next round cleared the latch (PERI_RESET) ...
ok   line 32: ... and read 22 degC again
scenario: PASS (14 checks, 0 failures)
```

```console
$ asmsim board.gen.inc main.asm peri.asm --env board.gen.env.cfg --eeprom out/broken.eeprom.bin --scenario temp_alarm.scn
     stop: condition at cycle 67477 (until slot.valid)
ok   line 6: the result is SID_TEMP_RAW
ok   line 7: 25 degC = 6400 = 0x1900, high byte first
     stop: condition at cycle 351357 (until csr[0x132] != 0xFF)
ok   line 11: 0x1900 >> 4 = 400 = 0x0190 (400 x 0.0625 = 25.0 degC)
FAIL line 12: 400 < 480 (30 degC): no alarm   [csr[0x132] == 0 is false]
     stop: condition at cycle 358044 (until csr[0x132] == 1)
FAIL line 16: not before the sensor changed   [now >= 20000000 is false]
FAIL line 17: 35 degC = 0x2300 >> 4 = 560 = 0x0230   [csr[0x130] == 0x30 && csr[0x131] == 0x02 is false]
     stop: cycle_limit at cycle 30358044
FAIL line 20: not before the sensor changed   [now >= 40000000 is false]
FAIL line 21: 22 degC = 0x1600 >> 4 = 352 = 0x0160   [csr[0x130] == 0x60 && csr[0x131] == 0x01 is false]
ok   line 22: Main took every reading before the next one came
ok   line 23: peri.error == 0
     stop: condition at cycle 30549657 (until peri.error)
ok   line 28: the NACK set the error latch
ok   line 29: and nothing was published
     stop: condition at cycle 30834153 (until slot.valid)
ok   line 31: the next round cleared the latch (PERI_RESET) ...
FAIL line 32: ... and read 22 degC again   [slot[0] == 0x16 && slot[1] == 0x00 is false]
scenario: FAIL (14 checks, 6 failures)
```

`--decoded` 列出 Decoder 從 EEPROM 解出的每一條指令、它的 EEPROM 位址與 byte、讀它要花的 I2C 週期，以及原始碼（和組譯器產生的不同時行首標 `!!`）：

<!-- check: run session=ta rc=0 -->
```console
$ asmsim board.gen.inc main.asm peri.asm --env board.gen.env.cfg --cycles 70000 --decoded
stopped: cycle limit at cycle 70000
Main (decoded from the EEPROM; the number is the cycles of reading it over the I2C bus):
     000  @0000  40        BR.COND PERI_RESULT_VALID, dispatch               6687  ; BR.COND PERI_RESULT_VALID, dispatch
     001  @0001  41        JMP wait                                          6687  ; JMP wait
     002  @0002  80        MOV PERI_RESULT_META[0..1] -> ALU_OPA             7902  ; MOV PERI_RESULT_META[0..1]  -> ALU_OPA
     003  @0003  81        MOV MAIN_CONST_POOL[0..1] -> MAIN_SCRATCHPAD[20..21]   ; const 01 00   11549  ; MOV CONST(SID_TEMP_RAW)     -> MAIN_SCRATCHPAD[20..21]
     004  @0004  82        MOV MAIN_SCRATCHPAD[20..21] -> ALU_OPB            7902  ; MOV MAIN_SCRATCHPAD[20..21] -> ALU_OPB
     005  @0005  C0        ALU CMP.EQ unsigned                               6080  ; ALU CMP.EQ unsigned
     006  @0006  42        BR.COND ALU_CMP_TRUE, take                        6687  ; BR.COND ALU_CMP_TRUE, take
     007  @0007  43        JMP drop                                          6687  ; JMP drop
     008  @0008  83        MOV PERI_RESULT_SLOT[0..1] -> MAIN_SCRATCHPAD[0..1]    7902  ; MOV PERI_RESULT_SLOT[0..1]  -> MAIN_SCRATCHPAD[0..1]
     009  @0009  84        MOV MAIN_SCRATCHPAD[1] -> MAIN_SCRATCHPAD[8]      7902  ; MOV MAIN_SCRATCHPAD[1..1]   -> MAIN_SCRATCHPAD[8..8]
     00A  @000A  85        MOV MAIN_SCRATCHPAD[0] -> MAIN_SCRATCHPAD[9]      7902  ; MOV MAIN_SCRATCHPAD[0..0]   -> MAIN_SCRATCHPAD[9..9]
     00B  @000B  86        MOV MAIN_SCRATCHPAD[8..9] -> ALU_OPA              7902  ; MOV MAIN_SCRATCHPAD[8..9]   -> ALU_OPA
     00C  @000C  C1        ALU SHR 4 signed                                  6080  ; ALU SHR 4 signed
     00D  @000D  87        MOV ALU_OUT[0..1] -> MAIN_SCRATCHPAD[10..11]      7902  ; MOV ALU_OUT[0..1]           -> MAIN_SCRATCHPAD[10..11]
     00E  @000E  20 30     EXEC_CSR WRITE_SP 0x130, len=2, ptr=10            7294  ; EXEC_CSR WRITE_SP TEMP_Q4_L, len=2, ptr=10
     010  @0010  88        MOV MAIN_SCRATCHPAD[10..11] -> ALU_OPA            7902  ; MOV MAIN_SCRATCHPAD[10..11] -> ALU_OPA
     011  @0011  89        MOV MAIN_CONST_POOL[2..3] -> MAIN_SCRATCHPAD[16..17]   ; const E0 01   11549  ; MOV CONST(TEMP_LIMIT_Q4)    -> MAIN_SCRATCHPAD[16..17]
     012  @0012  8A        MOV MAIN_SCRATCHPAD[16..17] -> ALU_OPB            7902  ; MOV MAIN_SCRATCHPAD[16..17] -> ALU_OPB
     013  @0013  C2        ALU CMP.GE signed                                 6080  ; ALU CMP.GE signed
     014  @0014  44        BR.COND ALU_CMP_TRUE, too_hot                     6687  ; BR.COND ALU_CMP_TRUE, too_hot
     015  @0015  00 00     EXEC_CSR WRITE8 0x132, 0x00                       7294  ; EXEC_CSR WRITE8 TEMP_ALARM, 0
     017  @0017  41        JMP wait                                          6687  ; JMP wait
     018  @0018  00 01     EXEC_CSR WRITE8 0x132, 0x01                       7294  ; EXEC_CSR WRITE8 TEMP_ALARM, 1
     01A  @001A  41        JMP wait                                          6687  ; JMP wait
     01B  @001B  8B        MOV PERI_RESULT_SLOT[0] -> MAIN_SCRATCHPAD[12]    7902  ; MOV PERI_RESULT_SLOT[0..0]  -> MAIN_SCRATCHPAD[12..12]
     01C  @001C  41        JMP wait                                          6687  ; JMP wait
Peri (decoded from the EEPROM; the number is the cycles of reading it over the I2C bus):
     000  @0065  00 04     EXEC_CSR SET8 0x302, 0x04                         7294  ; EXEC_CSR SET8 PERI_CTRL, PERI_RESET
     002  @0067  E0 00     EXEC_XFER READ dev=0, len=2, ptr=0, ext=[0x00]   10334  ; EXEC_XFER READ dev=DEV_TMP102, len=2, ptr=0, ext=[TMP102_TEMP]
     004  @0069  40        BR.IF_ERROR finish                                6687  ; BR.IF_ERROR finish
     005  @006A  80        EXEC_PUB service=1, src=0, len=2                  6687  ; EXEC_PUB service=SID_TEMP_RAW, src=0, len=2
     006  @006B  00 01     EXEC_CSR SET8 0x302, 0x01                         7294  ; EXEC_CSR SET8 PERI_CTRL, PERI_DONE
     008  @006D  01 FF     EXEC_CSR WRITE8 0x310, 0xFF                       7294  ; EXEC_CSR WRITE8 PERI_TPER, 0xFF
     00A  @006F  02 FF     EXEC_CSR WRITE8 0x311, 0xFF                       7294  ; EXEC_CSR WRITE8 PERI_TPER_H, 0xFF
     00C  @0071  00 08     EXEC_CSR SET8 0x302, 0x08                         7294  ; EXEC_CSR SET8 PERI_CTRL, PERI_TIMER_START
     00E  @0073  41        BR.IF_TIMER_NOT_DONE rest                         6687  ; BR.IF_TIMER_NOT_DONE rest
     00F  @0074  42        JMP service_start                                 6687  ; JMP service_start
0 instruction(s) differ from what the assembler produced; problems in the bytes: A 0, B 0
```

## 3.9　一鍵重新檢查整個範例

`guide/check_example.py` 把本章的命令列步驟全部做一次：本章每個標了「**檔案 `名稱`**」的程式碼區塊和 `guide/example/temp_alarm/` 的檔案逐字相同，而且範例的每個檔案本章都有列出；`asmhw check`、產生的兩個檔案是最新的；建置 0 錯誤 0 警告；兩個邏輯映像與 EEPROM 燒錄檔反組譯回同一份；`--verify-eeprom`；每個情境腳本分別從原始碼和從燒錄檔執行都 PASS。

<!-- check: run repo rc=0 -->
```console
$ python3 guide/check_example.py
chapter code blocks
  PASS  block 'board.achw' is identical to example/temp_alarm/board.achw
  PASS  block 'board.gen.inc' is identical to example/temp_alarm/board.gen.inc
  PASS  block 'board.gen.env.cfg' is identical to example/temp_alarm/board.gen.env.cfg
  PASS  block 'peri.asm' is identical to example/temp_alarm/peri.asm
  PASS  block 'app.inc' is identical to example/temp_alarm/app.inc
  PASS  block 'main.asm' is identical to example/temp_alarm/main.asm
  PASS  block 'temp_alarm.scn' is identical to example/temp_alarm/temp_alarm.scn
  PASS  block 'temp_alarm.acproj' is identical to example/temp_alarm/temp_alarm.acproj
  PASS  block 'breakpoints.scn' is identical to example/temp_alarm/breakpoints.scn
  PASS  the chapter shows every file of the example (9 marked block(s), 9 file(s))

temp_alarm
  PASS  hardware description board.achw is valid (asmhw check)
  PASS  board.gen.inc is what board.achw generates (asmhw gen)
  PASS  board.gen.env.cfg is what board.achw generates (asmhw gen)
  PASS  builds with 0 errors and 0 warnings (asmc)
  PASS  main image -> asmdis -> the same image
  PASS  peri image -> asmdis -> the same image
  PASS  EEPROM image -> asmdis (with names) -> spec check -> the same image
  PASS  the EEPROM image is what the program burns (asmsim --verify-eeprom)
  PASS  scenario temp_alarm.scn (sources)
  PASS  scenario temp_alarm.scn (EEPROM image)
  PASS  scenario breakpoints.scn (sources)
  PASS  scenario breakpoints.scn (EEPROM image)

OK      0 failure(s)
```

這個腳本是**開發與驗證用**的，需要 Python 3（只用標準函式庫）：Rocky Linux 8 內建 `python3`；Windows 的發佈資料夾**不附** Python，要另外安裝。它隨 `guide/` 一起安裝，不需要原始碼：

- Windows：`python <發佈資料夾>\guide\check_example.py`（例如 `python D:\Tools\AssemblyCore\guide\check_example.py`）
- Rocky Linux：`python3 /usr/lib64/assemblycore-ide/guide/check_example.py`

工具的位置自動尋找（`guide/` 旁邊的建置資料夾 `build/`、RPM 的 `bin/`、發佈資料夾本身，最後是 `PATH`）；要指定時加 `--bin-dir 資料夾`。腳本只在暫存資料夾裡建置，不會寫入 `guide/`，所以唯讀的安裝位置也能執行。任何一項失敗時印出 `FAIL` 與細節，結束碼 1。上面的輸出是在原始碼樹裡執行 `python3 guide/check_example.py` 的結果。

## 3.10　這一章用到的東西

| 步驟 | IDE | 命令列 |
|---|---|---|
| 新增專案 | 檔案 → 新增專案…（範本「Peri 讀取、Main 使用」） | 建立資料夾與 `.acproj` |
| 板子描述 | 檔案 → 硬體 → 新增硬體描述…；硬體設計器 | `asmhw check`／`asmhw gen board.achw` |
| 加檔案 | 專案面板右鍵 → 新增原始碼檔案…／新增情境…；檔案 → 新增檔案… | 編輯器 |
| 建置 | F7；建置摘要面板 | `asmc --artifacts --eeprom --list --map --dbg --hex --fetch-time --summary …` |
| 模擬與自動檢查 | （情境腳本沒有執行按鈕） | `asmsim … --env … --scenario …` |
| 除錯 | F9、F5、F10；狀態／記憶體／CSR 面板；速度下拉「全速」 | 情境腳本的 `break`、`step`、`expect_pc` |
| 虛擬 sensor | 模擬器分頁（Ctrl+Shift+M）的裝置卡片；硬體設計器改 `gen` 一列 | `asmsim --record`、`--dump`；改 `.achw` 後 `asmhw gen` |
| EEPROM | 建置 → 產生／驗證／反組譯 EEPROM 燒錄檔… | `asmdis --eeprom … --check`、`asmsim --verify-eeprom`、`asmsim --eeprom` |

# 第 4 章 積木拼接

這一章教你不用打組譯器文字，改用「拼積木」寫程式。內容依序是：積木程式是什麼、怎麼開啟、畫布與工具箱長什麼樣子、每一類積木、怎麼拖曳與接合、怎麼改參數、文字與積木怎麼互轉、怎麼建置與執行，以及執行時積木上看得到的「數值／閃動／熱度」。最後用一個小程式從頭拼到尾，並用命令列工具 `asmblk`、`asmc`、`asmsim` 證明它真的能組譯、能跑出正確結果。

> 本章的介面文字以繁體中文介面為準，括號內是英文介面的原文，例如「積木程式（Block Program）」。切換語言：設定（Settings）→ 一般（General）→ 語言（Language），或 View → Language。

---

## 4.1 先弄懂三件事

### 4.1.1 積木程式就是一個 `.acblk` 檔

- 一個積木程式存成一個 **`.acblk` 檔**（JSON 文字）。它是**唯一的真相**：你在畫布上拼的每一塊、每個欄位、每一串積木在畫布上的位置，全部存在這個檔裡。
- IDE 會依 `.acblk` **自動產生**一個組譯檔，預設名稱是 `檔名.generated.asm`（可由 `.acblk` 的 `"output"` 指定別的名稱）。**專案真正組譯、除錯的是這個產生檔**。
- IDE 寫出的產生檔，第一行是 `; Generated from 檔名.acblk - edit the blocks, not this file`，意思是「請改積木，不要改這個檔」。這一行只有 IDE 會加；命令列 `asmblk gen` 產生的檔案沒有它，直接從程式（例如 `.main`）開始（4.11.2）。

為什麼要這樣設計？因為組譯器、模擬器、除錯器都只懂文字；積木只是另一種「寫文字的方式」。所以積木做得到的事，結果一定是一份合法的組譯檔，建置、中斷點、單步都照常使用。

### 4.1.2 積木分五類

| 類別 | 放在哪裡 | 怎麼接 | 例子 |
|---|---|---|---|
| 指令（instruction） | 程式堆疊裡 | **上下疊**，像拼圖：上緣有凹角、下緣有圓滑的凸角 | 搬移（move）、計算（calculate）、寫入 CSR（write CSR）、跳躍（jump）、I2C 傳輸（I2C transfer） |
| 元件（component） | 指令的插槽裡 | **左右插**：元件左緣有凸耳，插槽是同形狀的凹槽 | 數字（number）、暫存區（scratchpad）、運算（operation）、條件（condition） |
| 結構（structure） | 程式堆疊裡 | 上下疊；有些是容器 | 程序（procedure）、標籤（label）、事件向量（event vector） |
| 定義（definition） | 定義區 | 上下疊 | 指示字（directive）：`.equ` `.csr` `.include` … |
| 文字（text） | 任何地方 | 上下疊 | 註解（comment）、空行（blank line）、組譯器文字（assembler text） |

### 4.1.3 元件的形狀告訴你能插哪裡

插槽接受什麼型別，就畫成什麼形狀的凹槽；元件左緣有對應的凸耳。形狀不合根本放不進去，一眼就看得出來：

| 元件型別 | 凸耳形狀 |
|---|---|
| 數字（number、名稱、運算式） | 圓形 |
| 區域（暫存區、ALU A…） | 尖形 |
| 選項（運算、正負、條件） | 方形 |
| 標籤（跳躍目標） | 旗形 |
| 參照（CSR、服務、裝置） | 菱形 |
| 可接受多種形狀的插槽 | 方形虛線凹槽 |

---

## 4.2 開啟積木編輯器

積木相關的命令都在 **檔案（File）→ 積木程式（Block Program）** 子選單：

| 想做的事 | 點哪裡 | 會發生什麼 |
|---|---|---|
| 開一個已有的積木程式 | 專案樹「積木（Blocks）」群組雙擊 `.acblk`；或 檔案 → 積木程式 → **開啟積木程式（Open Block Program...）** | 新分頁開啟積木畫布。**只是開啟不會改任何檔案** |
| 從零開始 | 檔案 → 積木程式 → **新增空白積木程式（New Empty Block Program...）**，在存檔對話框輸入檔名 | 建立只含一個空 **Main** 帽子的 `.acblk` 並開啟（IDE 實際是把一行 `.main` 匯入成積木） |
| 把正在看的 `.asm` 變成積木 | 檔案 → 積木程式 → **將目前檔案以積木顯示（Show Current File as Blocks）**，快速鍵 **Ctrl+Alt+B**；工具列「積木（Blocks）」也有同一個按鈕 | 在 `.asm` 旁邊建立同名 `.acblk`；輸出面板顯示「已由 X 建立 Y：N 個積木，M 行保留為文字」。原文字**先備份**成 `檔名.asm.bak`（只備份一次）。如果同名 `.acblk` 已存在，就直接打開它，**絕不會用文字蓋掉積木** |
| 不想用積木了 | 檔案 → 積木程式 → **轉成文字（解除積木管理）（Convert to Text (Detach)）** | 先問你確定嗎；確定後產生檔變回普通組譯檔（去掉產生檔頭、存檔），`.acblk` 留在硬碟但離開專案，接著打開那個文字檔 |
| 在專案樹新增 | 專案樹「積木」群組右鍵 → **新增積木程式...（New Block Program...）** 或 **加入現有的積木程式...（Add Existing Block Program...）** | 新增的程式會登記進專案 |

> 為什麼「將目前檔案以積木顯示」要讓產生檔沿用原檔名？這樣專案的 `source =` 清單和所有 `.include` 都不必改。第一次真的改了積木之後，那個 `.asm` 才變成「產生的檔案」（變唯讀）。

如果沒有先打開任何組譯檔就按 Ctrl+Alt+B，會跳出「請先開啟一個組譯器檔案（或用 檔案 > 積木程式 > 開啟積木程式）。」

![積木編輯器整體畫面](guide/figures/ch4_block_editor_overview.png)

---

## 4.3 畫布上看到什麼

先把範例 13 複製出來：用「新增專案」精靈的「範例專案」選 `13 block editor`，建立到你自己的資料夾（第 2 章 2.2；精靈會連同它用到的 `common` 一起複製）。不要直接開 `sample` 裡的原件：Rocky 的 RPM 上那裡是唯讀的，Windows 上會改到原件（10.0.2）。開啟複製出來的專案後，在專案樹「積木」群組雙擊 `demo.acblk`，你會看到（從上而下、從左而右）：

1. **分頁上方的切換鈕**：**積木區塊（Blocks）**／**Assembly 程式碼（Assembly code）**。前者是畫布，後者顯示積木產生的組譯器文字。在文字頁點一行，會選到產生那一行的積木；選取積木時，文字頁會標示它產生的那些行。
2. **工具列**：**工具箱（Toolbox）**（顯示／隱藏左側工具箱）、**整理（Tidy）**、**執行顯示（Run view）**，以及縮放列：**−**（縮小 Ctrl+-）、百分比、**+**（放大 Ctrl++）、**1:1**（實際大小 Ctrl+0）、**符合視窗（Fit）**（顯示整個程式）。縮放列只在「積木區塊」頁出現。
3. **左側工具箱**：一格搜尋框「搜尋積木...」，下面是一個個抽屜（見 4.4）。
4. **畫布**（深色格狀底）：
   - **帽子**：每個程式部分以一頂帽子開頭——**定義（Definitions）**、**Main**、**Peri**。帽子左上角的小圓點數字是它在程式中的**產生順序**（1、2、3…：由上到下，同高時由左到右）。滑鼠停在帽子上會說明「程式的第 N 部分…拖曳它可改變順序」。
   - 帽子下面上下相接的就是指令積木；指令裡左右插著元件。
   - **漂浮積木**：沒接在任何帽子下的一串積木，畫面標示「不屬於程式（not part of the program）」。它們**不會被產生成文字**，是放備用零件的地方。
   - 每個積木右上角可能有 ⚠（警告）或 ✖（錯誤），滑鼠停上去看原因。
5. **狀態列**：「N 個積木」，以及（有的話）「N 串浮動積木」「N 行以文字保留」「N 個問題」。後三個是**連結**：點一下就選到並顯示第一個，再點跳到下一個。

在 `13_block_editor` 你會看到 Definitions 帽子（含一塊灰色「組譯器文字（assembler text）」積木 `LIMIT EQU 5`）、Main 帽子（含一個「迴圈（loop）」for 5 次），右邊一串浮動的「設定 CSR 位元／清除 CSR 位元」。狀態列會顯示「16 個積木, 1 串浮動積木, 1 行以文字保留, 1 個問題」。那「1 個問題」是有一個積木用到的 CSR `AE_CTRL` 在這個積木程式裡沒有定義（訊息「'AE_CTRL' is not defined (it may be defined in an included file or the hardware description)」）；點「1 個問題」會選到那個積木。

![sample 13 的畫布與狀態列](guide/figures/ch4_sample13_canvas.png)

### 4.3.1 移動視角與縮放

| 想做的事 | 操作 |
|---|---|
| 縮放 | 滑鼠滾輪（以游標為中心，每格 ×1.15） |
| 放大／縮小／100% | Ctrl++（也可以按 Ctrl+=，不必按 Shift）／Ctrl+-／Ctrl+0，或工具列 + − 1:1 |
| 看到全部 | 工具列「符合視窗（Fit）」；空白處右鍵 → 顯示全部（Show everything） |
| 左右捲動 | Shift + 滾輪 |
| 上下捲動 | Alt + 滾輪 |
| 平移畫面 | 在空白處按住**右鍵**拖曳（右鍵點一下不拖曳仍是右鍵選單）；或中鍵拖曳；或按住空白鍵 + 左鍵拖曳 |

縮放範圍 25%～300%。打開積木程式時的初始縮放由設定 **積木畫布的縮放（Block canvas zoom）**（`blocks.zoom`，預設 **66%**，範圍 25～300）決定，在 設定（Settings）→ **編輯器與積木（Editor and blocks）** 頁修改。縮放低於 40% 時太密，部分細節不畫。

---

## 4.4 工具箱：每一個抽屜

工具箱的抽屜**由積木定義自動產生**，順序固定：先是單獨的拼圖，最後才是組好的組合。剛開啟時只展開「資料」與「控制」兩個抽屜，其他收著，點抽屜標題展開。

| 順序 | 抽屜（中文／英文） | 類別 | 內容（積木標題，中文／英文） |
|---|---|---|---|
| 1 | 資料（Data） | 指令 | 搬移（move）`MOV 來源 -> 目的` ［Main］ |
| 2 | 變數（Variables） | 指令 | 設定（set）變數 為運算式、變更（change）變數 加上運算式 ［Main］ |
| 3 | 運算（Math） | 指令 | 計算（calculate）`ALU 運算 [位移] 正負` ［Main］ |
| 4 | CSR | 指令 | 寫入 CSR（write CSR）、設定 CSR 位元（set CSR bits）、清除 CSR 位元（clear CSR bits）、讀取 CSR 位元組（read CSR byte）［Main］、由暫存區寫入 CSR（write CSR from scratchpad）［Main］、讀取多個 CSR 位元組（read CSR bytes）［Main］ |
| 5 | 控制（Control） | 指令 | 若成立則跳轉（branch if，Main 為 `BR.COND`、Peri 為 `BR.xxx`）、跳躍（jump）、從事件返回（return from event）、呼叫（call）、返回（return）、迴圈（loop）［Main］、如果（if）／當（while）／等待直到（wait until）［Main］、串接（cascade）與下一個區塊（next block）［Main］、cascade 開始／cascade 結束（cascade begin／end）［Main］ |
| 6 | 周邊（Peripheral） | 指令 | I2C 傳輸（I2C transfer）`EXEC_XFER`、發佈結果（publish result）`EXEC_PUB` ［Peri］ |
| 7 | 結構（Structure） | 結構 | 程序（procedure）、標籤（label）、事件向量（event vector）、WCET 查詢（WCET query）［Main］、假設已定義（assume defined） |
| 8 | 定義（Definitions） | 定義 | 指示字（directive）：`.equ` `.const` `.csr` `.csrbit` `.service` `.devmap` `.include` `.end` … |
| 9 | 文字（Text） | 文字 | 註解（comment）、空行（blank line）、組譯器文字（assembler text） |
| 10 | 數值（Values） | 元件 | 數字（number）、名稱（name）、位元（bit，`(1 << n)`）、二元／一元／括號運算式 |
| 11 | 運算式（Expressions） | 元件 | 變數（variable）、運算（calculation，`+ - * & \| ^ << >>`）、比較（comparison，`< <= == != >= >`）［Main］ |
| 12 | 區域（Regions） | 元件 | 暫存區（scratchpad）、CSR 緩衝區（CSR buffer）、結果槽（result slot）、ALU A、ALU B、ALU 輸出（ALU out）、ALU 狀態（ALU status）、常數池（const pool）、結果資訊（result info）［以上 Main］、RX 緩衝區（RX buffer）［Peri］ |
| 13 | 選項（Options） | 元件 | 標籤（label）、程序（procedure）、運算（operation）［Main］、正負（sign）［Main］、條件（condition，Main 與 Peri 各一種） |
| 14 | 參照（References） | 元件 | CSR、服務（service）、裝置（device） |
| 15 | 範式（Patterns） | 組合 | 把常數載入 ALU、兩數相加、用常數寫入 CSR、等到 ALU 回答成立、讀取裝置並發佈（Peri） |
| 16 起 | 硬體 CSR／硬體裝置／硬體服務／硬體資料／硬體名稱（Hardware CSR／Devices／Services／Data／Names） | 組合／元件 | **只有專案有硬體描述 `.achw` 時才出現**，見 4.4.2 |

［Main］／［Peri］表示這塊只能放在 Main 或 Peri 程式。命令列可以列出同一份清單（英文）：

<!-- check: run rc=0 -->
```
$ asmblk blocks
== INSTRUCTIONS (stack on each other) ==
CSR
  csr_write8               write CSR                   register value
  csr_set8                 set CSR bits                register mask
  ...
Control
  br_cond                  branch if                  [Main]  condition to event checkpoint
  ...
  loop                     loop                       [Main]  repeat times counter at  (holds blocks)
...
== COMPONENTS (plug into an instruction) ==
Expressions
  v_var                    variable                   [Main]
  v_bin                    calculation                [Main]   as
  v_cmp                    comparison                 [Main]   as
...
```
（實際輸出節錄；第一欄是 `.acblk` 裡的 `type`，第二欄是英文標題，後面是欄位。）

### 4.4.1 搜尋、拖出、雙擊

- **搜尋**：在「搜尋積木...」打字即時過濾，比對名稱、類型、助記符（如 `EXEC_CSR`）、抽屜；字母照順序出現也算（打 `mv` 會找到 move）。找不到東西時先清空搜尋框，並確認工具箱沒被「工具箱」按鈕收起。
- **拖到畫布**：拖曳時和拖動畫布上的積木一樣，會即時顯示能不能放（見 4.5）。放在空白處就浮著；拖出畫布外放開＝取消。
- **雙擊或按 Enter**：把它接在**目前選取的積木後面**；沒有選取時放在畫面中央。
- **元件的捷徑**：先選取一個指令，再對元件抽屜裡的元件雙擊，它會插進該指令的**第一個空插槽**。
- 指令、結構、定義、元件抽屜裡的項目是**單獨一塊拼圖**，插槽是空的（黑色空洞），元件要另外拿來插；「範式」和硬體抽屜的項目則是**組好的**，一拖就是一整組。
- 「設定（set）」與「變更（change）」放出來時，變數名稱是 `x`，數值的插槽是**空的黑洞**（要自己插元件或雙擊打數字）。

### 4.4.2 硬體抽屜

專案有硬體描述（`.achw`，第 3 章）時，「範式」後面多出：

| 抽屜 | 每個項目自動產生的積木 |
|---|---|
| 硬體 CSR（Hardware CSR） | 每個 CSR：寫入（write）、設定位元（set bits）、清除位元（clear bits）、讀取（read）；唯讀的 status／const 只有讀取 |
| 硬體裝置（Hardware Devices） | 每個 DeviceMap 裝置：讀取（read）、讀取（多個位元組）、寫入（write）［Peri］，名稱用它的 DeviceMap 名稱（如 `DEV_IMU`） |
| 硬體服務（Hardware Services） | 每個服務：發佈（publish）［Peri］，長度取服務宣告的長度 |
| 硬體資料（Hardware Data） | 每個 `.const`：載入（load），把常數池搬進暫存區 |
| 硬體名稱（Hardware Names） | 每個 `.equ` 名稱：一個可插進任何數字插槽的元件 |

名稱已經填好，拖出來就能用；描述一改（不必存檔），抽屜立刻跟著變。

### 4.4.3 自己的積木

- 每個抽屜標題右邊有 **＋**（提示「在這個抽屜新增自己的積木」），或在抽屜上右鍵 → **新增積木...（New block...）**。
- 對話框「新增積木（New block）」：選 **抽屜（Drawer）**、填 **名稱（Name）**，再在下方寫「由這段組譯器文字組成（多行就是多個積木；元件抽屜則寫一個運算元，例如 `MAIN_SCRATCHPAD[4..7]` 或 `LIMIT + 1`）」。對話框即時告訴你做得出幾個積木、幾行會保留為文字；名稱空白、同抽屜同名、做不出積木時會分別提示「請替積木取個名稱」「這個抽屜裡已有同名的積木」「這段文字做不出任何積木」。
- 也可以把畫布上**選取的兩個以上相連積木**，右鍵 → **將選取的積木存成新積木...（Save the selection as a new block...）**，預設放進「範式」抽屜。
- 自己的積木以**斜體加 ★** 顯示，右鍵可「編輯...」「刪除」；存在 IDE 設定（`blocks.custom`），下次啟動還在，Typeblock 也找得到。

---

## 4.5 拖曳、吸附與連接規則

### 4.5.1 拖曳的基本動作

| 動作 | 結果 |
|---|---|
| 拖一個指令 | **連同它下面的整串**一起拉出；按住 **Alt** 只拖那一塊 |
| 拖帽子 | 移動整個程式部分（並可能改變產生順序） |
| 拖一個元件 | 從插槽拔出來；原插槽留下一個**黑色空洞**（形狀就是該插槽接受的形狀） |
| 拖到一半按 **Esc** | 取消，全部回到原位 |
| 整個「拉出＋放下」 | 只算**一個**復原步驟 |

### 4.5.2 放下前的顏色提示

拖曳時，IDE 會在你靠近的接點即時問核心編輯器「能不能放」（和放開時用的是同一個檢查）：

| 顏色 | 意思 |
|---|---|
| **綠框** | 可以接上 |
| **橘框** | 可以，但會有警告（例如放在無條件跳躍後面，那塊永遠執行不到） |
| **紅色斜紋** | 不能接；滑鼠停著會顯示原因 |
| 空白處 | 放開後保持漂浮 |

**吸附與彈開**：可以接合時，積木會被吸過去對準接口；不能接合時，積木會被推離接口並晃動，在那裡放開會彈到旁邊保持漂浮，**不會壓在接不上的位置**。把元件放進已被佔用的插槽：原本的元件會彈出成漂浮積木，不會消失。

### 4.5.3 一定擋下來的接法（硬規則）

編輯器一定擋下的規則（違反時整個動作被拒絕、文件完全不變）：

| 規則 | 內容 |
|---|---|
| H1 | 同一串不能同時有 Main 專用與 Peri 專用的積木 |
| H2 | `.main`／`.peri`／定義區的帽子不能放到別的積木下面 |
| H3 | 程序裡不能再放程序 |
| H4 | 返回（return）要在程序裡 |
| H5 | 事件向量不能放進程序 |
| H6 | 定義區只放指示字、註解、空行、組譯器文字 |
| H7 | 元件只能插進型別相符的插槽（例如 ALU 輸出不能當目的、ALU A 不能當來源、常數只能先進暫存區） |
| S1（軟規則） | 無條件跳躍／返回之後接的不是標籤：允許，但警告「執行不到」 |

這些只擋「一定錯」的接法。位址對不對、名稱存不存在，仍由組譯器在建置時判斷。

![拖曳時的綠框與紅色斜紋](guide/figures/ch4_drag_feedback.png)

---

## 4.6 改參數（欄位）

| 想做的事 | 操作 |
|---|---|
| 改欄位、運算元、數字 | **雙擊**那一塊；或選取積木後按 **Enter／F2**（編輯第一個部分）。原處出現編輯框：**Enter 確定、Esc 取消、Tab／Shift+Tab 確定並跳到下一個／上一個部分**，點別處也會確定 |
| 選固定選項（運算、正負、條件、讀／寫、迴圈方式、比較符號…） | 雙擊跳出選單，目前的值打勾；可以另外輸入的，最後有「**其他值...（Other value...）**」；「不指定」顯示為「**（不指定）**」 |
| 打名稱、數字、標籤 | 雙擊後是可打字的方框；右邊箭頭列出合適的名稱（已定義的標籤、CSR、裝置、`.equ` 常數…），打字時自動補完 |
| 打進去的文字 | 能讀成元件就變成元件（打 `5` 變數字積木，打 `MAIN_SCRATCHPAD[4..5]` 變暫存區元件）；讀不通的保留為文字，積木上標出問題，**什麼都不會丟** |
| 元件上沒畫出來的選項 | 數字的「種類／正負／位元數」、計算與比較的「模式（as）」、區域的「寫法（as written）」是可有可無的，沒設定時不畫出來。要設定：在元件上**右鍵 → 設定「…」**，從子選單選；之後它會顯示在元件上 |
| 開關旗標（事件檢查點 event checkpoint） | 單擊旗標 |
| 結尾註解 | **雙擊積木的尾端**（滑鼠移上去會浮出淡淡的 `; …`）；Enter 保留、**Shift+Enter 換行**、Esc 取消。多行註解會讓積木（及包住它的容器）變高 |
| 查看與調整這條指令的硬體參數 | 右鍵 → **設定參數…（Set parameters...）**：顯示「%1：指令參數」，含指令週期與相關參數（周邊硬體、解碼器） |

**欄位之間會連動**：ALU 運算改成 SHL／SHR 會自動補上「位移 1」；改成 AND／OR／XOR／NOT 會拿掉正負（邏輯運算沒有正負）；I2C 傳輸改成 WRITE 會多出「資料」空格。這些連動算一步復原。

**欄位的即時檢查**：打字時就會提示，例如 ALU 位移要 1～8、長度 1～32、迴圈「計數器位置（counter at）」要 0～26、未知的區域名稱。

### 4.6.1 其他編輯操作

| 動作 | 操作 |
|---|---|
| 選取 | 點一下；Ctrl+點加選；空白處框選；Ctrl+A 全選 |
| 用鍵盤移動選取 | ↑↓ 前一個／下一個指令（跨堆疊）；← 到包住它的；→ 進到它裡面 |
| 複製／剪下／貼上 | Ctrl+C／X／V。剪貼簿同時放積木本身與組譯器文字：可貼到另一個積木編輯器，也可貼到文字編輯器；把組譯器文字貼進積木畫布會變成積木 |
| 就地複製一份 | Ctrl+D |
| 停用／啟用 | Ctrl+E（或 Ctrl+/）：停用的積木在產生的文字裡變成註解 |
| 折疊容器 | 右鍵 → 折疊／展開（Fold / unfold） |
| 刪除 | Delete（元件被刪後留下空洞；指令連同裡面的積木一起刪） |
| 復原／重做 | Ctrl+Z／Ctrl+Shift+Z（Windows 另有 Ctrl+Y），多步 |
| 整理排版 | 工具列「整理（Tidy）」或空白處右鍵 →「整理排版」：定義在左上、Main 在左欄、Peri 在下一欄、不屬於程式的放最右；**程式本身不變**；一次復原 |

### 4.6.2 Typeblock：用鍵盤打積木

在畫布上**直接打任何字**（或 **Ctrl+Space**）會跳出輸入框「輸入積木名稱或一行組譯器，按 Enter 加入」：

- 打積木名稱，例如 `jump`，從候選清單挑（↑↓／Tab 選，Esc 取消）。
- 打**一整行組譯器**，例如 `MOV CONST(7, 2) -> MAIN_SCRATCHPAD[4..5]`、`start:`、`.equ X = 1`：清單最上面會出現「以組譯器插入：…」，按 Enter 就變成積木（含元件）。
- 插入位置：有選取指令就接在它下面——所以**連續打多行＝一行接一行**；只選一個元件時放進選取積木的空插槽；沒選取而有空的程式部分（例如新檔的 Main）就放進去；否則成為畫面中央的漂浮堆疊。
- 看不懂的行保留為「組譯器文字」並提示「無法辨識為指令：保留為組譯器文字」。

---

## 4.7 各類積木的意思與產生的文字

下表說明每塊積木產生什麼組譯器文字。標「容器」的積木裡面可以放其他積木。

### 4.7.1 一指令一積木（Level 1）

| 積木 | 產生 | 說明 |
|---|---|---|
| 搬移（move） | `MOV 來源 -> 目的` | 來源、目的都是區域或常數元件 |
| 計算（calculate） | `ALU 運算 [位移] 正負` | 運算從下拉選；SHL／SHR 有「位移（by）」1～8 |
| 寫入 CSR（write CSR） | `EXEC_CSR WRITE8 暫存器, 值` | |
| 設定／清除 CSR 位元 | `EXEC_CSR SET8／CLR8 暫存器, 遮罩` | 遮罩可用「位元」元件 `(1 << n)` 以 `\|` 組合 |
| 讀取 CSR 位元組 | `EXEC_CSR READ8 …` | Main |
| 由暫存區寫入 CSR | `EXEC_CSR WRITE_SP 暫存器, len=…, ptr=…` | `len`／`ptr` 由插入的暫存區範圍推得 |
| 讀取多個 CSR 位元組 | `EXEC_CSR READ_BUF …` | Main |
| 若成立則跳轉（branch if） | Main：`BR.COND 條件, 目標[, safe]`；Peri：`BR.條件 目標[, safe]` | 「事件檢查點」旗標＝`, safe` |
| 跳躍（jump） | `JMP 目標[, safe]` | |
| 從事件返回 | `BR.ERET` | 事件處理程序的結尾 |
| 呼叫／返回 | `CALL 程序`／`RET` | |
| cascade 開始／結束 | `CASCADE_BEGIN k, 第一區塊`／`CASCADE_END i, 離開標籤` | 從文字匯入時用這兩塊 |
| I2C 傳輸 | `EXEC_XFER READ/WRITE dev=…, addr=…, addrlen=…, ptr=…/data=…` | Peri；細節拆成 dev／addr／addrlen／data／len／ptr 插槽 |
| 發佈結果 | `EXEC_PUB service=…, src=…, len=…` | Peri |
| 程序（容器） | `.proc 名稱` … `.endp` | |
| 標籤 | `名稱:` | |
| 事件向量 | `.vector 事件, 處理程序` | |
| WCET 查詢 | `.wcet 名稱, 從, 到` | |
| 假設已定義 | `.assume 範圍` | |
| 指示字 | `.equ`、`.csr`、`.include`… 原樣 | |
| 註解／空行 | `; 文字`／空行 | |
| 組譯器文字（灰色） | 原樣輸出 | 積木還沒涵蓋的行，例如 8051 寫法 `LIMIT EQU 5`；照常組譯 |

### 4.7.2 高階積木（降階成多行）

| 積木 | 欄位／槽 | 產生方式 |
|---|---|---|
| **迴圈（loop）**（容器） | 「重複（repeat）」= for／forever；for 時有「次數（times）」1～65535（預設 10，也可填 `.equ` 名稱）與選填的「計數器位置（counter at）」0～26 | for：用暫存區 6 個位元組（計數、步進、上限）、`ALU ADD` 加一、`ALU CMP.EQ` 比較、`BR.COND ALU_CMP_TRUE` 離開、`JMP` 回頭，**本體剛好跑 N 次**。計數器位置留空＝自動：最外層 26～31，內層依序 20、14、8、2，不互相覆蓋。forever：標籤＋本體＋`JMP` |
| **如果（if）**（容器） | 槽「則（then）」「否則（else）」；插槽「測試（test）」；欄位「條件（condition）」預設 `ALU_CMP_TRUE` | 插了比較元件時，積木自己在 `BR.COND` 前面算好比較 |
| **當（while）**（容器） | 槽「條件的計算（cond）」「本體（body）」 | 先跑 cond，條件成立才跑 body 再回頭；一開始不成立就一次都不跑 |
| **等待直到（wait until）**（容器） | 槽「條件的計算（cond）」 | 反覆跑 cond 直到條件成立；硬體條件（如 `PERI_RESULT_VALID`）時 cond 可空 |
| **串接（cascade）**（容器）＋**下一個區塊（next block）** | 「執行到區塊（run blocks up to）」k | 用「下一個區塊」把本體切成幾段，依序跑第 0…k 段；自動產生標籤與 `CASCADE_BEGIN/END`。本體裡不能有跳轉、迴圈、標籤、呼叫 |
| **設定（set）** | 「變數（variable）」名稱（預設 `x`）、插槽「目的（to）」 | 變數＝暫存區 2 位元組，**位置由產生器挑**（從最低的空位元組起，避開手寫用到的位元組與迴圈計數） |
| **變更（change）** | 「變數」、插槽「位移（by）」 | x = x + 值 |
| 變數（variable）元件 | 名稱 | 讀變數 |
| 運算（calculation）元件 | `+ - * & \| ^ << >>`，加減乘位移可選 unsigned／signed | 先把運算元放進 ALU A／B（常數要先經過暫存區），`ALU`，再存回 |
| 比較（comparison）元件 | `< <= == != >= >` | 是布林，只能插進 if／while／wait until 的「測試（test）」插槽；`>`、`<=` 用對調運算元的 `CMP.LT`／`CMP.GE` 做 |

**注意：條件讀的是前一個積木留下的結果。** 如果 if／while／wait until **沒有**插比較元件，條件 `ALU_CMP_TRUE` 讀的是它**前面**最後一次 ALU 比較；前面不是 ALU 運算時，積木上會有 W506 提示。

---

## 4.8 文字 ⇄ 積木

### 4.8.1 文字 → 積木

- IDE：檔案 → 積木程式 → 將目前檔案以積木顯示（Ctrl+Alt+B）。
- 命令列：`asmblk import prog.asm -o prog.acblk`。
- 規則：每行一個積木（標籤獨立成標籤積木，行尾註解掛在那塊積木上，空行與整行註解保留，`.main`／`.peri` 變成帽子，`.proc … .endp` 變成程序容器）。看不懂的行**原樣保留成灰色「組譯器文字」**，所以**匯入永遠成功**。
- 文字匯入一律是「一指令一積木」：手寫的 `CASCADE_BEGIN …` 不會被自動變成 cascade 容器，迴圈也不會變回 loop 積木。

實際執行（在 10.0.2 複製出來的範例資料夾 `ac_work` 裡；範例 13 的產生檔含一行 `LIMIT EQU 5`）：

<!-- check: run copy=sample cd=sample rc=0 -->
```
$ asmblk import 13_block_editor/demo.generated.asm -o d.acblk
wrote d.acblk: 29 line(s) -> 85 block(s), 1 kept as Raw text:
  LIMIT EQU 5
```

### 4.8.2 積木 → 文字

- IDE：**自動**。每次編輯都把 `.acblk` 與產生的組譯檔放進工作區緩衝區（還沒存檔），**建置與除錯立刻用得到**；超過 300 個積木的大程式在停手 250 毫秒後才更新（存檔、建置、關閉前一定先更新）。Ctrl+S 或「全部儲存」兩個檔一起寫；關分頁選「放棄」兩個都還原。
- 命令列：`asmblk gen prog.acblk [-o prog.asm]`（預設輸出 `prog.generated.asm`；有結構錯誤時**不輸出**並說明是哪個積木）。
- 格式固定：標籤頂格、指令縮排 4 格、Section 之間一個空行。**漂浮堆疊不輸出**。

### 4.8.3 往返保證

文字 → 積木 → 文字，**組譯後的映像位元組與診斷碼相同**，再轉一次文字也不變。`asmblk check X.asm` 會實際做一次往返並各組譯一次比對（下例是 4.11 做出的 `count.generated.asm`）：

<!-- check: run copy=guide/example_ch4 cd=guide/example_ch4 rc=0 -->
```
$ asmblk check count.generated.asm
count.generated.asm: ok - the text before and after the round trip assemble to the same images
count.generated.asm: 106 block(s), structure ok
```

### 4.8.4 產生檔是唯讀的

在文字編輯器打開產生檔，上方有橫幅「這個檔案由 X.acblk 產生，請編輯積木，不要直接改檔案。」以及〔**開啟積木（Open the blocks）**〕按鈕。它不能輸入、取代、註解、搬行；跨檔「重新命名符號」若會改到它也會被擋下。**除錯、中斷點、跳到定義、搜尋照常可用。**

### 4.8.5 `.acblk` 檔案格式

```json
{
  "format": "acblk", "version": 1, "name": "count", "next_id": 30,
  "sections": [
    {"domain": "main", "x": 0, "y": 0, "blocks": [
      {"id": "b2", "type": "label", "fields": {"name": "start"}},
      {"id": "b3", "type": "set", "fields": {"name": "total"},
       "parts": {"value": {"id": "b4", "type": "num", "fields": {"value": "0"}}}}
    ]}
  ]
}
```

| 鍵 | 意思 |
|---|---|
| `format`／`version` | 固定 `"acblk"`／`1`；較新的版本號會被明確拒絕 |
| `name`、`output`、`hardware` | 程式名、產生檔名（相對於 `.acblk` 的資料夾，預設 `name.generated.asm`）、硬體描述 |
| `next_id` | 下一個新積木的編號 |
| `sections[].domain` | `""` 定義區、`"main"`、`"peri"`、`"floating"`（漂浮，不產生） |
| `sections[].x`／`y` | 這串在畫布上的位置；產生順序由它決定（定義區最先，其餘由上到下、同高由左到右） |
| `blocks[].id` | 檔內唯一、存檔後不變（`b1`、`b2`…）；診斷、中斷點靠它對回積木 |
| `type`、`fields` | 積木種類與欄位（**一律存文字**，所以任何合法運算元都存得下） |
| `parts` | 插在插槽裡的元件（舊版 `values` 仍可讀）；與欄位文字不一致時**以文字為準** |
| `stacks` | 容器的槽：`BODY`、`THEN`、`ELSE`、`COND` |
| `comment`、`disabled`、`collapsed` | 結尾註解、停用、折疊 |

讀檔錯誤會指出位置（例如 `sections[0].blocks[3]: missing "type"`），檔案壞掉時 IDE 分頁顯示「此檔案無法以積木顯示: …」，原檔不會被改；用 `asmblk check 檔名.acblk` 看細節。`asmblk` 結束碼：0 正常、1 有問題、2 用法／讀寫錯誤。

---

## 4.9 建置與錯誤徽章

- 建置：**建置（Build）→ 建置（Build）**，F7；或等自動建置。組譯的是產生檔。
- 組譯器對產生檔的錯誤／警告，會依行號對回產生那一行的積木，顯示在積木右上角（⚠／✖），懸停可看訊息與 `asmc --explain` 的修法。
- **徽章只在「建置用的文字」與「目前產生的文字」相同時才顯示**：你一改積木，行號可能移動，徽章先消失，下一次建置再回來。
- 狀態列「N 個問題」點一下可逐個跳到有問題的積木。

---

## 4.10 執行時在積木上看得到什麼

**只在除錯期間**出現：按 **F5（除錯 → 開始／繼續）** 才開始，**按停止（Shift+F5）就全部消失**。工具列「**執行顯示（Run view）**」按鈕的選單可分別開關三項，也可在 設定 → 編輯器與積木 修改（三項預設都開）：

| 項目（選單文字） | 設定鍵 | 看到什麼 |
|---|---|---|
| 整行著色（一直開） | — | Main／Peri **正在執行的那一行**，指令積木和插在裡面的元件整組變色（Main 琥珀色、Peri 青色） |
| 數值：每個積木剛做了什麼（Values: what each block just did） | `blocks.exec.values` | 積木**右邊**的小標籤，例如 `MOV` → `scratch[0..1] = 05 00`、`ALU` → `OUT 0A 00 cmp Z`、`EXEC_CSR` → `C=0x01`、`BR` → `PERI_RESULT_VALID ● true`、`EXEC_PUB` → `slot svc 1 : …`、`EXEC_XFER` → `rx …`。全速執行時是**最近一次更新時**的值（調慢模擬速度就準） |
| 閃動與流線：執行走到哪裡（Flash and flow: where the run goes） | `blocks.exec.flash` | 被執行的積木外圈閃一下（約 0.5 秒）；從前一個執行的積木到現在這個，左側畫一條流動虛線弧（約 0.7 秒），跳轉一看就知道 |
| 熱度：每個積木執行了幾次（Heat: how often each block ran） | `blocks.exec.heat` | 每個指令積木**左邊緣**一條色條（藍＝少、紅＝多，依執行次數的對數）與角落的「×次數」；**從沒執行過**的指令積木變灰。次數由核心每個 pc 精確計數，全速也不漏。「×次數」是這個積木**產生的指令一共執行了幾次**：一個積木產生幾條指令就加總，例如 4.11 的「把 total 加 3」產生 5 條指令、跑 4 次，顯示 ×20 |

- 只有「積木與產生的程式一致」時才顯示（改了積木、還沒重新建置就先不顯示）。
- **游標旗子**：Main、Peri 各一面旗子（M 琥珀、P 青）立在它**接下來要執行**的積木前面；單步作用中的那面有白框和「STEP」。要直接單步某一邊：**單步 Main（Ctrl+F11）**、**單步 Peri（Ctrl+Shift+F11）**。
- 中斷點照常下在產生檔的行上（那一行屬於哪塊積木，積木上看得到）。

![執行中的積木：數值標籤、閃動與熱度](guide/figures/ch4_run_view.png)

---

## 4.11 實作：從零拼一個「累加四次再判斷」的程式

目標：一個 Main 程式，把變數 `total` 設為 0，重複 4 次「`total` 加 3」，最後**如果** `total == 12` 就把 CSR `AE_CTRL` 寫成 `0x01`（成功），否則寫 `0x02`（錯誤），然後停在 `done` 原地跳躍。

本節的成品放在 `guide/example_ch4/`（Windows：`<發佈資料夾>\guide\example_ch4`；Rocky 的 RPM：`/usr/lib64/assemblycore-ide/guide/example_ch4`）。照著做不需要它們：每一個檔案的全文都列在本節。

| 檔案 | 內容 |
|---|---|
| `count.acproj` | 專案檔（`source = count.generated.asm`、`blocks = count.acblk`、`scenario = count.scn`、`output_dir = out`） |
| `count.acblk` | 積木程式：照 4.11.1 的步驟做完後存下的內容（以 IDE 的積木服務逐步重放產生，並用 `asmblk check` 驗證） |
| `start/start.acproj` | 4.11.1 的起點：空專案 |
| `count.generated.asm` | `asmblk gen count.acblk` 產生的組譯檔 |
| `count.scn` | 情境腳本：檢查結果 |
| `out/` | `asmc` 的輸出（`count.main.bin`、`count.main.layout.json`、`count.lst`） |

### 4.11.1 在 IDE 裡一步一步拼

開始前先準備一個**空專案**，這樣下面每一步的結果才會和書上一樣：

- 建一個空資料夾（例如 `D:\work\count\`），在裡面用文字編輯器存一個 `start.acproj`，內容就是下面 5 行（也可以直接複製 `guide/example_ch4/start/` 整個資料夾，裡面只有這個檔）：

  ```
  # AssemblyCoreIDE project: empty starting point for the chapter 4 walkthrough (copy this folder first)
  name = count
  call_model = inline
  dataflow = warn
  output_dir = out
  ```
- 不要直接在 `guide/example_ch4/` 裡做：那裡已經有完成品，同名檔案會被覆蓋。

> 「點一下」「雙擊」都是在**積木區塊（Blocks）**頁籤的畫布上。打字時焦點要在畫布上（先點一下畫布空白處）。

1. **開專案**：檔案 → 開啟專案(&P)…（Open Project...）→ 選你複製的 `start.acproj`。
   *看到*：視窗標題變成 `count - AssemblyCoreIDE`，專案樹出現 `count`。

2. **新增積木程式**：檔案 → 積木程式(&B) → 新增空白積木程式(&N)...（New Empty Block Program...）→ 在存檔對話框打 `count.acblk`，存在 `start.acproj` 旁邊。
   *看到*：一個新分頁，畫布上一頂空的 **Main** 帽子；積木編輯器底部的資訊列顯示 `0 個積木`。
   *為什麼*：空白積木程式其實就是一行 `.main`，所以一開始就有一個可以放指令的程式部分。

3. **放入 CSR 定義**：點一下畫布空白處（不要點到帽子），直接打 `.csr AE_CTRL = 0x010`。
   *看到*：畫布上跳出 Typeblock 輸入框，清單第一行是「以組譯器插入：.csr AE_CTRL = 0x010」，而且已被選取。按 Enter。
   *結果*：Main 帽子下出現一塊「指示字」積木，內容 `.csr`、`AE_CTRL = 0x010`。它成為選取中的積木。
   *為什麼*：程式要寫 `AE_CTRL`，組譯器得知道它的位址（`0x010` 是範例位址）。沒有選取任何積木、Main 又是空的時候，新的指令會放進 Main。

4. **加起點標籤**：（指示字仍是選取狀態）打 `start:`，按 Enter。
   *結果*：指示字下面接上一塊「標籤」`start`，並成為選取中的積木。
   *規則*：新指令一律接在**最後選取的那塊指令下面**。

5. **設定變數**：在左邊工具箱展開「變數」抽屜，**雙擊**「設定」。
   *結果*：`start` 下面接上「設定　變數 x　目的 ●」——變數名是 `x`，「目的」是一個**空的黑洞**插槽。
   - 雙擊 `x`，打 `total`，Enter。
   - 雙擊「目的」的黑洞，打 `0`，Enter。黑洞變成一個數字元件 `0`。

6. **加迴圈**：（「設定」仍是選取狀態；如果不是，點它一下）展開「控制」抽屜，**雙擊**「迴圈」。
   *結果*：「設定 total」下面接上一個 C 形容器：「迴圈　重複 for　次數 10　計數器位置（空）」。
   - 雙擊 `10`，打 `4`，Enter。「計數器位置」留空（自動）。

7. **迴圈本體**：從「變數」抽屜把「變更」**拖**到迴圈的 C 形槽裡，看到綠色提示時放開。
   *結果*：槽裡出現「變更　變數 x　位移 ●」。
   - 雙擊 `x`，打 `total`，Enter；雙擊「位移」的黑洞，打 `3`，Enter。
   *為什麼要用拖的*：雙擊工具箱只會把指令接在選取的積木**下面**，不會放進容器的槽裡；要進槽只能拖。

8. **加「如果」**：點一下**迴圈的標題列**選取迴圈，再到「控制」抽屜**雙擊**「如果」。
   *結果*：迴圈**下面**（不是裡面）接上一個有「則」「否則」兩個槽的容器，標題列有「條件 ALU_CMP_TRUE」與一個空的「測試」插槽。

9. **插比較**：（「如果」是選取狀態）展開「運算式」抽屜，**雙擊**「比較」。
   *結果*：比較元件插進「如果」的「測試」插槽，左右兩個黑洞，中間的符號是 `<`。它成為選取中的積木。
   - 再到「變數」抽屜**雙擊**「變數」元件：它插進比較的**左邊**黑洞，名稱 `x`。
   - 雙擊這個 `x`，打 `total`，Enter。
   - 雙擊比較**右邊**的黑洞，打 `12`，Enter。
   - 雙擊符號 `<`，在跳出的選單選 `==`。
   *規則*：選取一個積木後雙擊**元件**，元件會插進它的第一個空插槽。
   *為什麼*：插了比較，「如果」會自己在分支前面做 `ALU CMP.EQ`，不必另外放 ALU 積木。

10. **兩個分支**：從「CSR」抽屜把「寫入 CSR」**拖**進「則」槽。
    - 雙擊它的暫存器黑洞，打 `AE_CTRL`，Enter；雙擊值的黑洞，打 `0x01`，Enter。
    - 在這塊積木的**尾端**（右邊空白處）雙擊，打 `total is 12: OK`，Enter（Shift+Enter 才是換行）。
    再拖一塊「寫入 CSR」進「否則」槽，暫存器 `AE_CTRL`、值 `0x02`，尾端註解 `anything else: error`。

11. **結尾**：點一下**「如果」的標題列**選取它，打 `done:` Enter，再打 `JMP done` Enter。
    *結果*：「如果」下面接上「標籤 done」與「跳躍 done」。
    *為什麼*：Main 跑完要停在一個地方；原地跳躍就是停住。
    *看到*：資訊列顯示 `10 個積木 · 已選取 1 個`（只算程式行的積木，插在裡面的元件不算；剛打的「跳躍 done」是選取中的積木）。

12. **看產生的文字**：點上方「Assembly 程式碼」頁籤。
    *看到*：第一行是 `; Generated from count.acblk - edit the blocks, not this file`，其後與 4.11.2 列出的 `count.generated.asm` **逐行相同**。點任一行再切回「積木區塊」，會選到產生它的積木。
    *同時*：你第一次修改積木時，專案已自動加上 `blocks = count.acblk` 與 `source = count.generated.asm` 兩行。

13. **建置**：按 F7。
    *看到*：F7 會先全部存檔再建置；輸出面板出現「建置成功：0 個錯誤、0 個警告」，接著幾行「已寫出 …」（寫到 `out/`），狀態列顯示「成功 - N 毫秒」。

14. **執行**：
    - 工具列的「速度：」下拉選「每秒 100000 週期」。（預設是每秒 1000 週期，這個程式約 52 萬週期才走到 `done`，用預設要等將近 9 分鐘。）
    - 按 F5（除錯 → 開始／繼續）。
    *看到*（「執行顯示」三項保持預設的開啟）：正在執行的積木整組著色並閃動；迴圈本體附近的熱度色條比其他積木紅；約 5 秒後程式停在 `JMP done` 原地跳躍，模擬器停下。「否則」槽的寫入 CSR 從沒執行，**變灰**；「則」槽那塊沒有變灰。
    - 按 Shift+F5（停止）。所有執行顯示消失。

![完成的 count 積木程式](guide/figures/ch4_count_program.png)

完成後你的資料夾裡會有 `count.acblk`（內容與 4.11.2 列出的全文相同，`next_id` 為 24）、`count.generated.asm` 與 `out/`。

### 4.11.2 用命令列證明它真的能跑

以下指令在 4.11.1 的資料夾裡執行（工具在 PATH 上，見 10.0）。輸出都是實際執行結果。

4.11.1 做完後，這個資料夾裡的 `count.acblk` 全文如下（積木畫布存成的 JSON；沒做 4.11.1 也想試命令列的話，把它存成 `count.acblk` 即可，`count.generated.asm` 下面會用 `asmblk gen` 產生）：

<!-- check: run session=ch4 copy=guide/example_ch4 cd=guide/example_ch4 file=count.acblk -->
```json
{
  "format": "acblk",
  "version": 1,
  "name": "count",
  "next_id": 24,
  "sections": [
    {
      "domain": "main",
      "x": 0,
      "y": 0,
      "blocks": [
        {
          "id": "b1",
          "type": "directive",
          "fields": {"name": ".csr", "args": "AE_CTRL = 0x010"}
        },
        {
          "id": "b2",
          "type": "label",
          "fields": {"name": "start"}
        },
        {
          "id": "b3",
          "type": "set",
          "fields": {"name": "total"},
          "parts": {
            "value": {
              "id": "b4",
              "type": "num",
              "fields": {"value": "0", "kind": "", "sign": "", "width": ""}
            }
          }
        },
        {
          "id": "b5",
          "type": "loop",
          "fields": {"mode": "for", "count": "4", "counter": ""},
          "stacks": {
            "BODY": [
              {
                "id": "b6",
                "type": "change",
                "fields": {"name": "total"},
                "parts": {
                  "value": {
                    "id": "b7",
                    "type": "num",
                    "fields": {"value": "3", "kind": "", "sign": "", "width": ""}
                  }
                }
              }
            ]
          }
        },
        {
          "id": "b8",
          "type": "if",
          "fields": {"cond": "ALU_CMP_TRUE"},
          "parts": {
            "test": {
              "id": "b9",
              "type": "v_cmp",
              "fields": {"op": "==", "mode": ""},
              "parts": {
                "a": {
                  "id": "b10",
                  "type": "v_var",
                  "fields": {"name": "total"}
                },
                "b": {
                  "id": "b11",
                  "type": "num",
                  "fields": {"value": "12", "kind": "", "sign": "", "width": ""}
                }
              }
            }
          },
          "stacks": {
            "THEN": [
              {
                "id": "b12",
                "type": "csr_write8",
                "fields": {"csr": "AE_CTRL", "imm": "0x01"},
                "comment": "total is 12: OK",
                "parts": {
                  "csr": {
                    "id": "b15",
                    "type": "csr_ref",
                    "fields": {"name": "AE_CTRL"}
                  },
                  "imm": {
                    "id": "b16",
                    "type": "num",
                    "fields": {"value": "0x01", "kind": "", "sign": "", "width": ""}
                  }
                }
              }
            ],
            "ELSE": [
              {
                "id": "b17",
                "type": "csr_write8",
                "fields": {"csr": "AE_CTRL", "imm": "0x02"},
                "comment": "anything else: error",
                "parts": {
                  "csr": {
                    "id": "b20",
                    "type": "csr_ref",
                    "fields": {"name": "AE_CTRL"}
                  },
                  "imm": {
                    "id": "b21",
                    "type": "num",
                    "fields": {"value": "0x02", "kind": "", "sign": "", "width": ""}
                  }
                }
              }
            ]
          }
        },
        {
          "id": "b22",
          "type": "label",
          "fields": {"name": "done"}
        },
        {
          "id": "b23",
          "type": "jmp",
          "fields": {"target": "done", "safe": ""}
        }
      ]
    }
  ]
}
```

完成品資料夾裡的專案檔 `count.acproj` 全文（你的 `start.acproj` 在第 12 步也自動加上了同樣的 `source =` 與 `blocks =` 兩行；`scenario =` 那一行是完成品另外加的，對應下面 (4) 的情境腳本）：

<!-- check: run session=ch4 file=count.acproj -->
```
# AssemblyCoreIDE project (guide chapter 4 example)
name = count
source = count.generated.asm
blocks = count.acblk
scenario = count.scn
call_model = inline
dataflow = warn
output_dir = out
```

**(1) 檢查積木檔結構**

<!-- check: run session=ch4 rc=0 -->
```
$ asmblk check count.acblk
count.acblk: 19 block(s), structure ok
```
`structure ok` 表示沒有結構錯誤（未知種類、必填欄位空白、Main／Peri 放錯、id 重複…）。

**(2) 積木 → 文字**

<!-- check: run session=ch4 rc=0 -->
```
$ asmblk gen count.acblk
wrote count.generated.asm
```

產生的 `count.generated.asm`（全文）：

<!-- check: run session=ch4 file=count.generated.asm -->
```asm
.main
.csr AE_CTRL = 0x010
start:
    MOV CONST(0, 2) -> MAIN_SCRATCHPAD[0..1]
    MOV CONST(0, 2) -> MAIN_SCRATCHPAD[26..27]
    MOV CONST(1, 2) -> MAIN_SCRATCHPAD[28..29]
    MOV CONST(4, 2) -> MAIN_SCRATCHPAD[30..31]
loop_b5:
    MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA
    MOV CONST(3, 2) -> MAIN_SCRATCHPAD[2..3]
    MOV MAIN_SCRATCHPAD[2..3] -> ALU_OPB
    ALU ADD unsigned
    MOV ALU_OUT[0..1] -> MAIN_SCRATCHPAD[0..1]
    MOV MAIN_SCRATCHPAD[26..27] -> ALU_OPA
    MOV MAIN_SCRATCHPAD[28..29] -> ALU_OPB
    ALU ADD unsigned
    MOV ALU_OUT[0..1] -> MAIN_SCRATCHPAD[26..27]
    MOV MAIN_SCRATCHPAD[26..27] -> ALU_OPA
    MOV MAIN_SCRATCHPAD[30..31] -> ALU_OPB
    ALU CMP.EQ unsigned
    BR.COND ALU_CMP_TRUE, loop_b5_end
    JMP loop_b5
loop_b5_end:
    MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA
    MOV CONST(12, 2) -> MAIN_SCRATCHPAD[2..3]
    MOV MAIN_SCRATCHPAD[2..3] -> ALU_OPB
    ALU CMP.EQ unsigned
    BR.COND ALU_CMP_TRUE, if_b8_then
    EXEC_CSR WRITE8 AE_CTRL, 0x02    ; anything else: error
    JMP if_b8_end
if_b8_then:
    EXEC_CSR WRITE8 AE_CTRL, 0x01    ; total is 12: OK
if_b8_end:
done:
    JMP done
```

對照積木看懂它：

- 變數 `total` 被放在 `MAIN_SCRATCHPAD[0..1]`（最低的空位元組）；常數 3 與 12 先經過暫存的 `[2..3]` 再進 ALU B（ISA 規定常數要先進暫存區）。
- 迴圈用 `[26..31]`（最外層的自動位置）：計數 0、步進 1、上限 4；本體在前、計數與比較在後，所以本體剛好跑 4 次。
- 標籤 `loop_b5`、`if_b8_then` 是用**積木編號**取的名字（b5 是 loop、b8 是 if），巢狀也不會撞名。
- if 先寫 else（條件不成立時繼續往下），成立時跳到 `if_b8_then`。

**(3) 組譯**

<!-- check: run session=ch4 rc=0 -->
```
$ asmc count.generated.asm -o out/count --list
Main: code 29 bytes, image 106 bytes -> out/count.main.bin
```
加 `--summary` 可看到 `result: built, 0 error(s), 0 warning(s)` 以及 Main code 29 / 256 bytes 等各表用量。（`out` 資料夾不存在時 `asmc` 會自己建立。）

**(4) 模擬執行並檢查結果**

`count.scn`：
<!-- check@2: run session=ch4 rc=0 -->
<!-- check: run session=ch4 file=count.scn -->
```
; scenario for example_ch4: run until the CSR is written, then check the result
run until csr[0x010] != 0 max 1000000
expect scratch[0..1] == 12 :: the variable total = 4 x 3
expect csr[0x010] == 0x01 :: the if took THEN (total == 12)
expect main.faulted == 0
```

```
$ asmsim count.generated.asm --scenario count.scn
     stop: condition at cycle 512589 (until csr[0x010] != 0)
ok   line 3: the variable total = 4 x 3
ok   line 4: the if took THEN (total == 12)
ok   line 5: main.faulted == 0
scenario: PASS (3 checks, 0 failures)
```

也可以不用情境腳本，直接看最後狀態（節錄）：
<!-- check: run session=ch4 excerpt rc=0 -->
```
$ asmsim count.generated.asm --until "csr[0x010] != 0" --dump
stopped: condition at cycle 512589 - until csr[0x010] != 0
main.scratch:  0C 00 0C 00 00 00 00 00 00 00 00 00 00 00 00 00
                 00 00 00 00 00 00 00 00 00 00 04 00 01 00 04 00
main.alu: opa=0x000C opb=0x000C out=0x00000004
csr[0x10]: 1
```
`scratch[0..1] = 0C 00` 就是 `total = 12`；`[26..31] = 04 00 01 00 04 00` 是迴圈的計數 4、步進 1、上限 4。（週期數很大，是因為模擬器預設從 I2C EEPROM 逐條取指令；見第 7 章 7.1.2 與 7.11。）

**(5) 再轉回積木（往返）**

<!-- check: run session=ch4 rc=0 -->
```
$ asmblk check count.generated.asm
count.generated.asm: ok - the text before and after the round trip assemble to the same images
count.generated.asm: 106 block(s), structure ok
$ asmblk import count.generated.asm -o out/imported.acblk
wrote out/imported.acblk: 35 line(s) -> 106 block(s)
```
注意：匯回來的是 **106 個 Level 1 積木**（16 個搬移、4 個計算、2 個跳轉…），**不會**變回 loop／if／set。高階積木只在「從積木開始寫」時存在，這是設計上的取捨：文字匯入要保證一行對一塊、位元組完全相同。

### 4.11.3 故意做錯看看

| 試什麼 | 命令列看到（實際輸出） | IDE 裡看到 |
|---|---|---|
| 把迴圈「計數器位置」填 `40` | `error block b5: the counter must be a plain number 0..26 (it uses 6 scratchpad bytes from there)`，結束碼 1 | 迴圈積木上 ✖，懸停看同一句說明 |
| 把某塊的 `"type"` 改成不存在的 `frobnicate` | `error block b3: unknown block type 'frobnicate'`，接著 `asmblk: 1 structural error(s); nothing written` | 檔案打不開，分頁顯示原因 |
| 停用「否則」槽的寫入 CSR（Ctrl+E，或在檔中加 `"disabled": true`） | 產生的那行變成 `; EXEC_CSR WRITE8 AE_CTRL, 0x02` | 積木變成停用樣式 |
| 把 `JMP done` 的目標改成不存在的名稱 | （組譯錯誤，由 `asmc` 回報） | 建置後 ✖ 標在「跳躍」積木上，懸停看修法 |

---

## 4.12 練習與疑難排解

**練習**：在 4.3 複製出來的範例 13 裡，照它的 `README.md` 的「試試看」十個步驟做一次（看產生碼、改欄位、改迴圈次數、從工具箱拖、接上浮動積木、Typeblock、做出錯誤、存成新積木、存檔、解除積木管理）。`sample/12_block_files` 則是純檔案版的練習（`hello.acblk` 與命令列 `asmblk`）。

| 現象 | 原因與做法 |
|---|---|
| 放不上去，紅色斜紋 | 滑鼠停在目標上看原因：型別不合、Main／Peri 混用、返回不在程序裡… |
| 積木右上角 ⚠／✖ | 停上去看訊息；組譯器的錯誤要先**建置**才出現，改過積木後會先消失 |
| 灰色「組譯器文字」積木 | 積木還沒涵蓋這一行，原樣保留、照常組譯；狀態列「N 行以文字保留」可跳過去 |
| 文字編輯器打不了字 | 那是產生檔：點橫幅〔開啟積木〕；要改回文字用「轉成文字（解除積木管理）」 |
| 想關掉彈跳動畫 | 設定 → 編輯器與積木 →「積木動畫（Animate blocks）」關閉（`blocks.animate`） |
| 執行時積木上沒有數值 | 確認在除錯中（F5）、「執行顯示」的「數值」有勾、且改過積木後已重新建置 |
| 舊版 IDE 開新檔 | 格式版本仍是 1；新增的 `parts` 鍵舊版會忽略並照欄位文字產生，結果相同 |

## 4.13 快速鍵總表

| 鍵 | 功能 |
|---|---|
| 雙擊／Enter／F2 | 編輯欄位 |
| Tab／Shift+Tab | 編輯中跳到下／上一個欄位 |
| Esc | 取消編輯、拖曳、Typeblock |
| 任何字母／Ctrl+Space | 開 Typeblock |
| 方向鍵 | 移動選取 |
| Alt+拖曳 | 只拖一塊（不帶下面的） |
| Ctrl+Z／Ctrl+Shift+Z（Ctrl+Y） | 復原／重做 |
| Ctrl+C／X／V／D | 複製／剪下／貼上／就地複製 |
| Ctrl+A／Delete | 全選／刪除 |
| Ctrl+E（Ctrl+/） | 停用／啟用 |
| Ctrl+S／全部儲存 | 存積木與產生檔 |
| Ctrl+Alt+B | 目前的 `.asm` 以積木顯示 |
| 滾輪；Ctrl++（或 Ctrl+=）／Ctrl+-／Ctrl+0 | 縮放；放大／縮小／100% |
| Shift+滾輪／Alt+滾輪 | 左右／上下捲動 |
| 右鍵拖曳、中鍵拖曳、空白鍵+左鍵 | 平移畫面 |
| Enter（工具箱裡） | 把選取的工具箱項目接在選取的積木後面（同雙擊） |
| F5／Shift+F5 | 開始（繼續）除錯／停止 |
| Ctrl+F11／Ctrl+Shift+F11 | 單步 Main／單步 Peri |

> 參考文件：`docs/BLOCKS.md`（模型、格式、規則）、`docs/BLOCKS_EDITOR.md`（操作說明）、`AssemblyCoreIDE/docs/BLOCKS_DESIGN.md`、`BLOCKS_COMPOSITION.md`。

# 第 5 章 虛擬 I2C Edge 裝置

沒有硬體也能把 Peri 讀 sensor 的程式寫完、跑完、驗證完：模擬器裡的 **I2C 裝置**會在 Peri 執行 `EXEC_XFER` 時回答，就像一顆接在 bus 上的真 sensor。本章從零說明怎麼建立一個虛擬裝置、它的檔案格式每一個鍵、怎麼讓程式看到它、怎麼改它回傳的值、怎麼注入錯誤，最後用一個完整的例子把整件事做一遍。

> 本章所有命令列輸出都是實際執行的結果。命令假設工具已經在 PATH 上（`asmhw …`、`asmc …`、`asmsim …`，設定方法見第 10 章 10.0）。本章的完成品放在 `guide/example_ch5/`（Windows：`<發佈資料夾>\guide\example_ch5`；Rocky Linux 的 RPM：`/usr/lib64/assemblycore-ide/guide/example_ch5`），但**你需要建立或修改的每一個檔案，本文都列出全文**，沒有 `guide/` 也能照做。

---

## 5.1 先弄懂三件事

### 5.1.1 裝置住在「環境檔」裡，程式透過 DeviceMap 找到它

```
你的程式 (.asm)                     組譯器                     模擬器
EXEC_XFER READ dev=DEV_TEMP ...  ──► .devmap 0, I2C, 0x48, DEV_TEMP ──► DeviceMap 項目 0 = I2C 位址 0x48
                                                                        │
環境檔 (.cfg)  [device temp] addr = 0x48 kind = virtual ...  ◄──────────┘ 這個位址上的裝置回答
```

- **程式**只寫 DeviceMap 名稱（`dev=DEV_TEMP`）。
- **組譯器**用 `.devmap 項目, I2C, 位址, 名稱` 把名稱對到 DeviceMap 的某一項（0～7）與 7 位元 I2C 位址，寫進映像檔。
- **模擬器**依位址在環境檔的 `[device 名稱]` 裡找裝置。**位址上沒有裝置就回 NACK**（`peri.error` 變 1，`PERI_RX_BUF` 不變）。

這兩半（`.devmap` 與 `[device]`）必須一致。最簡單的做法是**不要手寫它們**，而是寫一份**硬體描述（`.achw`）**，由它產生兩個檔：

```
board.achw ──asmhw gen 或 硬體設計器──►  board.gen.inc      （組譯器定義：.devmap、.service、.equ）
                                    └►  board.gen.env.cfg  （模擬器環境：[device]…）
```

### 5.1.2 兩種內建裝置模型

模擬器內建兩種裝置模型 `scripted` 與 `virtual`，**只有這兩種**：

| 種類 | 一句話 | 什麼時候用 |
|---|---|---|
| `scripted`（預設） | 一張「讀某暫存器就回這些值」的表。**寫入沒有效果**。 | 只想讓程式讀到固定或依序變化的幾個 byte |
| `virtual`（虛擬 I2C 模組） | 行為像一顆真的 sensor：寫入有效、有暫存器指標、數值由**產生器**隨模擬時間產生、可模擬量測時間與 ready 位元、可注入錯誤 | 想要「會動」的數值、要測初始化寫入、要測錯誤處理 |

兩種可以混用在同一個環境檔。

### 5.1.3 沒有內建的 sensor 清單

模擬器不認得「TMP102」或「MPU6050」這些型號。你要告訴它：數值放在哪個暫存器、用什麼格式編碼、換算倍率是多少。這叫 **sensor 定義**（`[sensor 名稱]`）。安裝資料夾的 `lib/sensors/`（Windows：`<發佈資料夾>\lib\sensors\`；Rocky Linux 的 RPM：`/usr/lib64/assemblycore-ide/lib/sensors/`）裡有三份**範例**定義可以直接匯入（TMP102 的定義全文在 5.5.4）：

| 檔案 | 類型 | 預設位址 | 欄位（暫存器、格式、倍率） | 預設產生器 | 量測 |
|---|---|---|---|---|---|
| `TMP102.achw` | 溫度 degC | 0x48 | `temp` = 0x00 s16be ×0.00390625 | 20→30 度斜坡（27,000,000 週期）＋雜訊 0.05 | 每 6,750,000 週期一次 |
| `HDC1080.achw` | 濕度 %RH | 0x40，識別 0xFE=0x54 | `temp` = 0x00 u16be ×0.0025177… −40 degC；`hum` = 0x02 u16be ×0.00152587… | 正弦＋雜訊 | 寫 0x00 後 405,000 週期才有新值 |
| `MPU6050.achw` | 陀螺儀 dps | 0x68，識別 0x75=0x68 | `gyro_x/y/z` = 0x43/0x45/0x47 s16be ×0.00763 | 正弦＋雜訊 | 每 27,000 週期，ready 在 0x3A 位元 0；0x6B 初值 0x40 |

（以上照抄 `lib/sensors/*.achw` 的內容。）

---

## 5.2 建立虛擬裝置的三種方法

| 方法 | 在哪裡 | 產出 |
|---|---|---|
| A. IDE 的**硬體設計器** | 檔案 → 硬體(&H) → 新增硬體描述(&N)... | `.achw` ＋ 兩個產生檔，並自動接到專案 |
| B. 手寫 `.achw`，用 `asmhw gen` 產生 | 任何文字編輯器 ＋ 命令列 | 同上（專案要自己設定） |
| C. 直接手寫環境檔 `[device]` 與 `.devmap` | 文字編輯器 | 不經過描述；兩邊要自己保持一致 |

建議用 A 或 B；C 只適合很小的測試。下面先用 A 一步一步做（5.3），再用 B 做出**同一份**檔案（5.4），然後才講完整格式（5.5）。

---

## 5.3 方法 A：在 IDE 的硬體設計器裡從零建立

目標：一顆位址 0x48 的虛擬溫度 sensor `temp`，暫存器 0x00～0x01 放一個 16 位元、高位元組先的數值，每一步 0.0625 degC，固定回 25 degC；外加一個 2 位元組的服務 `SID_TEMP`，讓 Peri 把讀到的值交給 Main。

### 準備

建立一個空資料夾（例如 `D:\work\vtemp`），在裡面用文字編輯器存一個檔案 `vtemp.acproj`，內容就是下面這 5 行（也可以直接複製 `guide/example_ch5/start/` 整個資料夾，裡面只有這個檔）：

```
# AssemblyCoreIDE project: empty starting point for the chapter 5 walkthrough (copy this folder first)
name = vtemp
call_model = inline
dataflow = warn
output_dir = out
```

這個專案還沒有任何原始碼、環境檔或硬體描述；下面的步驟會一個一個加進去。

### 步驟

1. **開專案**：檔案 → 開啟專案(&P)… → 選你的 `vtemp.acproj`。
   *看到*：視窗標題 `vtemp - AssemblyCoreIDE`。此時「檔案 → 硬體 → 開啟硬體設計器」是灰的（專案還沒有硬體描述）。

2. **新增硬體描述**：檔案 → 硬體(&H) → 新增硬體描述(&N)... → 存檔對話框（標題「新增硬體描述」，類型「硬體描述 (*.achw)」）打 `board`，存在專案資料夾。副檔名 `.achw` 會自動補上。
   *看到*：
   - 輸出面板一行「已建立硬體描述 …/board.achw」。
   - 新分頁開啟**硬體設計器**：左邊元件樹（第一列「板子: board」，下面有「常數」「CSR 暫存器」「I2C 裝置」「Sensor 定義」「服務」「模擬器環境」「裝置資料來源」「目標 profile」「組譯器行 (0)」），右邊是表單，下方是「問題」清單與兩個預覽頁（「產生的定義檔（.inc）」「產生的環境檔」）。
   - 磁碟上**立刻**多了三個檔：`board.achw`、`board.gen.inc`、`board.gen.env.cfg`。
   - 專案檔自動加了三行：`source = board.gen.inc`（排在 sources 第一個）、`environment = board.gen.env.cfg`、`hardware = board.achw`。
   *為什麼*：產生的定義檔要排在你的程式前面，程式才看得到 `DEV_TEMP` 這些名稱；環境檔設成專案的環境，除錯時模擬器才會建立裝置。

3. **新增 I2C 裝置**：按設計器左上的「新增」→「I2C 裝置」。
   *看到*：樹的「I2C 裝置」下多一個 `new_device`，右邊表單：
   | 欄位 | 預設值 |
   |---|---|
   | 名稱 | `new_device` |
   | DeviceMap 名稱（EXEC_XFER dev=...） | `DEV_NEW_DEVICE` |
   | I2C 位址（7 位元） | `0x50`（已被占用時往上找下一個空位址） |
   | DeviceMap | 「DeviceMap 項目 0」（第一個空的項目） |
   | 種類 | `scripted` |
   | 模擬這個裝置 | 勾選 |

4. **填裝置的基本資料**：
   - 名稱：改成 `temp`。
   - DeviceMap 名稱：改成 `DEV_TEMP`。（改名稱**不會**自動改這一欄，要自己改。）
   - I2C 位址：改成 `0x48`。
   - 種類：選 `virtual`。
   *看到*：表單下方的說明換成「虛擬 I2C 模組…」那一段（init／field／gen／measure／fault…），暫存器表的「類型」下拉也換成虛擬模組的類型：`init readonly w1c default autoinc field gen seed measure fault extra_cycles`。

5. **告訴它數值在哪裡、怎麼編碼**：按表格下方的「新增一列」。
   *看到*：多一列「init｜0x00｜0x00」（virtual 裝置新列的預設）。
   - 把這一列的「類型」改成 `field`；「暫存器／名稱」欄填 `value`；「數值」欄填 `0x00 s16be scale=0.0625 unit=degC`。
   *意思*：欄位 `value` 從暫存器 0x00 開始，16 位元有號、高位元組先；暫存器值 ＝ round(數值 ÷ 0.0625)。

6. **給它一個值**：再按「新增一列」，類型改成 `gen`，「暫存器／名稱」填 `value`，「數值」填 `fixed value=25`。
   *意思*：欄位 `value` 一直是 25（degC）。暫存器會是 25 ÷ 0.0625 ＝ 400 ＝ `0x0190`，所以讀 0x00 得 `0x01`、讀 0x01 得 `0x90`。
   *看到*：裝置表單與暫存器表如下圖。

   ![硬體設計器：temp 裝置的表單與暫存器表（virtual、field、gen 兩列）](guide/figures/ch5_designer_virtual_device.png)

7. **新增服務**：「新增」→「服務」。
   *看到*：「服務」下多一個 `NEW_SERVICE`，服務 id（1..15）＝ 1（第一個沒用過的），資料位元組數「未宣告」，線上位元組序「未宣告」。
   - 名稱改 `SID_TEMP`；資料位元組數 `2`；線上位元組序選「big - 高位元組先（感測器送出的順序）」。

8. **看問題清單與預覽**：
   *看到*：下方摘要「沒有問題」。（設計器每次修改都會檢查，還會把產生的檔案真的交給組譯器與模擬器跑一次。）
   「產生的定義檔（.inc）」預覽（也就是 `board.gen.inc` 的全文）：
   ```
   ; Generated by the AssemblyCore Hardware Designer from board.achw -- do not edit; change the description and generate again.
   ; Hardware: board

   .service SID_TEMP = 1, len=2, big

   ; DeviceMap: the physical endpoints EXEC_XFER dev=... selects
   .devmap 0, I2C, 0x48, DEV_TEMP
   ```
   「產生的環境檔」預覽（`board.gen.env.cfg` 的全文）：
   ```
   ; Generated by the AssemblyCore Hardware Designer from board.achw -- do not edit; change the description and generate again.

   [device temp]
   addr = 0x48
   kind = virtual
   field value = 0x00 s16be scale=0.0625 unit=degC
   gen value = fixed value=25
   ```

9. **存檔**：檔案 → 全部儲存(&A)（Ctrl+Shift+S）。
   *結果*：`board.achw` 的內容和 5.4 (1) 列出的描述檔完全相同（設計器寫檔時不保留你自己加的註解）；兩個產生檔也更新成上面的預覽內容。
   *注意*：不存檔也會生效——修改會立刻放進工作區，下一次建置／除錯就用新的；存檔才寫進磁碟。

10. **寫讀取它的程式**：在專案樹的根節點（`vtemp`）按右鍵 →「新增原始碼檔案...」→ 打 `read_temp`（自動補 `.asm`）。
    *看到*：輸出面板「已把 read_temp.asm 加進專案」，新的空白檔案在編輯器開啟。貼上下面的全文（和 `guide/example_ch5/vtemp/read_temp.asm` 相同），Ctrl+S：

    <!-- check: save session=c5 cd=vtemp file=read_temp.asm -->
    ```asm
    ; Chapter 5 worked example: Peri reads the virtual sensor "temp" (I2C 0x48), Main keeps the value.
    .main
    start:
        BR.COND PERI_RESULT_VALID, take        ; wait until Peri has published a result
        JMP start
    take:
        MOV PERI_RESULT_SLOT[0..1] -> MAIN_SCRATCHPAD[0..1]   ; the 2 bytes as they came on the bus (high byte first)
    done:
        BR.COND ALWAYS, done                   ; a branch to itself: Main stops here

    .peri
        EXEC_XFER READ dev=DEV_TEMP, len=2, ptr=0, ext=[0x00]   ; read registers 0x00..0x01 of the sensor
        EXEC_PUB service=SID_TEMP, src=0, len=2                       ; hand the 2 bytes to Main
    stop:
        BR.ALWAYS stop                         ; Peri stops here
    ```
    - `EXEC_XFER READ dev=DEV_TEMP, len=2, ptr=0, ext=[0x00]`：對 DEV_TEMP（0x48）送暫存器位址 0x00，讀 2 個 byte，放進 `PERI_RX_BUF[0..1]`。
    - `EXEC_PUB service=SID_TEMP, src=0, len=2`：把這 2 個 byte 當成服務 1 的結果交給 Main。
    - Main 等 `PERI_RESULT_VALID`，把結果搬到 `MAIN_SCRATCHPAD[0..1]`。
    - 兩邊最後都「跳到自己」停住，只是寫法不同：Main 的分支是 `BR.COND 條件, 目標`（條件 `ALWAYS` ＝一定成立），Peri 的分支把條件寫在指令名稱裡：`BR.條件 目標`，所以是 `BR.ALWAYS stop`。Peri 沒有 `BR.COND` 這個寫法，Main 也沒有 `BR.ALWAYS`。

11. **加情境腳本（自動檢查）**：根節點右鍵 →「新增情境...」→ `read_temp`（自動補 `.scn`），貼上下面的全文，Ctrl+S：
    <!-- check: save session=c5 file=read_temp.scn -->
    ```
    ; scenario for the chapter 5 example: run until both sides stop, then check what Main got
    run idle max 1000000
    expect slot.service_id == 1 :: the result is SID_TEMP
    expect scratch[0] == 0x01 && scratch[1] == 0x90 :: 25 degC / 0.0625 = 400 = 0x0190, high byte first
    expect peri.error == 0 :: the sensor answered (ACK)
    ```

12. **建置**：F7。
    *看到*：輸出面板「建置成功：0 個錯誤、0 個警告」。

13. **除錯執行**：工具列「速度：」選「每秒 100000 週期」（這個程式約 75,000 週期就結束；預設每秒 1000 週期要等一分多鐘），按 F5。
    *看到*：不到一秒兩邊都停下（模擬器停在「idle」）。

14. **看 Main 讀到的值**：檢視 → 記憶體，打開「記憶體」面板，區域保持 `scratch`。
    *看到*：第一列（位移 `00`）是 `01 90 00 00 00 00 00 00`。`01 90` 就是 25 degC：0x0190 ＝ 400，400 × 0.0625 ＝ 25.0。

15. **看裝置卡片**：按 Ctrl+Shift+M（除錯 → 模擬器）打開「模擬器」分頁。
    *看到*：ISA Top 架構圖下方有一張 `temp` 裝置卡片，由上而下是：`temp  0x48  [虛擬]`、「沒有 sensor 定義」、最近一筆交易 `R 0x00 x2 : 01 90`（從暫存器 0x00 讀 2 個 byte）、欄位的值 `value 25.00 degC`、統計「XFER 1 次   NACK 0」（卡片的每一列見 7.14）。

    ![ISA Top 下方的 temp 裝置卡片：XFER 1 次、NACK 0](guide/figures/ch5_isatop_device_card.png)

16. **跑情境腳本**：IDE 目前**沒有執行情境腳本的按鈕**（專案樹只列出它）。用命令列，在專案資料夾執行（工具要在 PATH 上，見 10.0）：
    `asmsim board.gen.inc read_temp.asm --env board.gen.env.cfg --scenario read_temp.scn`
    *看到*：三行 `ok` 與最後一行 `scenario: PASS (3 checks, 0 failures)`（完整輸出見 5.4 (5)）。
    最後按 Shift+F5 停止除錯。

這時你的資料夾裡有 `vtemp.acproj`、`board.achw`、`board.gen.inc`、`board.gen.env.cfg`、`read_temp.asm`、`read_temp.scn` 與建置輸出 `out/`（和 `guide/example_ch5/vtemp/` 相同）。做完以後的專案檔全文：

```
# AssemblyCoreIDE project
name = vtemp
source = board.gen.inc
source = read_temp.asm
environment = board.gen.env.cfg
hardware = board.achw
scenario = read_temp.scn
call_model = inline
dataflow = warn
output_dir = out
```

---

## 5.4 方法 B：手寫 `.achw`，用命令列產生、跑、驗證

不用 IDE 也能做出和 5.3 完全相同的檔案。準備一個資料夾，放三個檔：5.3 步驟 10 的 `read_temp.asm`、步驟 11 的 `read_temp.scn`（照抄上面的全文），以及下面的描述檔 `board.achw`。直接用 5.3 做好的資料夾也可以（裡面已經有這三個檔）。以下命令都在這個資料夾裡執行。

**(1) 描述檔** `board.achw`（全文）：

<!-- check: save session=c5 file=board.achw -->
```ini
; AssemblyCore hardware description. Edited with the Hardware Designer (or by hand); `asmhw` generates the .inc and the environment file from it.

[hardware]
name = board

[device temp]
addr = 0x48
index = 0
symbol = DEV_TEMP
kind = virtual
field value = 0x00 s16be scale=0.0625 unit=degC
gen value = fixed value=25

[service SID_TEMP]
id = 1
len = 2
wire = big
```

**(2) 檢查並產生**

<!-- check: run session=c5 rc=0 -->
```
$ asmhw check board.achw
board.achw: ok
$ asmhw gen board.achw
wrote board.gen.inc and board.gen.env.cfg
```
`asmhw check` 除了檢查描述本身，還會把產生的檔案交給真正的組譯器與模擬器跑一次。結束碼：0 正常、1 描述有錯、2 用法／讀寫錯誤。產生的 `board.gen.inc` 與 `board.gen.env.cfg` 和 5.3 步驟 8 的兩個預覽一字不差。

**(3) 組譯**（產生的 `.inc` 要放在程式**前面**；`out` 資料夾不存在時 `asmc` 會自己建立）

<!-- check: run session=c5 rc=0 -->
```
$ asmc board.gen.inc read_temp.asm -o out/read_temp
Main: code 4 bytes, image 14 bytes -> out/read_temp.main.bin
Peri: code 4 bytes, image 11 bytes -> out/read_temp.peri.bin
```

**(4) 執行，看程式讀到什麼**

<!-- check: run session=c5 excerpt rc=0 -->
```
$ asmsim board.gen.inc read_temp.asm --env board.gen.env.cfg --dump --record run.rec
stopped: idle at cycle 74777 - both domains halted or faulted
main.state: halted  instructions=7
main.scratch:  01 90 00 00 00 00 00 00 00 00 00 00 00 00 00 00
peri.state: halted  instructions=3
slot: valid=0 busy=0 overrun=0 service_id=1
slot.payload:  01 90 00 00 00 00 00 00 00 00 00 00 00 00 00 00
...
```
（節錄。）`main.scratch` 的前兩個 byte `01 90` 就是 25 degC：0x0190 ＝ 400，400 × 0.0625 ＝ 25.0。

錄製檔 `run.rec` 記下了 bus 上那一筆交易（`#` 開頭的標頭省略；格式見 5.9）：
<!-- check: run session=c5 file=run.rec ignore="^#" -->
```
26748 temp R 0x00/1 2 ack 01 90 src=sim
```

**(5) 用情境腳本自動檢查**

<!-- check: run session=c5 rc=0 -->
```
$ asmsim board.gen.inc read_temp.asm --env board.gen.env.cfg --scenario read_temp.scn
     stop: idle at cycle 74777 (both domains halted or faulted)
ok   line 3: the result is SID_TEMP
ok   line 4: 25 degC / 0.0625 = 400 = 0x0190, high byte first
ok   line 5: the sensor answered (ACK)
scenario: PASS (3 checks, 0 failures)
```
結束碼 0。

**(6) 改裝置的值，證明程式真的看到變化**

用文字編輯器把 `board.achw` 的 `gen value = fixed value=25` 改成 `gen value = fixed value=-10`，重新產生、再跑：

<!-- check: edit session=c5 file=board.achw replace="gen value = fixed value=25" with="gen value = fixed value=-10" -->
<!-- check: run session=c5 rc=0 -->
```
$ asmhw gen board.achw
wrote board.gen.inc and board.gen.env.cfg
$ asmsim board.gen.inc read_temp.asm --env board.gen.env.cfg --scenario read_temp.scn
     stop: idle at cycle 74777 (both domains halted or faulted)
ok   line 3: the result is SID_TEMP
FAIL line 4: 25 degC / 0.0625 = 400 = 0x0190, high byte first   [scratch[0] == 0x01 && scratch[1] == 0x90 is false]
ok   line 5: the sensor answered (ACK)
scenario: FAIL (3 checks, 1 failures)
$ asmsim board.gen.inc read_temp.asm --env board.gen.env.cfg --dump
...
main.scratch:  FF 60 00 00 00 00 00 00 00 00 00 00 00 00 00 00
...
```
−10 ÷ 0.0625 ＝ −160 ＝ 16 位元的 `0xFF60`，程式讀到的正是 `FF 60`；情境腳本的檢查因此失敗（結束碼 1）。**做完記得改回 `fixed value=25` 再 `asmhw gen board.achw` 一次**，後面的步驟用的是 25 的版本。

在 IDE 裡做同一件事：在設計器裡點那一列 `gen` 的「數值」改成 `fixed value=-10`，F7、F5。記憶體面板的 `scratch` 第一列變成 `FF 60 …`。若 ISA Top 上出現「（硬體已變更：重新開始 Debug 才會套用）」，表示要先停止（Shift+F5）再開始。

**(7) 位址對不上會怎樣**

把 `board.gen.env.cfg` 複製一份叫 `env_wrong_addr.cfg`，只把 `addr = 0x48` 改成 `addr = 0x49`（程式的 DeviceMap 仍是 0x48）。改好後的全文：

<!-- check: save session=c5 file=env_wrong_addr.cfg -->
```ini
; Generated by the AssemblyCore Hardware Designer from board.achw -- do not edit; change the description and generate again.

[device temp]
addr = 0x49
kind = virtual
field value = 0x00 s16be scale=0.0625 unit=degC
gen value = fixed value=25
```

用它代替產生的環境檔執行：
<!-- check: edit session=c5 file=board.achw replace="gen value = fixed value=-10" with="gen value = fixed value=25" -->
<!-- check: run session=c5 before="asmhw gen board.achw" excerpt rc=0 -->
```
$ asmsim board.gen.inc read_temp.asm --env env_wrong_addr.cfg --dump --record wrong_addr.rec
stopped: idle at cycle 74777 - both domains halted or faulted
main.scratch:  00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00
slot: valid=0 busy=0 overrun=0 service_id=1
signal peri.error: 1
```
（節錄。）0x48 上沒有裝置 → NACK → `peri.error = 1`，讀到的 buffer 是空的，錄製檔 `wrong_addr.rec` 裡除了 `#` 開頭的標頭**沒有任何交易**（沒有裝置回答就不會被錄）。這是「程式看不到裝置」時最典型的樣子。

---

## 5.5 完整檔案格式

### 5.5.1 硬體描述（`.achw`）裡的 `[device 名稱]`

`[區段 名稱]` 加 `key = value`，`;` 起頭是註解。區段名稱就是環境檔裡的裝置名稱。

| 鍵 | 值 | 預設 | 意思 |
|---|---|---|---|
| `addr` | 0x00～0x7F | （必填；程式內部預設 0x68） | 7 位元 I2C 位址，同一份描述裡不可重複 |
| `index` | 0～7 | 省略＝不在 DeviceMap（會警告） | DeviceMap 項目，不可重複 |
| `symbol` | 識別字 | `DEV_<名稱大寫>` | 程式裡 `EXEC_XFER dev=` 用的名稱 |
| `kind` | `scripted`／`virtual` | `scripted` | 裝置模型 |
| `simulated` | `true`／`false` | `true` | `false`：只產生 `.devmap`，環境檔不產生 `[device]`，模擬器對它回 NACK |
| `sensor` | sensor 定義名稱 | 無 | 用一份 `[sensor]` 定義（5.5.4） |
| `description` | 文字 | 無 | 說明，會帶進產生檔的註解 |
| 其他鍵 | 見 5.5.2／5.5.3 | | 原樣寫進環境檔的 `[device]` |

### 5.5.2 `kind = scripted` 的鍵

```ini
[device imu]
addr = 0x68
reg 0x3A = 0x00, 0x00, 0x01        ; 讀 0x3A 依序回 0x00、0x00、0x01，之後一直是最後一個（模擬 ready 位元）
regseq 0x3B = 1, 2, 3              ; 依序回 1、2、3，然後**循環**
block 0x43 = 0x0A 0x00 0x14 0x00   ; 從 0x43 起連續暫存器的固定值
default = 0x00                     ; 沒列出的暫存器
nack = true                        ; 整個裝置不回 ACK
write_nack = true                  ; 只有寫入不回 ACK
extra_cycles = 100                 ; 每筆交易多花的週期（裝置端延遲）
```

- 值是 0～255；`nack`、`write_nack` 只能 `true`／`false`。
- 每次交易讀到某個暫存器，它的計數器加一（多 byte 讀取每個位址各加一），所以 `reg` 的序列是「第幾次讀這個暫存器」。
- **寫入沒有效果**。

### 5.5.3 `kind = virtual`（虛擬 I2C 模組）的鍵

一份**加了註解的完整範例**（每一行都是合法的鍵；實際用時挑你需要的）：

```ini
[device imu]
kind = virtual
addr = 0x68
default = 0x00                       ; 沒有描述的暫存器讀到的值（預設 0）
init 0x75 = 0x68                     ; 暫存器初值；多個 byte = 從 0x75 起的連續暫存器
readonly 0x75 = 0xFF                 ; 這些位元寫入無效（遮罩）
w1c 0x3A = 0x01                      ; 這些位元寫 1 清除、寫 0 不變（遮罩）
autoinc = true                       ; 多 byte 讀寫時暫存器指標逐 byte 加一（預設 true）；false = 全部讀同一個暫存器
field gyro_x = 0x43 s16be scale=0.00763 offset=0 unit=dps   ; 數值在哪、怎麼編碼
gen gyro_x = sine center=0 amp=500 period=270000 + noise amp=5   ; 數值怎麼隨時間變（多個項目用 " + " 相加）
gen temp = ramp from=20 to=30 time=2700000 hold
gen hum = random min=40 max=60 every=read
gen press = table 0:1000, 27000:1002, 54000:1001
seed = 1                             ; 雜訊與亂數的種子（預設 1），同一個種子每次結果一樣
measure = continuous period=27000 ready=0x3A:0     ; 每 27000 週期取一次樣；有新樣本時 0x3A 的位元 0 = 1，讀一次後清 0
; measure = on_write 0x2C delay=405000 ready=0x00:7 ; 另一種：寫 0x2C 才開始量測，405000 週期後才有新值
fault nack_every = 0                 ; 每第 N 筆交易回 NACK（0 = 不注入）
fault stuck = gyro_x after=1000000   ; 週期 1,000,000 之後數值卡住不動
fault jump = temp at=500000 value=85 for=27000     ; 週期 500,000 起 27,000 週期內數值變成 85（for 省略 = 一直）
extra_cycles = 0                     ; 每筆交易的裝置端延遲（週期）
```

**key 會轉成小寫，所以欄位名稱一律用小寫。**

| key | 意思 |
|---|---|
| `init A = b0 b1 ...` | 暫存器 A 起的初值 |
| `default = v` | 其他暫存器的值（預設 0） |
| `readonly A = mask` | 這些位元寫入無效 |
| `w1c A = mask` | 這些位元寫 1 清除、寫 0 不變；同一個暫存器的其他位元照常寫入 |
| `autoinc = true｜false` | 預設 true |
| `field 名稱 = A 格式 [scale=] [offset=] [unit=]` | 格式：`u8 s8 u16be s16be u16le s16le u24be s24be u24le s24le u32be s32be u32le s32le`（u＝無號、s＝有號、be＝高位元組先、le＝低位元組先）。**暫存器原始值 ＝ round((數值 − offset) ÷ scale)**，超出格式範圍時截斷。scale 預設 1、offset 預設 0 |
| `gen 名稱 = 項目 [+ 項目 ...]` | 欄位的產生器（下表），多個項目相加；` + ` 前後要有空白 |
| `seed = n` | 預設 1 |
| `measure = continuous [period=N] [ready=A:位元]` | 每 N 週期取一次樣（省略 period＝每個週期） |
| `measure = on_write A [delay=N] [ready=A:位元]` | 寫到暫存器 A 才開始量測，N 週期後才有新值；新值出來前讀到上一次的值；第一次量測完成前讀到暫存器本來的內容 |
| `fault nack_every = N` | 每第 N 筆交易不回 ACK |
| `fault stuck = 欄位 after=T` | 週期 T 之後數值停在週期 T 的值 |
| `fault jump = 欄位 at=T value=V [for=D]` | 週期 T 起（D 個週期）數值變成 V |
| `extra_cycles = n` | 每筆交易的裝置端延遲 |

**產生器**（時間一律是**模擬週期**，不是電腦時間）：

| 產生器 | 參數 | 值 |
|---|---|---|
| `fixed` | `value=` | 固定值 |
| `ramp` | `from= to= time=` ＋ `hold`（預設）或 `repeat` | 線性變化，到終點後停住或重來 |
| `sine` | `amp= period=` ［`center=` `phase=`］ | center + amp × sin(2π (t + phase) ÷ period) |
| `noise` | `amp=` ［`dist=uniform｜normal`］ | 每個樣本一個擾動：均勻 ±amp，或常態（標準差 amp） |
| `random` | `min= max=` ［`every=sample｜read｜N`］ | min～max 的亂數；`sample`（預設）每個樣本換一次、`read` 每讀一次換、`N` 每 N 週期換 |
| `table` | `t:v, t:v, ...` ［最後加 `step`］ | 依週期內插（`step` 則保持到下一點）；第一點之前用第一個值，最後一點之後用最後一個值 |

其他重點：

- **可重現**：斜坡、正弦、表格只看取樣時間；雜訊、亂數由「種子＋樣本編號」算出；所以同一個程式每次跑結果都一樣，倒轉後重跑也一樣。
- **沒有暫存器位址的寫入**把那個 byte 當成暫存器指標；之後沒有位址的讀取從指標接著讀。
- 從 CSV 檔讀數值**還沒做**，請用 `table`。
- 產生器可能超出欄位格式時，`asmhw check`／設計器會警告（數值會被截斷）。
- 週期與實際時間的換算取決於模擬器的時脈參數 `clock.cpu_hz`（預設 27 MHz：27,000,000 週期＝1 秒），見第 7 章 7.7。

### 5.5.4 Sensor 定義（`[sensor 名稱]`）與 `sensor =`

一份定義可以給好幾個裝置用：

| 鍵 | 意思 |
|---|---|
| `type` | 類型（自由文字，必填；設計器有常用清單：陀螺儀、加速度計、溫度、濕度、氣壓、光照、距離、磁力計） |
| `unit` | 輸出單位（不可有空白）；欄位沒寫 `unit=` 時用它 |
| `addr` | 預設 7 位元位址：設計器裡裝置選這份定義時帶入 |
| `id = 暫存器:值` | 識別暫存器（WHO_AM_I）與讀到的值 |
| `field`、`gen` | 同 5.5.3 |
| `measure`、`init A`、`readonly A`、`w1c A`、`default`、`autoinc`、`seed` | 虛擬模組的其他預設值 |
| `description` | 說明 |

裝置寫 `sensor = 名稱` 時：

- `kind = virtual`：產生環境檔時把定義的鍵展開進 `[device]`（識別暫存器變成 `init`）；**裝置自己寫的同名鍵優先**。
- 每個選了定義的裝置，在產生的 `.inc` 得到暫存器名稱 `.equ 裝置_欄位 = 暫存器`（大寫），程式可以寫 `ext=[TEMP_TEMP]` 而不是 `ext=[0x00]`。
- `kind = scripted`：不展開，定義只用於暫存器名稱。

實際例子：一個資料夾 `sensor_def`（完成品在 `guide/example_ch5/sensor_def/`），描述檔裡放一份 TMP102 的定義（和 `lib/sensors/TMP102.achw` 的內容相同），裝置用它，但自己的 `gen temp = fixed value=25` 蓋掉定義的斜坡。`board.achw` 全文：

<!-- check: save session=c5 cd=sensor_def file=board.achw -->
```ini
[hardware]
name = board

[device temp]
addr = 0x48
index = 0
symbol = DEV_TEMP
kind = virtual
sensor = TMP102
gen temp = fixed value=25

[service SID_TEMP]
id = 1
len = 2
wire = big

[sensor TMP102]
description = TI TMP102 temperature sensor: 12-bit value left-justified in 16 bits, 0.0625 degC per step, 4 conversions per second. The virtual module addresses bytes, so the temperature takes 0x00..0x01 and the configuration register is not modelled
type = 溫度
unit = degC
addr = 0x48
field temp = 0x00 s16be scale=0.00390625
gen temp = ramp from=20 to=30 time=27000000 hold + noise amp=0.05
measure = continuous period=6750000
```

另外兩個檔：`read_temp.asm` 和 5.3 步驟 10 的全文一樣，只有 Peri 那一行的 `ext=[0x00]` 改成 `ext=[TEMP_TEMP]`（用定義產生的暫存器名稱）：

```asm
    EXEC_XFER READ dev=DEV_TEMP, len=2, ptr=0, ext=[TEMP_TEMP]   ; read registers 0x00..0x01 of the sensor
```

`read_temp.scn`（全文；第 4 行改成檢查 25 ÷ 0.00390625 ＝ 6400 ＝ `0x1900`）：

<!-- check: save session=c5 file=read_temp.scn -->
```
; scenario for the chapter 5 example: run until both sides stop, then check what Main got
run idle max 1000000
expect slot.service_id == 1 :: the result is SID_TEMP
expect scratch[0] == 0x19 && scratch[1] == 0x00 :: 25 degC / 0.00390625 = 6400 = 0x1900
expect peri.error == 0 :: the sensor answered (ACK)
```

在 `sensor_def` 資料夾執行（產生的檔案註解行省略）：
<!-- check: edit session=c5 file=read_temp.asm from=../vtemp/read_temp.asm replace="ext=[0x00]" with="ext=[TEMP_TEMP]" -->
<!-- check: run session=c5 rc=0 -->
```
$ asmhw check board.achw
board.achw: ok
$ asmhw gen board.achw
wrote board.gen.inc and board.gen.env.cfg
```
`board.gen.inc`：
<!-- check: run session=c5 file=board.gen.inc ignore="^(;|\s*$)" -->
```
.service SID_TEMP = 1, len=2, big
.devmap 0, I2C, 0x48, DEV_TEMP
.equ TEMP_TEMP = 0x00    ; temp: TMP102
```
`board.gen.env.cfg`（`gen` 是裝置自己的，其他從定義展開）：
<!-- check: run session=c5 file=board.gen.env.cfg ignore="^(;|\s*$)" -->
```
[device temp]
addr = 0x48
kind = virtual
measure = continuous period=6750000
field temp = 0x00 s16be scale=0.00390625 unit=degC
gen temp = fixed value=25
```
執行情境腳本：
<!-- check: run session=c5 rc=0 -->
```
$ asmsim board.gen.inc read_temp.asm --env board.gen.env.cfg --scenario read_temp.scn
     stop: idle at cycle 74777 (both domains halted or faulted)
ok   line 3: the result is SID_TEMP
ok   line 4: 25 degC / 0.00390625 = 6400 = 0x1900
ok   line 5: the sensor answered (ACK)
scenario: PASS (3 checks, 0 failures)
```

**在設計器裡用定義**：「新增」→「從檔案匯入 Sensor 定義...」選 `lib\sensors\TMP102.achw`（或任何含 `[sensor]` 區段的 `.achw`，例如上面這個 `board.achw`；同名的定義會先問再取代）；然後在裝置表單的「Sensor 定義」下拉選 `TMP102`，位址欄自動帶入定義的 `0x48`。自己做定義：「新增」→「Sensor 定義」，預設名稱 `NEW_SENSOR`、類型「溫度」、一個欄位 `value`（`u16be`）；Sensor 定義頁可以匯出到 `lib/sensors`（寫出 `<名稱>.achw` 與 `<名稱>.inc`）。

### 5.5.5 方法 C：不經過描述，直接手寫

環境檔的 `[device]` 區段和 5.5.2／5.5.3 一樣；程式這一邊自己寫：

```asm
.devmap 0, I2C, 0x48, DEV_TEMP       ; DeviceMap 項目 0 = I2C 0x48
.service SID_TEMP = 1, len=2, big
```
兩邊位址不一致時，模擬器就是回 NACK（5.4 (7)）。已經有這種手寫檔案的專案，可以用「檔案 → 硬體 → 接手既有的定義(&A)...」或 `asmhw import --inc defs.inc --env env.cfg -o board.achw` 轉成描述。

---

## 5.6 能不能自己做一種新的裝置模型？

分兩種情況：

- **新的 sensor（暫存器表不同）**：**不用寫程式**。`virtual` 本身就是通用的暫存器表裝置：用 `field`／`gen`／`init`／`readonly`／`w1c`／`measure` 描述任何「暫存器裡放數值」的 sensor，存成 `[sensor]` 定義重複使用（5.5.4）。
- **新的行為**（例如資料帶 CRC、需要特殊協定）：不能只靠設定檔，要修改並重新建置模擬器的 C++ 原始碼（開發用，需要原始碼與建置環境）。開發者的說明在 `docs/EXTENDING.md`「模擬器」表的「新的 I2C 裝置行為」一列。新加的種類會出現在設計器的「種類」下拉清單，但暫存器表的「類型」只提供 `scripted` 與 `virtual` 兩組。
- 例子：`sample/19_hdc1080_humidity` 的說明提到原本規劃用 SHT31，但 SHT31 的資料帶 CRC，虛擬模組做不到，所以改用 HDC1080。
- SPI 等非 I2C 的 bus **尚未實作**。

---

## 5.7 讓數值動起來

5.3、5.4 的裝置一直回同一個值。本節與 5.8 換一個比較完整、會反覆讀 sensor 的程式來試各種產生器與錯誤：範例 `sample/18_tmp102_temperature`（TMP102 溫度 sensor；Peri 大約每 270,000 週期讀一次溫度並發佈，Main 換算後寫進 CSR）。

### 5.7.1 準備：複製範例 18，認識三個檔

把範例 18 整個資料夾複製成你自己的資料夾 `models`，之後都在 `models` 裡操作（範例的位置與「先複製再用」的原因見 10.0.2）。Rocky Linux：

<!-- check: run session=c5m copy=sample/18_tmp102_temperature cd=sample/18_tmp102_temperature skiplines=2 -->
```
$ cp -r /usr/lib64/assemblycore-ide/sample/18_tmp102_temperature models
$ cd models
$ ls
18_tmp102_temperature.acproj
README.md
board.achw
board.gen.env.cfg
board.gen.inc
tmp102.asm
tmp102.scn
```

Windows（cmd）：`xcopy /E /I <發佈資料夾>\sample\18_tmp102_temperature models`，再 `cd models`。

本節用到其中三個檔。它們都是範例原本就有的，下面列出全文，讓你知道每一個名稱從哪裡來（不用改）：

**`tmp102.asm`**（程式）：

<!-- check: run session=c5m file=tmp102.asm -->
```asm
; 18_tmp102_temperature - pattern P-A (docs/EDGE_SENSORS.md 4): a sensor that measures continuously; Peri reads its data register now and then.
; The TMP102 is a virtual I2C module made from the sensor definition in board.achw (copied from lib/sensors/TMP102.achw); the device
; replaces the definition's generator with a fixed 25 degC, so the result can be checked by hand:
;   register = 25 / 0.00390625 = 6400 = 0x1900 (12-bit value left-justified, high byte first)  ->  >> 4 = 400 = 0x0190  (400 x 0.0625 = 25.0 degC)
; Every name below (DEV_TMP102, TMP102_TEMP, SID_TEMP_RAW, TEMP_Q4_L, PERI_CTRL ...) comes from board.achw.

.main
start:
    BR.COND PERI_RESULT_VALID, dispatch
    JMP     start

dispatch:                                   ; which service? (BR does not compare ids: ALU does)
    MOV PERI_RESULT_META[0..1] -> ALU_OPA
    MOV CONST(SID_TEMP_RAW) -> MAIN_SCRATCHPAD[20..21]
    MOV MAIN_SCRATCHPAD[20..21] -> ALU_OPB
    ALU CMP.EQ unsigned
    BR.COND ALU_CMP_TRUE, handle_temp
    JMP     unknown_service

handle_temp:
    MOV PERI_RESULT_SLOT[0..1]  -> MAIN_SCRATCHPAD[0..1]      ; consume: temp_hi temp_lo (the order on the bus)
    MOV MAIN_SCRATCHPAD[1..1]   -> MAIN_SCRATCHPAD[8..8]      ; high byte first on the bus, ALU operands are little-endian:
    MOV MAIN_SCRATCHPAD[0..0]   -> MAIN_SCRATCHPAD[9..9]      ; swap into scratch[8..9]
    MOV MAIN_SCRATCHPAD[8..9]   -> ALU_OPA                    ; 0x1900
    ALU SHR 4 signed                                          ; the 12-bit value: 0x0190 = 400 steps of 0.0625 degC (signed: below 0 degC stays negative)
    MOV ALU_OUT[0..1]           -> MAIN_SCRATCHPAD[10..11]
    EXEC_CSR WRITE_SP TEMP_Q4_L, len=2, ptr=10                ; TEMP_Q4_L = 0x90, TEMP_Q4_H = 0x01
    JMP     start

unknown_service:                            ; the unknown-id path must be explicit (spec 12.7)
    MOV PERI_RESULT_SLOT[0..0] -> MAIN_SCRATCHPAD[12..12]     ; consume and drop
    JMP     start

.peri
service_start:
    EXEC_CSR SET8 PERI_CTRL, PERI_RESET                       ; clear the latches of the previous service
    EXEC_XFER READ dev=DEV_TMP102, len=2, ptr=0, ext=[TMP102_TEMP]   ; the temperature register, 2 bytes
    EXEC_PUB service=SID_TEMP_RAW, src=0, len=2
    EXEC_CSR SET8 PERI_CTRL, PERI_DONE
    EXEC_CSR WRITE8 PERI_TPER, 0xFF                           ; then rest about 4.85 ms (0xFFFF ticks of 13.5 MHz) before the next reading
    EXEC_CSR WRITE8 PERI_TPER_H, 0xFF
    EXEC_CSR SET8 PERI_CTRL, PERI_TIMER_START
rest:
    BR.IF_TIMER_NOT_DONE rest
    JMP service_start
```

**`board.gen.inc`**（組譯器定義，由範例的 `board.achw` 產生：CSR 位址、服務、DeviceMap、暫存器名稱）：

<!-- check: run session=c5m file=board.gen.inc -->
```
; Generated by the AssemblyCore Hardware Designer from board.achw -- do not edit; change the description and generate again.
; Hardware: tmp102_board

.equ POLL_CLEAR_W1P = 0x01
.equ POLL_ARM_W1P = 0x02
.equ PERI_DONE = 0x01
.equ PERI_ERROR_SET = 0x02
.equ PERI_TIMER_START = 0x08
.equ PERI_RESET = 0x04    ; clear poll / error / done latches at the start of a service (spec 13.2)

.csr POLL_MASK = 0x300
.csr POLL_CTRL = 0x301
.csr PERI_CTRL = 0x302
.csr PERI_TPER = 0x310    ; timer period, 2 bytes (low, high)
.csr PERI_TPER_H = 0x311
.csr TEMP_Q4_L = 0x130    ; temperature in 0.0625 degC steps (low byte)
.csr TEMP_Q4_H = 0x131

; which CSR bits start / clear the timer and arm / clear the poll evaluator (lets the assembler check the flows)
.csrbit POLL_CTRL[0] = poll_clear
.csrbit POLL_CTRL[1] = poll_arm
.csrbit PERI_CTRL[3] = timer_start

.service SID_TEMP_RAW = 1, len=2, big    ; TMP102 temperature register: hi lo (12-bit value left-justified)

; DeviceMap: the physical endpoints EXEC_XFER dev=... selects
.devmap 0, I2C, 0x48, DEV_TMP102    ; virtual I2C module made from the sensor definition TMP102

; sensor registers: DEVICE_FIELD = register (from the [sensor] definitions)
.equ TMP102_TEMP = 0x00    ; tmp102: TMP102
```

**`board.gen.env.cfg`**（模擬器環境檔，同樣由 `board.achw` 產生）。本節的每一個 `env_*.cfg` 都**從這個檔複製出來**：

<!-- check: run session=c5m file=board.gen.env.cfg -->
```ini
; Generated by the AssemblyCore Hardware Designer from board.achw -- do not edit; change the description and generate again.

[sim]
tie_order = main peri

[csr POLL_MASK]
addr = 0x300
kind = value
bind = poll_mask

[csr POLL_CTRL]
addr = 0x301
kind = action
bit0 = poll_clear
bit1 = poll_arm

[csr PERI_CTRL]
addr = 0x302
kind = action
bit0 = done_set
bit1 = error_set
bit2 = service_reset
bit3 = timer_start

[csr PERI_TPER]
addr = 0x310
kind = value
bind = timer_period
bytes = 2

[csr TEMP_Q4_L]
addr = 0x130
kind = ram

[csr TEMP_Q4_H]
addr = 0x131
kind = ram

[device tmp102]
addr = 0x48
kind = virtual
measure = continuous period=6750000
field temp = 0x00 s16be scale=0.00390625 unit=degC
gen temp = fixed value=25
```

它有三部分：

| 區段 | 作用 |
|---|---|
| `[sim]` 的 `tie_order = main peri` | 同一個週期兩邊都能動時 Main 先（見 7.1.1） |
| 五個 `[csr …]` 區段 | 程式寫的 CSR 在模擬器裡做什麼：`PERI_TPER` 設定 Peri 計時器的週期、`PERI_CTRL` 的位元 3 啟動計時器、`POLL_*` 是輪詢、`TEMP_Q4_L/H` 是 Main 寫結果的一般記憶體 |
| 最後的 `[device tmp102]` | 虛擬 sensor 本身 |

**本節只改最後的 `[device tmp102]` 區段，前面的 `[sim]` 與五個 `[csr]` 區段一定要原樣留著。** 如果你自己從頭打一個只有 `[device]` 的環境檔，Peri 寫 `PERI_TPER`／`PERI_CTRL` 只會寫進一般記憶體、計時器不會啟動，Peri 就一直停在 `rest` 迴圈：1,200,000 週期內只讀一次 sensor（下面的 5 筆交易變成 1 筆），5.8.1 的 `--until "peri.error"` 也永遠停不下來。

先用沒改過的環境檔跑一次當作對照：每筆讀到的都是 `19 00`（25 度）：

<!-- check: run session=c5m rc=0 -->
```
$ asmsim board.gen.inc tmp102.asm --env board.gen.env.cfg --cycles 1200000 --record fixed.rec
stopped: cycle limit at cycle 1200000
$ cat fixed.rec
# AssemblyCore recording (docs/SIM.md 4e): the transactions the I2C devices answered, in order.
# <cycle> <device> R|W <reg>/<addrLen> <len> ack|nack [bytes ...] [src=<what answered>]
#! version = 1
#! by = asmsim
#! program = tmp102.asm
#! device = tmp102 addr=0x48 kind=virtual
40729 tmp102 R 0x00/1 2 ack 19 00 src=sim
310630 tmp102 R 0x00/1 2 ack 19 00 src=sim
580531 tmp102 R 0x00/1 2 ack 19 00 src=sim
850432 tmp102 R 0x00/1 2 ack 19 00 src=sim
1120333 tmp102 R 0x00/1 2 ack 19 00 src=sim
```
`#` 開頭的是標頭（5.9）；之後每一行是一筆交易：週期、裝置、讀（R）暫存器 0x00、2 個 byte、ACK、讀到的 byte。`0x1900` ＝ 6400，6400 × 0.00390625 ＝ 25 度。以下的錄製檔都省略標頭。

### 5.7.2 一段時間後換值（`table`）

把 `board.gen.env.cfg` 複製成 `env_table.cfg`（Linux `cp board.gen.env.cfg env_table.cfg`，Windows `copy board.gen.env.cfg env_table.cfg`），用文字編輯器把檔案最後的 `[device tmp102]` 區段改成下面這樣——改了兩行：取樣週期改成 27000、產生器改成「週期 500,000 起變成 30 度」；其他區段不動：

<!-- check: edit session=c5m file=env_table.cfg from=board.gen.env.cfg replace="measure = continuous period=6750000" with="measure = continuous period=27000" -->
<!-- check: edit session=c5m file=env_table.cfg replace="gen temp = fixed value=25" with="gen temp = table 0:25, 500000:30 step" -->
<!-- check: run session=c5m file=env_table.cfg excerpt -->
```ini
[device tmp102]
addr = 0x48
kind = virtual
measure = continuous period=27000
field temp = 0x00 s16be scale=0.00390625 unit=degC
gen temp = table 0:25, 500000:30 step
```

執行（只換 `--env` 與 `--record` 的檔名）：

<!-- check: run session=c5m ignore="^#" rc=0 -->
```
$ asmsim board.gen.inc tmp102.asm --env env_table.cfg --cycles 1200000 --record table.rec
stopped: cycle limit at cycle 1200000
$ cat table.rec        （# 開頭的標頭省略）
40729 tmp102 R 0x00/1 2 ack 19 00 src=sim
310630 tmp102 R 0x00/1 2 ack 19 00 src=sim
580531 tmp102 R 0x00/1 2 ack 1E 00 src=sim
850432 tmp102 R 0x00/1 2 ack 1E 00 src=sim
1120333 tmp102 R 0x00/1 2 ack 1E 00 src=sim
```
`0x1900` ＝ 25 度，`0x1E00` ＝ 7680 × 0.00390625 ＝ 30 度：週期 500,000 之後的讀取看到新值。

**為什麼要改 `measure`**：原本的 `period=6750000` 表示每 675 萬週期才取一次樣，模擬 120 萬週期內數值根本不會更新，產生器怎麼變都讀到 `19 00`。

### 5.7.3 連續變化（`sine`）

再複製一份 `env_sine.cfg`，最後的 `[device tmp102]` 區段改成（取樣週期 27000、正弦產生器、加一行 `seed`）：

<!-- check: edit session=c5m file=env_sine.cfg from=board.gen.env.cfg replace="measure = continuous period=6750000" with="measure = continuous period=27000" -->
<!-- check: edit session=c5m file=env_sine.cfg replace="gen temp = fixed value=25" with="gen temp = sine center=25 amp=5 period=1350000" -->
<!-- check: edit session=c5m file=env_sine.cfg insert-after=44 text="seed = 7" -->
<!-- check: run session=c5m file=env_sine.cfg excerpt -->
```ini
[device tmp102]
addr = 0x48
kind = virtual
measure = continuous period=27000
field temp = 0x00 s16be scale=0.00390625 unit=degC
gen temp = sine center=25 amp=5 period=1350000
seed = 7
```

執行：

<!-- check: run session=c5m ignore="^#" rc=0 -->
```
$ asmsim board.gen.inc tmp102.asm --env env_sine.cfg --cycles 1200000 --record sine.rec
stopped: cycle limit at cycle 1200000
$ cat sine.rec        （# 開頭的標頭省略）
40729 tmp102 R 0x00/1 2 ack 19 A0 src=sim
310630 tmp102 R 0x00/1 2 ack 1D E9 src=sim
580531 tmp102 R 0x00/1 2 ack 1B 69 src=sim
850432 tmp102 R 0x00/1 2 ack 15 94 src=sim
1120333 tmp102 R 0x00/1 2 ack 14 7A src=sim
```
換算：25.63、29.91、27.41、21.58、20.48 度，在 20～30 之間擺動。

### 5.7.4 改用 scripted 模型

`env_scripted.cfg` 把同一個裝置換成 scripted：讀 0x00 依序循環回 `0x19, 0x1A`，0x01 固定 `0x00`。複製 `board.gen.env.cfg`，把最後的 `[device tmp102]` 區段**整段**換成：

<!-- check: edit session=c5m file=env_scripted.cfg from=board.gen.env.cfg line=41 text="kind = scripted" -->
<!-- check: edit session=c5m file=env_scripted.cfg line=42 text="regseq 0x00 = 0x19, 0x1A" -->
<!-- check: edit session=c5m file=env_scripted.cfg line=43 text="reg 0x01 = 0x00" -->
<!-- check: edit session=c5m file=env_scripted.cfg delete=44 -->
<!-- check: run session=c5m file=env_scripted.cfg excerpt -->
```ini
[device tmp102]
addr = 0x48
kind = scripted
regseq 0x00 = 0x19, 0x1A
reg 0x01 = 0x00
```

（scripted 裝置沒有 `measure`、`field`、`gen`，那三行要刪掉。）執行：

<!-- check: run session=c5m ignore="^#" rc=0 -->
```
$ asmsim board.gen.inc tmp102.asm --env env_scripted.cfg --cycles 1200000 --record scripted.rec
stopped: cycle limit at cycle 1200000
$ cat scripted.rec        （# 開頭的標頭省略）
40729 tmp102 R 0x00/1 2 ack 19 00 src=sim
310630 tmp102 R 0x00/1 2 ack 1A 00 src=sim
580531 tmp102 R 0x00/1 2 ack 19 00 src=sim
850432 tmp102 R 0x00/1 2 ack 1A 00 src=sim
1120333 tmp102 R 0x00/1 2 ack 19 00 src=sim
```

---

## 5.8 錯誤、NACK 與延遲注入

Peri 程式要能處理「sensor 沒回應」。有六種注入方式：

| 方式 | 寫在哪 | 效果 |
|---|---|---|
| `fault nack_every = N` | 虛擬裝置的鍵 | 每第 N 筆交易 NACK，一直持續 |
| `nack = true`／`write_nack = true` | scripted 裝置的鍵 | 永遠 NACK／寫入 NACK |
| `[inject]` 區段：`at 週期 = nack addr=0x48 count=K`（或 `dev=DeviceMap 項目`） | 環境檔（設計器「模擬器環境」） | 指定週期起，該位址接下來 K 筆交易 NACK |
| 情境腳本 `inject at 週期 nack addr=0x48 count=K`（或 `inject in 週期數 …`） | `.scn` | 同上，只在這次情境 |
| `extra_cycles = n` | 裝置的鍵 | 每筆交易多 n 週期（慢的 sensor） |
| `fault stuck`／`fault jump` | 虛擬裝置的鍵 | 數值卡住／跳到異常值（不是 NACK，是「錯的值」） |

NACK 時：交易以 NACK 結束，設 `peri.error`，`PERI_RX_BUF` 不變，指令照常結束（不會 fault）。

### 5.8.1 實測：`fault nack_every = 3`

在 `models` 資料夾複製 `board.gen.env.cfg` 成 `env_nack.cfg`，在最後的 `[device tmp102]` 區段**最後加一行** `fault nack_every = 3`。區段變成：

<!-- check: edit session=c5m file=env_nack.cfg from=board.gen.env.cfg insert-after=44 text="fault nack_every = 3" -->
<!-- check: run session=c5m file=env_nack.cfg excerpt -->
```ini
[device tmp102]
addr = 0x48
kind = virtual
measure = continuous period=6750000
field temp = 0x00 s16be scale=0.00390625 unit=degC
gen temp = fixed value=25
fault nack_every = 3
```

執行：

<!-- check: run session=c5m ignore="^#" rc=0 -->
```
$ asmsim board.gen.inc tmp102.asm --env env_nack.cfg --cycles 1200000 --record nack.rec
stopped: cycle limit at cycle 1200000
$ cat nack.rec        （# 開頭的標頭省略）
40729 tmp102 R 0x00/1 2 ack 19 00 src=sim
310630 tmp102 R 0x00/1 2 ack 19 00 src=sim
580531 tmp102 R 0x00/1 2 nack src=sim
850432 tmp102 R 0x00/1 2 ack 19 00 src=sim
1120333 tmp102 R 0x00/1 2 ack 19 00 src=sim
```
第 3 筆 NACK。要停在出錯的那一刻：
<!-- check: run session=c5m rc=0 -->
```
$ asmsim board.gen.inc tmp102.asm --env env_nack.cfg --until "peri.error"
stopped: condition at cycle 580531 - until peri.error
```

### 5.8.2 實測：`[inject]` 與情境腳本的 `inject`

**環境檔的 `[inject]`**：再複製一份 `env_inject.cfg`，`[device tmp102]` 區段不動，在**檔案最後**加一個空行和兩行。檔案的最後幾行變成：

<!-- check: edit session=c5m file=env_inject.cfg from=board.gen.env.cfg insert-after=44 text="" -->
<!-- check: edit session=c5m file=env_inject.cfg insert-after=45 text="[inject]" -->
<!-- check: edit session=c5m file=env_inject.cfg insert-after=46 text="at 300000 = nack addr=0x48 count=1" -->
<!-- check: run session=c5m file=env_inject.cfg excerpt -->
```ini
[device tmp102]
addr = 0x48
kind = virtual
measure = continuous period=6750000
field temp = 0x00 s16be scale=0.00390625 unit=degC
gen temp = fixed value=25

[inject]
at 300000 = nack addr=0x48 count=1
```

意思：從週期 300,000 起，位址 0x48 的下一筆交易回 NACK。錄製檔**少了 310630 那一筆**（注入的 NACK 不是裝置回答的，所以不錄）：

<!-- check: run session=c5m ignore="^#" rc=0 -->
```
$ asmsim board.gen.inc tmp102.asm --env env_inject.cfg --cycles 1200000 --record inject.rec
stopped: cycle limit at cycle 1200000
$ cat inject.rec        （# 開頭的標頭省略）
40729 tmp102 R 0x00/1 2 ack 19 00 src=sim
580531 tmp102 R 0x00/1 2 ack 19 00 src=sim
850432 tmp102 R 0x00/1 2 ack 19 00 src=sim
1120333 tmp102 R 0x00/1 2 ack 19 00 src=sim
$ asmsim board.gen.inc tmp102.asm --env env_inject.cfg --until "peri.error"
stopped: condition at cycle 310630 - until peri.error
```

**情境腳本的 `inject`**：回到 5.3／5.4 的 `vtemp` 資料夾，新增一個情境腳本 `read_temp_nack.scn`（全文），讓同一個程式第一次讀取就失敗：

<!-- check: save session=c5 cd=vtemp file=read_temp_nack.scn -->
```
; the same program, but the sensor does not answer its first transaction
inject at 0 nack addr=0x48 count=1
run idle max 1000000
expect peri.error == 1 :: Peri saw the NACK
expect scratch[0] == 0 && scratch[1] == 0 :: nothing new was read (PERI_RX_BUF unchanged)
```

執行：

<!-- check: run session=c5 rc=0 -->
```
$ asmsim board.gen.inc read_temp.asm --env board.gen.env.cfg --scenario read_temp_nack.scn
     stop: idle at cycle 74777 (both domains halted or faulted)
ok   line 4: Peri saw the NACK
ok   line 5: nothing new was read (PERI_RX_BUF unchanged)
scenario: PASS (2 checks, 0 failures)
```
注意這個簡單的程式**沒有檢查錯誤**，照樣把空的 buffer 發佈給 Main——這正是注入要幫你抓的問題。

**`inject at` 與 `inject in`**：`at 週期` 是**絕對**週期（從模擬開始算），`in 週期數` 是**從現在起**再過幾個週期（＝目前的週期＋週期數）。情境腳本一開始的「現在」就是週期 0，所以上面的 `inject at 0` 和第 3 章 3.5 用的 `inject in 0` 效果相同；寫在某個 `run …` 之後時就不同了：`inject in 0` 是「從停下的這一刻起」，`inject at 300000` 永遠是週期 300,000。要「從某一個步驟之後算」用 `in`，要「固定在第幾個週期」用 `at`。環境檔的 `[inject]` 只有 `at`。

### 5.8.3 實測：裝置延遲 `extra_cycles`

還是在 `vtemp` 資料夾。把 `board.gen.env.cfg` 複製成 `env_slow.cfg`，在 `[device temp]` 區段最後加一行 `extra_cycles = 500000`。全文：

<!-- check: save session=c5 file=env_slow.cfg -->
```ini
; Generated by the AssemblyCore Hardware Designer from board.achw -- do not edit; change the description and generate again.

[device temp]
addr = 0x48
kind = virtual
field value = 0x00 s16be scale=0.0625 unit=degC
gen value = fixed value=25
extra_cycles = 500000
```

執行：

<!-- check: run session=c5 excerpt rc=0 -->
```
$ asmsim board.gen.inc read_temp.asm --env env_slow.cfg --dump --record slow.rec
stopped: idle at cycle 569689 - both domains halted or faulted
main.scratch:  01 90 00 00 00 00 00 00 00 00 00 00 00 00 00 00
```
（節錄。）值一樣是 `01 90`，但整個程式從 74,777 週期拖到 569,689 週期才結束。延遲小的時候（試過 5000）結束週期不一定變，因為 Main 等待迴圈本身的取指令時間就比它長。

---

## 5.9 看 bus 上發生了什麼

| 工具 | 怎麼開 | 看到 |
|---|---|---|
| 錄製檔 | `asmsim --record FILE`；IDE 即時轉送時自動（第 6 章） | 每筆**裝置回答過的**交易：`<週期> <裝置> R｜W <暫存器>/<位址長度> <長度> ack｜nack [byte…] [src=來源]` |
| 事件 CSV | `asmsim --events FILE` | 每個事件一列，含指令發出（`issue`）、bus 交易（`bus`，例如 `i2c.read`）、取指令（`eeprom.fetch`） |
| 指令追蹤 | `asmsim --trace FILE` | 兩個 domain 每條指令 |
| VCD | `asmsim --vcd FILE` | GTKWave 波形 |
| 結束狀態 | `asmsim --dump` | `main.scratch`、`slot`、`peri.rx`、訊號 `peri.error`… |
| ISA Top 裝置卡片 | IDE 除錯中（7.14） | 每個 `[device]` 一張：來源（「虛擬」、轉接器名稱、重播檔）、「XFER N 次   NACK M」、最近一筆交易、每個欄位「如果在這個週期讀取，會得到的值」；點卡片在硬體設計器中顯示該裝置 |

錄製檔開頭有標頭，例如：
```
# AssemblyCore recording (docs/SIM.md 4e): the transactions the I2C devices answered, in order.
# <cycle> <device> R|W <reg>/<addrLen> <len> ack|nack [bytes ...] [src=<what answered>]
#! version = 1
#! by = asmsim
```

事件 CSV 裡一次讀取長這樣（`sample/18` 的程式，`--events`）：
<!-- check: run copy=sample cd=sample/18_tmp102_temperature cmd="asmsim board.gen.inc tmp102.asm --env board.gen.env.cfg --cycles 100000 --events run.csv" file=run.csv excerpt -->
```
37689,peri,issue,2,"EXEC_XFER READ dev=DEV_TMP102, len=2, ptr=0, ext=[TMP102_TEMP]",...
40729,peri,bus,4,"i2c.read","",72,1,2
```
（72 ＝ 0x48。）

**「掃描 bus」只對真實轉接器有效**：硬體設計器的「掃描匯流排」是對 CH341 連線上的真 bus 掃描（第 6 章），不會列出虛擬裝置。要確認虛擬裝置「在」，看三件事：產生的環境檔有那個 `[device]`、`.devmap` 位址和它相同、執行後卡片的 XFER 次數增加而 NACK 是 0（或錄製檔有 `ack` 的那一行）。

---

## 5.10 現成的範例

| 範例 | 看什麼 |
|---|---|
| `sample/02_imu_gyro` | 完整 Main＋Peri 流程：Poll、讀狀態、讀 6 byte 陀螺儀資料、發佈 |
| `sample/18_tmp102_temperature` | 連續量測的 sensor，定期讀（本章 `models/` 的來源） |
| `sample/19_hdc1080_humidity` | 先觸發量測、等、再讀（`measure = on_write`） |
| `sample/20_multi_sensor` | 同一條 bus 三顆 sensor，Main 依服務 id 分派 |
| `sample/21_sensor_watch` | 同 20，但產生器會變化，適合在 ISA Top 上看卡片數值動 |
| `sample/23_timing_watch` | 以 21 為基礎加上畫面時序與 Main Timer |
| `sample/24_csr_readback` | CSR 讀回（不是 I2C，但常和 sensor 結果一起用） |

---

## 5.11 疑難排解

| 症狀 | 原因與處理 |
|---|---|
| `peri.error` 變 1、讀到全 0 | 位址上沒有裝置：比對 `.devmap` 與 `[device] addr`；裝置是否 `simulated = false`；專案的 `environment =` 是否指到產生的環境檔 |
| 數值一直不變 | `measure = continuous period=N` 的 N 比你跑的週期長；或 `on_write` 的量測沒被觸發 |
| 組譯錯誤「不認得 DEV_…」 | 產生的 `.inc` 沒有排在程式前面（命令列要寫在前面；專案的 sources 要排第一個） |
| 讀到的 byte 順序相反 | `field` 的 `be`／`le` 與程式的假設不同；服務的 `wire` 只影響組譯器檢查 |
| 數值被截斷 | `(數值 − offset) ÷ scale` 超出格式範圍；設計器／`asmhw check` 會警告 |
| 欄位名稱「找不到」 | 欄位名稱要小寫 |

---

## 5.12 本章小結

- 虛擬裝置住在**環境檔**的 `[device 名稱]` 區段；程式用 `.devmap` 的名稱找它，兩邊的 **I2C 位址必須相同**，否則 NACK（`peri.error = 1`）。
- 不要手寫兩邊：寫一份**硬體描述**（`.achw`），用 IDE 的硬體設計器（5.3）或 `asmhw gen`（5.4）產生 `board.gen.inc` 與 `board.gen.env.cfg`；產生的 `.inc` 排在程式前面。
- 兩種裝置模型：`scripted`（讀某暫存器回固定或依序的值）與 `virtual`（`field` 說數值在哪、怎麼編碼，`gen` 說數值怎麼隨模擬週期變，`measure` 說多久取一次樣）。常用的 sensor 寫成 `[sensor]` 定義重複使用（5.5.4）。
- 改產生器或裝置時，**從產生的環境檔複製一份再改 `[device]` 區段**，其他區段（`[sim]`、`[csr …]`）原樣保留（5.7.1）。
- 錯誤注入：`fault nack_every`、`[inject]`、情境腳本的 `inject at／in`、`extra_cycles`、`fault stuck／jump`（5.8）。
- 驗證：IDE 裡看記憶體面板與 ISA Top 的裝置卡片（XFER／NACK 次數）；命令列用 `asmsim --dump`、`--record`、`--scenario`（IDE 沒有執行情境腳本的按鈕）。

# 第 6 章 真實 I2C Edge 裝置

第 5 章的虛擬裝置是模擬器自己編出來的數值。本章讓**真實的 sensor** 回答：IDE 除錯時，Peri 對某個裝置的每一筆 `EXEC_XFER` 經由一塊 USB 轉 I2C 轉接器送到真正的 bus 上（**即時轉送，live**），回來的 byte 交給程式；同時可以把 sensor 的回答**錄製**成檔案，之後沒有硬體也能**重播**。

> **重要：本章所有和 CH341 實機有關的步驟（接線、測試連線、掃描、插上時自動加入裝置、即時轉送、實機錄製、拔線後的行為）都「未在實機上驗證」。** 這些功能只用模擬出來的連線測試過，還沒有實際接上 CH341 與 sensor 跑過。這些段落都標示 **【未實機驗證】**，描述的是程式設計上的行為，不是實測結果。**錄製與重播**（6.8）則已用 `asmsim` 實際執行，輸出都是真的。

---

## 6.1 支援什麼、不支援什麼

| 項目 | 狀態 |
|---|---|
| 轉接器類型 | `ch341`（CH341）、`ch347`（CH347）、`ftdi`（FT2232H／FT4232H）、`ft4222`、`cp2112`、`mcp2221`、`ft260`（`[connection]` 的 `type`）。本章以 CH341 為例；**CH341 以外的類型都還沒有接硬體實測（未確認）** |
| 平台 | **只有 Windows**：經 AutoDetectDevice 函式庫，執行時才載入廠商 DLL（發佈資料夾已附）。Linux 版遇到 CH341 會回報「CH341 is supported on Windows only (docs/EDGE_SENSORS.md R-16)」，其他類型回報需要 Windows 版。Linux 上需要驅動（.ko）的模組，等廠商提供官方 Linux 驅動並整合後的新版才支援 |
| 速度 | CH341：20／100／400／750 kHz；CH347、CP2112、MCP2221：100／400；FTDI 系列與 FT260：100／400／1000 |
| 即時轉送 | 只在 **IDE** 除錯時。`asmsim` 與 `sample/check_samples.py` 沒有即時連線，該裝置由它原本的模型（虛擬 I2C 模組或 scripted）回答 |
| 重播錄製檔 | IDE、`asmsim --replay`、`check_samples.py` 都可以 |
| 插上轉接器時自動加入裝置 | 已實作（6.5），**未實機驗證** |
| 實機驗證工具（診斷報告、`acide_hwcheck`） | 已實作（6.6）；實機驗證 V-1～V-11 **暫緩（硬體不足）** |
| COM port／serial 轉送板、SC18IM70x、讀 CSV 數值 | **尚未實作** |
| SPI | **尚未實作** |

**CH341 的天生限制（R-13）**：CH341 **不回報 NACK**。沒接上的 sensor 不會回錯誤，而是「成功」讀到 `0xFF`。所以：
- 位址打錯或線沒接好時，程式讀到的是 `0xFF`，看起來像「有資料」。
- Peri 的 NACK 處理路徑用 CH341 **測不到**——要測請用第 5 章的錯誤注入。
- 匯流排掃描只能用「讀到的內容」猜，結果不一定準。

---

## 6.2 接線、驅動與安全 【未實機驗證】

照 `docs/EDGE_SENSORS.md` 10.11.5 的檢查清單：

| # | 項目 | 做法 |
|---|---|---|
| C-1 | 模組工作模式 | 模組跳線設在 I2C／SPI 模式：Windows 裝置管理員看到 **1A86:5512**，而不是 COM port |
| C-2 | I/O 電壓 | 跳線切到 **3.3 V**（很多 CH341A 模組預設 5 V），或確認 sensor 模組能承受 5 V |
| C-3 | 驅動與 DLL | 安裝沁恆（WCH）CH341PAR 驅動；`CH341DLLA64.DLL` 已在發佈資料夾（IDE 執行檔旁邊），被刪掉時才會出現下面的訊息。找不到時 IDE 照常啟動，開始模擬時才說明：「CH341DLLA64.DLL was not found: install the WCH CH341 driver (CH341PAR) or put the DLL next to the IDE」 |
| C-4 | 接線確認 | SDA、SCL、3.3 V、GND。先讀 sensor 的識別暫存器（例如 MPU6050 的 WHO_AM_I 0x75 應讀到 0x68）；讀到 0xFF 要當成「可能沒接上」 |
| C-5 | 不能模擬的部分 | NACK 路徑與 ACK 掃描結果不可信；測 NACK 改用虛擬模組的錯誤注入或重播 |
| C-6 | clock stretching | 選不需要 stretching 的 sensor（例如 MPU6050）；避開 BNO055、HTU21D hold 模式等（R-14） |

**安全**：

- **R-15 電壓**：I2C 側一律 3.3 V（或依 sensor 規格），必要時加準位轉換。**不要**接 USB 轉 RS-232（DB9）模組——那是 ±12 V，會燒壞元件。
- **R-14 clock stretching**：CH341 一般認為不支援，用 stretching 的 sensor 可能讀錯。
- **R-16 平台**：只有 Windows。
- 即時轉送會**真的寫入** sensor 的暫存器（例如喚醒、設定量測範圍）。程式寫錯暫存器，影響的是實體元件；第一次接新 sensor 前，先用虛擬模組（第 5 章）把程式跑對。

---

## 6.3 設定：`[connection]` 與 `[datasource]`

這兩個區段寫在硬體描述（`.achw`）裡，**不會**寫進產生的 `.inc` 與環境檔。

```ini
[connection bench]          ; 一塊轉接器；名稱是識別字
type = ch341                ; 目前唯一的類型
speed = 400                 ; I2C kHz：20 / 100 / 400 / 750
description = CH341A module in I2C mode (1A86:5512), I/O at 3.3 V

[datasource]                ; 每行一個裝置
mpu6050 = live bench                          ; 裝置 = live 連線 [addr=實體位址] [on_mismatch=stop|virtual|live]
tmp102 = live bench addr=0x49                 ; 真實 bus 上的位址和描述裡不同時
hdc1080 = replay rec/hdc_bench.rec on_mismatch=virtual   ; 裝置 = replay 檔案 [on_mismatch=stop|virtual]
```

| 鍵 | 值 | 預設 |
|---|---|---|
| `live 連線` | `[connection]` 的名稱 | — |
| `addr=` | 真實 bus 上的 7 位元位址 | 等於裝置的 `addr` |
| `replay 檔案` | 錄製檔，相對於 `.achw` 的資料夾；有空白時加引號 | — |
| `on_mismatch=` | `stop`：停止並報錯；`virtual`：改用裝置原本的模型，從它的初始狀態開始；`live`：只用於即時轉送，丟掉錄製剩下的部分，改由真實 sensor 回答 | `stop` |

- 沒列在 `[datasource]` 的裝置照舊由模擬器的模型回答。
- **用哪一顆轉接器**是**本機設定**，不寫進專案：有序號的轉接器（例如 CH347、FTDI 系列）綁序號（IDE 設定鍵 `live.serial.<專案檔>.<連線>`），插在哪個插孔都找同一台；沒有序號的（CH341）用 index（`live.index.<專案檔>.<連線>`，預設 0，第一塊插上的是 0）。換電腦只要在設計器重選（6.4）。
- **錄製**開關也是本機設定 `live.record`，**預設開**。
- 驗證規則（`asmhw check`、設計器的問題清單）：連線名稱是識別字且不重複；類型是 6.1 列的 7 種之一；速度要是該類型的值之一；**ch341 一律給一個警告**（不回報 NACK）；資料來源的裝置要存在且是模擬中的裝置、每個裝置最多一行、同一條連線上的實體位址不可重複；`replay` 要有檔案；重播不能用 `on_mismatch=live`。

實際檢查範例 22 的 `board.achw`（`[connection bench]` ＋ `mpu6050 = live bench`）。在複製出來的範例資料夾執行（工具放上 PATH、複製 `sample` 的做法見第 10 章 10.0）：
<!-- check: run session=c6 copy=sample cd=sample/22_ch341_mpu6050 skiplines=1 rc=0 -->
```
$ cd ~/ac_work/22_ch341_mpu6050
$ asmhw check board.achw
board.achw: warning connection bench: a CH341 does not report NACK: a device that is not connected reads 0xFF (docs/EDGE_SENSORS.md R-13)
board.achw: ok
```
結束碼 0（警告不算錯誤）。

---

## 6.4 在硬體設計器裡設定 【未實機驗證】

開啟專案後：檔案 → 硬體(&H) → 開啟硬體設計器(&O)，點左邊樹的「**裝置資料來源**」。頁面有：

**「連線（轉接器）」表**：欄位「名稱」「類型」「轉接器（本機）」「I2C kHz」「說明」「狀態」。

- 「轉接器（本機）」下拉列出這台電腦上偵測到的、這個類型的轉接器與它的狀態（例如「CH341 #0 - 已插上」），選了就綁定它（有序號時綁序號）；綁定的轉接器沒插時顯示「序號（未插上）」；最後是「#n（依 index）」。
- 「狀態」：「已插上」「使用中（除錯）」「使用中被拔除（除錯）」「未插上」，或這個類型列不出來的原因。
- 「I2C kHz」只列該類型支援的速度（例如 CH347 只有 100／400）。

按鈕：

| 按鈕 | 作用 |
|---|---|
| 新增連線 | 加一條 ch341 連線 |
| 移除連線 | 刪除選取的連線；用它的資料來源一起刪除（那些裝置回到模擬器） |
| 測試連線 | 開啟轉接器，讀這條連線**第一個裝置**的識別暫存器（sensor 定義的 `id`，沒有時讀 0x00），顯示讀到的值與是否符合。sample 22 接好時應顯示 `0x68 (the expected identity: OK)`（摘自 sample 22 README，未實機驗證） |
| 掃描匯流排 | 逐一試選定連線上的位址 0x08～0x77，列出「位址」「讀到的值」「可能是」（識別碼相符的 sensor）；每列有「指定給裝置」，把一個模擬中的裝置的來源改成 live、這條連線（位址不同時自動寫 `addr=`）。CH341 的判斷方式：從暫存器 0x00 讀 2 byte，**不是兩個都 0xFF 才算有裝置**；0x00／0x01 剛好都讀到 0xFF 的裝置會漏掉 |

**「裝置與資料來源」表**：每個模擬中的裝置一列。「來源」下拉：
- 「模擬器（虛擬 I2C 模組）」或「模擬器（scripted 模型）」（依裝置種類）
- 「live（真實 sensor）」：再選連線、填「真實 bus 上的位址」
- 「重播（錄製檔）」：填檔名或按「...」選（對話框「選擇錄製檔」，類型「錄製檔 (*.rec)」）
- 「對不上時」：「停止並報錯」／「改用模擬器的模型繼續」／「重新讀寫真實 sensor」（最後一項只有 live 有）

表下方的勾選「錄製真實 sensor 的回答（輸出資料夾裡的 .rec 檔，每次模擬停下時寫入）」就是 `live.record`。

**狀態列的「USB-I2C：n」**：這台電腦上插著幾個 USB 轉 I2C 轉接器；滑鼠移上去列出每一個與它的狀態，按一下重新尋找。插上或拔掉轉接器時清單自動更新（設定「監看 USB-I2C 轉接器插拔」，`live.hotplug`，預設開），輸出面板寫一行「[adapters] … 已插上／已拔除」。插拔監看只有 Windows 版有；Linux 版按一下狀態列才重新尋找。（本手冊撰寫時沒有接硬體實測插拔（未確認）。）

---

## 6.5 插上轉接器時自動加入裝置 【未實機驗證】

不必先在設計器裡手動新增連線與裝置：開著專案插上一台**專案還沒用到**的轉接器，IDE 會問要不要掃描它的 bus，把認得的 sensor 加進硬體描述（`docs/EDGE_SENSORS.md` 10.19）。畫面文字以繁體中文介面為準（英文介面是程式裡的原文，見 `docs/EDGE_SENSORS.md` 10.19）。**本節都沒有接硬體實測**，描述的是程式設計上的行為，範例中的序號 `SN01` 與位址是示意。

**事前**：開啟專案、**不要在除錯中**；設定「插入轉接器時加入 sensor」（`live.autodetect`）是預設的「先詢問」；sensor 要有定義：專案 `.achw` 的 `[sensor]`，或發佈資料夾 `lib/sensors/` 裡的範例定義（MPU6050、TMP102、HDC1080，第 5 章）。

1. **插上轉接器**（例如一台序號 SN01 的 CH347，bus 上接一顆 MPU6050）。
   *應有的結果*：輸出面板一行「[adapters] CH347 SN01 已插上」，編輯器分頁的**上方**出現一條提示列：
   ```
   已插入 CH347 SN01：要掃描它匯流排上的 sensor 並加入硬體描述嗎？   [掃描並加入裝置] [略過]
   ```
   - 專案已經有連線綁這台轉接器（6.4 的「轉接器（本機）」）時**不會**出現：它已經在用了。
   - 專案**沒有**硬體描述時，文字是「已插入 CH347 SN01。這個專案沒有硬體描述：要建立一份，並加入在這個轉接器匯流排上找到的 sensor 嗎？」，按鈕是 [建立並加入裝置]：按下後先在專案資料夾建立 `<專案名>.achw`（輸出面板「已建立硬體描述 …」），再做下面的步驟。即使最後沒找到 sensor，這個新描述也會留著。
   - 按 [略過] 只是關掉提示列，什麼都不改；拔掉再插上會再問一次。
2. **按 [掃描並加入裝置]**。提示列改成「正在 CH347 SN01 上尋找 sensor：位址 0x..」，位址從 0x08 數到 0x77，旁邊是 [停止]（按了停在下一個位址，已找到的照樣列出）。掃描在背景執行，期間可以繼續編輯。
3. **確認視窗**「加入在 CH347 SN01 上找到的 sensor」出現，上方說明「以下變更會寫入硬體描述（board.achw）。取消勾選的裝置不會加入。」，表格三欄「新增」「位址」「內容」。例如專案裡原本已有一個模擬的 `mpu6050`（0x68），bus 上另有一顆不認識的元件在 0x50（示意）：
   ```
   新增  位址   內容
                連線 ch347_sn01（CH347，100 kHz），綁定到 CH347 SN01
   [x]   0x68   新裝置 mpu6050_2：MPU6050，DeviceMap 1，經由 ch347_sn01 連到實體 -- simulated at 0x69: 0x68 is mpu6050's
         0x50   有回應（讀到 0x12 0x34），無法辨識（不加入）
   ```
   - 第一列是要新增的**連線**：名稱＝類型＋序號（沒有序號的 CH341 是 `ch341_0` 這類 index），速度 100 kHz，綁這台轉接器。
   - 每個**認得的 sensor**（識別暫存器的值對上 sensor 定義）一列，前面有勾選框：不想加的就取消勾選。**一律新增**一個裝置，即使專案已有同一種 sensor 的模擬裝置（上例新增的是 `mpu6050_2`，原本的 `mpu6050` 不動）；模擬位址被占用時改用下一個空的（0x69），真實 bus 上仍用 0x68。定義來自 `lib/sensors/` 時後面註明「（它的 sensor 定義會從 library 加入）」，定義一起加入。
   - 有回應但**認不得**的位址只列出、**不加入**；要用它請在設計器的 [掃描匯流排] 自己指定（6.4）。
   - 加不進去的（DeviceMap 0～7 都用完、模擬 bus 沒有空位址）寫「`<sensor>：不加入 -- <原因>`」（原因是英文）。上例最後一段「simulated at …」的註明也是英文。
4. **按 [新增]**（[取消] 什麼都不改）。*應有的結果*：
   - 硬體描述存檔，多了這幾段（示意）；產生的 `.inc` 與環境檔一起重新產生，多了常數 `DEV_MPU6050_2`：
     ```ini
     [device mpu6050_2]
     description = MPU6050 found at 0x68 on ch347_sn01
     addr = 0x69
     index = 1
     kind = virtual
     sensor = MPU6050

     [connection ch347_sn01]
     description = added when CH347 SN01 was plugged in
     type = ch347
     speed = 100

     [datasource]
     mpu6050_2 = live ch347_sn01 addr=0x68
     ```
   - 新連線綁這台轉接器（有序號綁序號，換插孔也找得到；本機設定，不寫進專案，6.3）。
   - 輸出面板每項改變一行（改變的內容是英文），例如「[adapters] 已加入 board.achw：connection ch347_sn01 (ch347, 100 kHz)」「[adapters] 已加入 board.achw：device mpu6050_2 (MPU6050, DeviceMap 1, real address 0x68; simulated at 0x69: 0x68 is mpu6050's) = live ch347_sn01」；狀態列短暫顯示「已把在 CH347 SN01 上找到的 sensor 加入硬體描述」；接著自動重新建置。
   - **你的程式不會被修改**：要讀新的 sensor，自己在程式裡用 `DEV_MPU6050_2`（第 5 章的寫法）。`kind = virtual` 表示這條連線失敗、或在 `asmsim` 裡跑時，由它的虛擬 I2C 模組回答。
5. **F5 開始除錯**。ISA Top 的裝置卡片：

   | 卡片 | 外框 | 連到卡片的分支線 |
   |---|---|---|
   | 真實 Edge 裝置，live（綠） | 綠色**粗**外框 | 綠色 |
   | 真實 Edge 裝置，轉接器已拔除（紅，「（已拔除）」） | 紅色**粗**外框 | 紅色 |
   | 虛擬（藍）、連線失敗後改用虛擬（琥珀）、重播（紫） | 細外框 | 灰色（與 bus 同色） |

   一眼就能分出哪些卡片接的是真的 sensor。（未實機驗證；本手冊未附截圖。）

### 除錯中插上轉接器

除錯中**不會**出現提示列，硬體描述在除錯中也不會被改：輸出面板寫一行「[adapters] CH347 SN01：除錯結束後會詢問是否掃描它的 sensor」。停止除錯後提示列才出現（這期間又拔掉的就不問）。同時插上好幾台時一次問一台。

### 設定

**工具 > 設定(S)...**（Ctrl+,，第 8 章 8.6）的「模擬與除錯」頁，「插入轉接器時加入 sensor」，鍵 `live.autodetect`：

| 值 | 行為 |
|---|---|
| 先詢問 `ask`（預設） | 出現提示列，按了才掃描 |
| 不詢問直接掃描 `auto` | 不問，直接掃描；確認視窗照樣出現，按 [新增] 才改 |
| 關閉 `off` | 什麼都不做 |

提示來自轉接器清單（6.4 的「USB-I2C：n」）。「監看 USB-I2C 轉接器插拔」（`live.hotplug`）關掉時，要按狀態列的「USB-I2C：n」重新尋找，清單看到新的轉接器才會提示。

### 沒找到或掃描失敗

| 提示列 | 意思 |
|---|---|
| 在 CH347 SN01 上沒有找到已知的 sensor（另有 n 個位址有回應：…） | 沒有認得的 sensor，什麼都沒加；有回應的位址到設計器的 [掃描匯流排] 指定 |
| 在 CH347 SN01 上尋找 sensor 失敗：`<原因>` | 轉接器開不起來（被別的程式占用、廠商 DLL 不在、在 Linux 上…），原因也寫在輸出面板 |
| 請先停止除錯：除錯時不會修改硬體描述 | 在確認視窗開著時開始了除錯；停止除錯後再插一次 |

CH341 不回報 NACK（6.1），掃描靠讀到的內容判斷：0x00／0x01 剛好都讀到 0xFF 的 sensor 會漏掉，請用設計器手動指定（6.4）。

---

## 6.6 實機驗證與診斷 【未實機驗證】

6.4～6.5 的轉接器功能都還沒有接硬體實測（**軟體部分完成，實機測試暫緩（硬體不足），2026-12-15**）。硬體到了以後，照 `docs/EDGE_HW_VERIFICATION.md` 逐項做 V-1～V-11（每項的步驟、應有的畫面、先跑哪個指令、要記錄什麼），結果填 `docs/EDGE_HW_RECORD.md`（每項一張表：日期、測試者、轉接器型號／序號、IDE 版本、結果 通過／失敗／未測、備註）。兩份文件在原始碼的 `docs/` 與發佈資料夾的 `docs/`。

幫忙確認的工具有兩個，產生**同一份**英文報告（要附在紀錄或問題回報裡，所以不翻譯）：

| 工具 | 用途 |
|---|---|
| IDE：**說明 > 轉接器診斷...** | 視窗「轉接器診斷」顯示報告；[重新整理] 重新尋找轉接器並重做報告，[複製] 複製到剪貼簿，[儲存...] 存成文字檔（預設 `adapter_report.txt`）。包含 IDE 的實際狀態：每台轉接器的狀態、`live.*` 設定、開啟中專案的連線綁哪一台、最近 5 次掃描（插上時的掃描與設計器的 [掃描匯流排]） |
| 命令列：`acide_hwcheck`（發佈資料夾裡，IDE 執行檔旁邊） | 不開 IDE 就能確認硬體與驅動：`list` 列出轉接器、`watch` 印出插拔事件、`scan` 掃描一台轉接器的 bus 並印出 IDE 會加入什麼（**不寫任何檔案**）、`report` 印出報告。用法見第 10 章 10.6 |

建議的順序：**先**用 `acide_hwcheck` 確認這台電腦看得到轉接器、bus 上讀得到 sensor；**再**開 IDE 照 6.5 操作。`acide_hwcheck` 正常而 IDE 不對，是 IDE 的問題；`acide_hwcheck` 也不對，先查接線、驅動與 DLL（6.2）。

報告的樣子（格式固定，`<…>` 是各台電腦不同的部分；掃描的段落只有掃描過才有）：
```
USB-I2C adapter report
program: <程式與版本>
platform: <平台>
time: <日期 時間>
AutoDetectDevice library: linked
CH341 driver: library
plug-in watching: on
connection types: ch341 ch347 ftdi ft4222 cp2112 mcp2221 ft260

[adapters] 1
  <標籤>  type=ch347 index=0 serial=<序號> state=free

[settings]
  live.autodetect = ask
  ...

[project] <專案檔>
  connection ch347_sn01  type=ch347 adapter=serial <序號>  plugged in

[scans] 1
  scan of <轉接器> (serial <序號>) at 100 kHz, <日期 時間>
    0x68  ack   00=<值> 01=<值>  MPU6050
    0x50  ack   00=<值> 01=<值>  (identity not known)
```
- `state`：`free`（插著、沒人用）、`in use (debug)`（除錯、測試連線或掃描正在用）、`unplugged (debug)`（使用中被拔除）。CH341 那一行多一個 `no-nack`（收不到 NACK，6.1）。
- 掃描每列：位址、`ack`（有 ACK 才找到）或 `read`（CH341：暫存器 0x00／0x01 不是兩個都讀到 0xFF 才找到）、這兩個暫存器讀到的值、認得的 sensor 或 `(identity not known)`。
- 列不出某種轉接器時，報告多一段 `[types that cannot be listed]`，寫出原因（沒有廠商 DLL、平台不支援等）。

**做完一項**：在 IDE 按 [儲存...]（或 `acide_hwcheck report --out V-1.txt`），把報告貼到紀錄表的第 2 節或附檔，在「備註」寫檔名。失敗的項目一定要附。

---

## 6.7 即時轉送的流程 【未實機驗證】

以 `sample/22_ch341_mpu6050`（MPU6050 / GY-521 模組）為例：

1. 照 6.2 接好線。用「新增專案」精靈的「範例專案」選 `22 ch341 mpu6050`，複製成一個新專案並開啟（第 2 章；不要直接開 `sample` 裡的原件）。
2. 硬體設計器 →「裝置資料來源」→ 在「轉接器（本機）」選你的 CH341（第一塊插上的是 #0），「狀態」應是「已插上」→ 按「測試連線」。
3. F5 開始除錯。
   *應有的行為（未實機驗證）*：Peri 對 `DEV_MPU6050` 的每一筆交易經 CH341 送出：讀＝先寫暫存器位址再讀 N byte；寫＝暫存器位址＋1 byte。ISA Top 的 `mpu6050` 卡片變**綠色**，來源標籤 `CH341 #0`，數值是 sensor 最近一次回傳的 byte 換算的結果；NACK 統計顯示「-」，提示「這條連線無法偵測 NACK（CH341）：沒接上的 sensor 會讀到 0xFF。」
4. 錄製開著時，每次模擬停下，把 sensor 回答過的交易寫到 `<輸出資料夾>/<專案名>_<yyyymmdd_hhmmss>.rec`。
5. **倒轉或重新開始**：已發生過的交易由這次的錄製回答，**不再送給 sensor**；跑過錄製最後一筆才再讀寫 sensor。程式改了、送出的交易和錄製不同時，依 `on_mismatch` 處理。（範例 22 的 README 第 4 點說倒轉時「會先問」，那是舊版的行為；現在不再詢問。）

### 除錯中拔掉轉接器

ISA Top 上用這台轉接器的卡片立刻變**紅色**，標籤「CH341 #0（已拔除）」，輸出面板寫一行說明；下一筆交易失敗時照下面「連線失敗時」詢問。這次除錯中再插回去**不會自動接回**（輸出面板說「下次除錯才用」），停止後再 F5 即可。（未實機驗證。）

### 連線失敗時

開始模擬時找不到轉接器、或中途 USB 錯誤／逾時（I2C 的 NACK **不算**連線失敗），模擬停下並跳出「**連線失敗**」視窗：

```
連線 bench（CH341 #0）：<原因>
受影響的裝置：mpu6050 (0x68)

要讓這些裝置改用虛擬 I2C 模組繼續模擬嗎？
（已經寫到真實 sensor 的設定不會帶過去：虛擬模組從自己的初始狀態開始。）   ← 中途失敗時才有這行
```
按鈕：「改用虛擬 I2C 模組」／「停止模擬」（預設按鈕是「停止模擬」）。選前者時輸出面板記一行「[live] … 改由虛擬 I2C 模組回答（連線 bench 失敗：…）；只在這次模擬有效」，卡片變**琥珀色**，來源標籤「虛擬（CH341 #0 失敗）」。（視窗內容依程式裡的文字整理，實際排版未實機確認。）

### 卡片顏色

| 顏色 | 來源 |
|---|---|
| 綠 | live：真實 sensor |
| 琥珀 | live 失敗後改用虛擬模組 |
| 紫 | 重播錄製檔 |
| 藍 | 模擬器自己的模型（虛擬） |

---

## 6.8 錄製與重播（已用 asmsim 實際驗證）

錄製檔讓「接過一次硬體」的結果可以一再重跑：同一份程式、同一批 sensor 數值，在沒有硬體的電腦、或自動測試裡都能跑。

### 6.8.1 錄製檔格式

```
# AssemblyCore recording (docs/SIM.md 4e): the transactions the I2C devices answered, in order.
# <cycle> <device> R|W <reg>/<addrLen> <len> ack|nack [bytes ...] [src=<what answered>]
#! version = 1
#! by = asmsim
#! program = ch341_mpu6050.asm
#! device = mpu6050 addr=0x68 kind=virtual
39514 mpu6050 W 0x6B/1 1 ack 00 src=sim
65047 mpu6050 W 0x38/1 1 ack 01 src=sim
91187 mpu6050 R 0x75/1 1 ack 68 src=sim
```
- `#` 開頭是註解；`#!` 是標頭資訊。
- 每行：週期、裝置名稱、讀（R）或寫（W）、暫存器位址／位址長度、長度、ack 或 nack、資料 byte、`src=` 由誰回答（`sim` 是模擬器的模型；IDE 即時轉送時是轉接器）。
- 只錄**裝置回答過**的交易：注入的 NACK、EEPROM 取指令、沒有裝置的位址都不錄。
- 重播時，裝置用錄製檔裡**下一筆**交易回答，週期數只供參考。

### 6.8.2 自己錄一份、再重播（沒有硬體也能做）

在複製出來的範例 22 資料夾（`ac_work/22_ch341_mpu6050`，6.3 已經在這裡）執行。先用範例 22 的程式從**虛擬** MPU6050 錄：

<!-- check: run session=c6 ignore="^#" -->
```
$ asmsim board.gen.inc ch341_mpu6050.asm --env board.gen.env.cfg --scenario ch341_mpu6050.scn --record my_bench.rec
...
ok   line 19: the ready bit came before the timeout
scenario: PASS (9 checks, 0 failures)
$ cat my_bench.rec        （標頭見 6.8.1）
39514 mpu6050 W 0x6B/1 1 ack 00 src=sim
65047 mpu6050 W 0x38/1 1 ack 01 src=sim
91187 mpu6050 R 0x75/1 1 ack 68 src=sim
426739 mpu6050 R 0x3A/1 1 ack 01 src=sim
469291 mpu6050 R 0x43/1 6 ack CF 4C 0F 19 00 1F src=sim
844351 mpu6050 R 0x3A/1 1 ack 01 src=sim
886903 mpu6050 R 0x43/1 6 ack 31 01 EB 20 FF C4 src=sim
```
（Windows cmd 用 `type my_bench.rec`，見第 10 章 10.0.4。）可以看到程式的完整順序：喚醒（寫 0x6B = 0x00）、開資料就緒中斷（寫 0x38 = 0x01）、讀 WHO_AM_I（0x75 → 0x68）、輪詢 ready（0x3A）、讀陀螺儀 6 byte（0x43 起）。

再讓裝置改由這份錄製回答：
<!-- check: run session=c6 rc=0 -->
```
$ asmsim board.gen.inc ch341_mpu6050.asm --env board.gen.env.cfg --scenario ch341_mpu6050.scn --replay mpu6050=my_bench.rec
...
scenario: PASS (9 checks, 0 failures)
```
在 IDE 裡實機錄的檔案（6.7 第 4 步）用法完全相同。

### 6.8.3 範例 25：重播一份固定數值的錄製

範例 25 的 `board.achw` 寫了 `mpu6050 = replay mpu6050_bench.rec`。**注意：`mpu6050_bench.rec` 不是實機資料**，是用 `asmsim --record` 從虛擬模組錄的，兩次陀螺儀讀值再手動改成固定值（檔頭 `#! note` 有寫明），好讓情境腳本能確認數值真的來自錄製。它的完整內容（15 行）：

<!-- check: run session=c6 cd=sample/25_replay_mpu6050 file=mpu6050_bench.rec -->
```
# AssemblyCore recording (docs/SIM.md 4e): the transactions the I2C devices answered, in order.
# <cycle> <device> R|W <reg>/<addrLen> <len> ack|nack [bytes ...] [src=<what answered>]
#! version = 1
#! by = asmsim
#! note = sample data: recorded with asmsim --record from the virtual I2C module (no hardware); the two gyro reads were then set by hand to fixed values
#! note = gyro 1: X 525 (4.0 dps) Y -130 (-0.99 dps) Z 65 (0.50 dps); gyro 2: X 570 (4.35 dps) Y -176 (-1.34 dps) Z -32 (-0.24 dps)
#! program = replay_mpu6050.asm
#! device = mpu6050 addr=0x68 kind=virtual
39514 mpu6050 W 0x6B/1 1 ack 00 src=sim
65047 mpu6050 W 0x38/1 1 ack 01 src=sim
91187 mpu6050 R 0x75/1 1 ack 68 src=sim
426739 mpu6050 R 0x3A/1 1 ack 01 src=sim
469291 mpu6050 R 0x43/1 6 ack 02 0D FF 7E 00 41 src=sim
844351 mpu6050 R 0x3A/1 1 ack 01 src=sim
886903 mpu6050 R 0x43/1 6 ack 02 3A FF 50 FF E0 src=sim
```

換到複製出來的範例 25 資料夾執行：
<!-- check: run session=c6 rc=0 -->
```
$ cd ../25_replay_mpu6050
$ asmhw check board.achw
board.achw: ok
$ asmsim board.gen.inc replay_mpu6050.asm --env board.gen.env.cfg --scenario replay_mpu6050.scn --replay mpu6050=mpu6050_bench.rec
...
ok   line 20: no result was dropped
ok   line 21: the ready bit came before the timeout
scenario: PASS (12 checks, 0 failures)
```
不加 `--replay`（裝置改由虛擬模組回答），檢查固定數值的 5 項就失敗（結束碼 1）：
<!-- check: run session=c6 cmd="asmsim board.gen.inc replay_mpu6050.asm --env board.gen.env.cfg --scenario replay_mpu6050.scn" excerpt rc=1 -->
```
FAIL line 9: gyro X = 525 counts (4.0 dps), as recorded   [slot[0] == 0x02 && slot[1] == 0x0D is false]
FAIL line 10: gyro Y = -130 counts (-0.99 dps)   [slot[2] == 0xFF && slot[3] == 0x7E is false]
FAIL line 11: gyro Z = 65 counts (0.50 dps)   [slot[4] == 0x00 && slot[5] == 0x41 is false]
FAIL line 15: the second recorded sample (X 570, Y -176, Z -32)   [...]
FAIL line 18: Main wrote gyro X little-endian to GYRO_X_RAW   [csr[0x120] == 0x3A && csr[0x121] == 0x02 is false]
scenario: FAIL (12 checks, 5 failures)
```
（`asmsim` 不讀 `.achw` 的 `[datasource]`，所以命令列要自己加 `--replay`；`check_samples.py` 與 IDE 會讀那一行。）

### 6.8.4 對不上時（mismatch）

下面兩個實驗都在 `ac_work/25_replay_mpu6050` 裡做，各要先準備一個檔案。做好的檔案也放在手冊的 `guide/example_ch6/`（`short.rec`、`replay_len4.asm`，另有 6.8.2 的 `my_bench.rec`），可以拿來對照。

**錄製不夠長**：做一份少了最後一筆（第二次讀陀螺儀）的錄製 `short.rec`：

1. 複製錄製檔：`cp mpu6050_bench.rec short.rec`（Windows cmd：`copy mpu6050_bench.rec short.rec`）。
2. 用文字編輯器開 `short.rec`，刪掉最後一行（第 15 行 `886903 mpu6050 R 0x43/1 6 ack 02 3A FF 50 FF E0 src=sim`），存檔。現在它有 14 行、6 筆交易。

然後重播它：
<!-- check: edit file=short.rec from=mpu6050_bench.rec delete=15 -->
<!-- check: run session=c6 rc=3 -->
```
$ asmsim board.gen.inc replay_mpu6050.asm --env board.gen.env.cfg --scenario replay_mpu6050.scn --replay mpu6050=short.rec
...
     stop: replay_mismatch at cycle 886903 (mpu6050: the recording has no more transactions (6 used); the program sent R 0x43/1 len 6)
...
scenario: FAIL (12 checks, 3 failures)
replay mismatch: mpu6050: the recording has no more transactions (6 used); the program sent R 0x43/1 len 6
```
結束碼 **3**（`--replay-mismatch stop`，預設）。
情境腳本那一行的停止原因是 `replay_mismatch`，也可以在情境腳本裡用 `expect_stop replay_mismatch` 檢查（停止原因的名稱見 `docs/SIM.md`）。

改成「對不上就改用模型繼續」：
<!-- check: run session=c6 rc=1 -->
```
$ asmsim ... --replay mpu6050=short.rec --replay-mismatch virtual
replay: mpu6050: the recording has no more transactions (6 used); the program sent R 0x43/1 len 6; the device's own model answers from now on
...
scenario: FAIL (12 checks, 2 failures)
```
（`...` 代表和上一個指令相同的前半段。）模擬繼續跑完，只有檢查「第二次固定數值」的兩項失敗（結束碼 1，因為情境腳本失敗，不是 mismatch）。

**程式改了**：做一份把讀陀螺儀的長度從 6 改成 4 的程式 `replay_len4.asm`：

1. 複製程式：`cp replay_mpu6050.asm replay_len4.asm`（Windows cmd：`copy replay_mpu6050.asm replay_len4.asm`）。
2. 用文字編輯器開 `replay_len4.asm`，把第 76 行
   `    EXEC_XFER READ dev=DEV_MPU6050, len=6, ptr=0, ext=[MPU6050_GYRO_X]`
   改成
   `    EXEC_XFER READ dev=DEV_MPU6050, len=4, ptr=0, ext=[MPU6050_GYRO_X]`
   （只把 `len=6` 改成 `len=4`），存檔。

然後用**完整的**錄製檔重播：
<!-- check: edit file=replay_len4.asm from=replay_mpu6050.asm replace="len=6, ptr=0, ext=" with="len=4, ptr=0, ext=" -->
<!-- check: run session=c6 rc=3 -->
```
$ asmsim board.gen.inc replay_len4.asm --env board.gen.env.cfg --replay mpu6050=mpu6050_bench.rec --cycles 2000000
replay_len4.asm:77: warning W508: EXEC_PUB publishes PERI_RX_BUF[0..5], but 2 of its bytes are not read in by an EXEC_XFER on every path
stopped: replay mismatch at cycle 468076 - mpu6050: transaction 5 of the recording is R 0x43/1 len 6 (cycle 469291); the program sent R 0x43/1 len 4
replay mismatch: mpu6050: transaction 5 of the recording is R 0x43/1 len 6 (cycle 469291); the program sent R 0x43/1 len 4
```
結束碼 3。組譯器先用 W508 提醒「發佈的 6 byte 只有 4 byte 是讀進來的」；重播時的訊息直接指出錄製裡第幾筆、程式送了什麼不同的交易。

---

## 6.9 疑難排解

| 症狀 | 可能原因 |
|---|---|
| 開始除錯就跳「連線失敗」 | CH341 沒插、index 不對、`CH341DLLA64.DLL` 找不到（C-3）、在 Linux 上執行 |
| 數值全是 0xFF（陀螺儀顯示 −1 之類的固定值） | sensor 沒接上或位址錯；CH341 不回報 NACK，所以不會有錯誤（C-4） |
| 陀螺儀讀到 0 | MPU6050 上電是睡眠（PWR_MGMT_1 0x6B = 0x40），程式要先寫 0x00 喚醒（sample 22 的做法） |
| 掃描找不到某顆 sensor | 該 sensor 的 0x00／0x01 剛好都讀 0xFF；直接在「裝置與資料來源」表手動選 live 與位址 |
| 重播時 `replay mismatch` | 程式改了交易順序／長度，或錄製不夠長；重新錄，或用 `on_mismatch=virtual` |
| 偶爾讀錯 | sensor 用 clock stretching（R-14），或電壓準位不對（R-15） |

![硬體設計器的「裝置資料來源」頁](guide/figures/ch6_datasource_page.png)

（即時轉送中，ISA Top 上的裝置卡片會變成綠色並標示「CH341 #0」；這個畫面需要接上 CH341 實機才能截圖，本手冊未附圖，【未實機驗證】。）

# 第 7 章 模擬器分頁與 ISA Top

這一章介紹 IDE 的「模擬器」分頁：上半是 **ISA Top 架構圖**（把 Main、Peri 兩個 sequencer 與它們共用的硬體畫成方塊，執行時每個方塊即時顯示模擬器的數值），下半是 **執行狀態時間軸**。你會學到：

- 每個方塊代表什麼、方塊裡每一列顯示什麼、點它會開什麼；
- 怎麼在方塊上設定硬體參數，改完之後模擬結果**哪裡變、變多少**；
- `.simparams` 參數檔與 **全部 71 個參數**（名稱、意義、單位、初始值、範圍、屬於哪個方塊、還能在哪裡設定）；
- 時間軸、執行時序怎麼算、倒轉、軌跡環形緩衝與連線、裝置卡片；
- 用命令列 `asmsim` 證明「改一個參數，週期數真的跟著變」。

> 介面文字以繁體中文介面為準，括號內是英文介面的原文。切換語言：設定（Settings）→ 一般（General）→ 語言（Language），或 檢視（View）→ 語言（Language）。
> 本章的「預期結果」都假設：**剛啟動 IDE、還沒有改過任何模擬器參數**，「預設取指方式」是出廠值（每道指令都從 I2C EEPROM 讀出），而且沒有開啟其他專案。原因見 7.4.5 最後的「注意」。

---

## 7.1 先弄懂三件事

### 7.1.1 模擬器跑的是「硬體行為模型」

模擬器同時執行兩個 sequencer：**Main**（MOV、ALU、EXEC_CSR、BR）與 **Peri**（EXEC_XFER、EXEC_PUB、EXEC_CSR、BR），兩者共用一個週期計數器（單位是 **ISA 週期**，預設 27 MHz）。同一個週期兩邊都能動時，計時事件最先，其次 Main，再來 Peri（參數 `sim.tie_order` 可對調）。

### 7.1.2 預設每道指令都要先從 I2C EEPROM 讀出來

預設（`fetch.source = eeprom`、`fetch.read_mode = sequential`）兩個 Decoder 執行每道指令前，都先經 400 kHz 的 I2C 匯流排從 EEPROM 讀出它的程式碼位元組、描述子、常數，**一道指令要花幾千個週期**。所以範例 01 只有 52 道指令，卻在第 389,165 週期才停機；把取指改成不花時間（`fetch.read_mode = instant`）就變成第 122 週期（7.15 節實際跑給你看）。

### 7.1.3 所有「影響時間」的數字都是參數

指令延遲、時脈、計時器、I2C、仲裁器、取指方式……共 **71 個參數**，全部有初始值（規劃值）。沒設定就用初始值；上 FPGA 量到實際值後再改。參數可以在 ISA Top 方塊上改、在「所有參數」視窗改、在「快速參數」改、寫在 `.simparams` 檔，或在命令列用 `asmsim --param`。

---

## 7.2 打開模擬器分頁

有四種開法，結果都一樣（同一個視窗只會有一個「模擬器」分頁）：

| 方法 | 操作 |
|---|---|
| 選單 | 除錯（Debug）→ 模擬器（Simulator） |
| 快捷鍵 | `Ctrl+Shift+M` |
| 狀態列 | 按一下狀態列上的「參數：…（Parameters: …）」按鈕 |
| 專案樹 | 雙擊專案裡的 `.simparams` 檔 |

**實際操作（範例 01）**

1. 先把範例 01 複製出來再開：檔案（File）→ 新增專案…，在精靈第 1 頁的「範例專案」選 `01 hello csr`，建立到你自己的資料夾（第 2 章 2.2）。不要直接開 `sample` 裡的原件：Rocky 的 RPM 上那裡是唯讀的（建置寫不進 `out/`），Windows 上會改到原件（10.0.2）。
   - 看到：精靈建立的專案開啟並自動建置。這個範例建置結果是 0 個錯誤、0 個警告（命令列驗證見第 10 章的 `asmc` 範例）。
   - 狀態列的參數按鈕顯示「**參數：初始值**（Parameters: initial values）」：這個專案沒有 `.simparams`，也還沒改過任何參數。
2. 按 `Ctrl+Shift+M`。
   - 看到：多出一個分頁，標題「**模擬器**（Simulator）」。
   - 分頁上半：標題列左邊是粗體的「**ISA Top 架構圖**（ISA Top）」，旁邊一行琥珀色提示「開始除錯 (F5) 才能即時看到這張圖：下面的數值是模擬器目前持有的內容。」，下面是架構圖，每個方塊的數值列都是「-」（還沒有在除錯）。
   - 分頁下半（時間軸）：摘要第一行「**Main：11 條指令，Peri：0 條指令；停在週期 100000**」，第二行「**與基準相同：沒有任何一個週期不同。**」
   - 為什麼是 11 條、100000？時間軸在你沒有除錯時，會用目前的參數**另外跑一次**模擬器，最多跑「週期上限」欄的 100000 週期。範例 01 每道指令要先讀 EEPROM（數千週期），所以 10 萬週期內 Main 只跑了 11 條。「基準」是用**初始值**跑的同一次，目前沒有改任何參數，所以兩次完全相同。

![模擬器分頁：範例 01，尚未除錯](guide/figures/sim_tab_overview.png)

---

## 7.3 分頁的版面

整頁是上下兩塊（中間的分隔線可以拖曳調整高度）：

### 7.3.1 上半：ISA Top 標題列

由左到右：

| 元件 | 英文原文 | 作用 |
|---|---|---|
| ISA Top 架構圖 | ISA Top | 標題 |
| 琥珀色提示 | Start debugging (F5)… | 還沒除錯時提醒你數值是「-」 |
| 編輯版面（可按下／彈起） | Edit layout | 進入版面編輯模式，見 7.8 |
| 版面 ▾ | Layout | 版面選單：復原上一個變更、全部重新繞線、重設版面、匯出版面檔…、匯入版面檔…、改用內建版面 |
| 時間軸（可按下／彈起） | Time line | 顯示或隱藏下半整塊；設定會記住（設定鍵 `simulator.timeline`，預設顯示） |
| 所有參數… | All parameters... | 開「模擬器參數」視窗，見 7.5 |
| 符合寬度 | Fit width | 圖的整個寬度放進視窗，字比較大，其餘用捲動 |
| 整張 | Fit | 整張圖放進視窗（在圖的空白處雙擊也一樣；`Ctrl+滾輪` 縮放） |
| 100% | 100% | 原始大小 |

**實際操作：收起時間軸**

1. 按標題列的「時間軸」。
   - 看到：下半整塊（執行控制、摘要、時間軸、表格）消失，架構圖佔滿整頁。
2. 再按一次「時間軸」。
   - 看到：下半回來。

### 7.3.2 下半：執行狀態（時間軸）

見 7.10。

---

## 7.4 ISA Top 架構圖：每個方塊

### 7.4.1 怎麼看一個方塊

- **標題列**：方塊名稱。標題右邊有 **⚙** 的方塊「有自己的參數」，按右鍵可以設定；⚙ 平常是半透明白色，**這個方塊的任何一個參數和初始值不同時，⚙ 變成琥珀色**。
- **數值列**：每一列左邊是名稱、右邊是模擬器目前的值。還沒除錯時是「-」。旗標顯示「● on」或「○ off」；位元組區域顯示十六進位位元組，例如 `05 00`；PC 顯示 `0x0012` 這種四位數十六進位。
- **除錯時**：某一列的值改變，那一列會**淡黃色閃一下**；執行一條指令時，它經過的**連線亮起**（Main 琥珀色、Peri 青色，帶流動虛線，約 0.7 秒淡出），對應的 Decoder 方塊外框閃一圈。「單步焦點」所在的 Decoder 標題列右邊有 **STEP ▶** 標籤。
- **滑鼠停在方塊上**：顯示說明；有參數的方塊多一行「按右鍵：設定參數…（共 N 個參數）」。
- **滑鼠停在連線上**：顯示連線名稱（例如 `EXEC_CSR`、`READ`）。
- **左鍵點方塊**：有對應位置的方塊會跳過去（下表「點一下」欄）；Decoder 方塊在除錯中會跳到它正在執行的那一行，沒在除錯時狀態列顯示「請先開始除錯，才看得到 Main decoder 在哪一行」。

### 7.4.2 方塊一覽（內建版面）

內建版面共 19 個方塊，分 Main、Peri、共用三組。

**Main**

| 方塊（標題） | 代表什麼 | 數值列 | 點一下 | ⚙ 參數數 |
|---|---|---|---|---|
| ISA Main Code | Main 程式：組合語言、描述子表、常數池 | PC；image（固定文字「tables + pool」） | 跳到 Main 正在執行的那一行 | — |
| Main-instruction Decoder | 執行 MOV、ALU、EXEC_CSR、BR | PC；next（下一條指令）；executed（已執行指令數）；fault（錯誤碼，沒有時 `none`）；does（固定文字） | 跳到 Main 正在執行的那一行 | 8 |
| ALU | iopa／iopb／oalu 與 ALU 狀態 | OPA、OPB、OUT（各 2 位元組）；cmp_true、zero、negative | 開「狀態」面板 | — |
| MAIN_SCRATCHPAD | Main 的暫存區（32 位元組） | [0..7]、[8..15]、[16..23]、[24..31] | 開「記憶體」面板 | — |
| Main Status Flag | BR 能測的條件 | PERI_RESULT_VALID、VBLANK_OPEN、MAIN_TIMER_DONE、FRAME_END_EVT、PGL_PENDING、ALU_CMP_TRUE | 開「訊號」面板 | 4 |
| MAIN_CSR_DATA_BUF | EXEC_CSR READ 讀回的位元組 | [0..3]、[4..7] | 開「記憶體」面板 | — |
| Frame Timing WCET | 影像時序：消隱視窗與 WCET 暫存器；和 Main Timer 一起放行 Main | VBLANK_OPEN；vblank left（視窗剩餘週期）；wcet_pgl；wcet_ae | 開「訊號」面板 | 9 |
| Main Timer | 由 EXEC_CSR 啟動；BR 輪詢它的 done | period；done；restarts（重新啟動次數） | 開「訊號」面板 | 7 |

**Peri**

| 方塊（標題） | 代表什麼 | 數值列 | 點一下 | ⚙ 參數數 |
|---|---|---|---|---|
| ISA Peri Code | Peri 程式 | PC；image（固定文字「descriptors」） | 跳到 Peri 正在執行的那一行 | — |
| Peri-instruction Decoder | 執行 EXEC_XFER、EXEC_PUB、EXEC_CSR、BR | PC；next；executed；done；error；fault | 跳到 Peri 正在執行的那一行 | 8 |
| Polling / Status Flag | I2C 裝置狀態輪詢與 Peri Timer | poll.ready、poll.arm、poll.timeout；poll_mask | 開「訊號」面板 | 4 |
| PERI_RX_BUF | EXEC_XFER READ 收到的位元組 | [0..7]、[8..15] | 開「記憶體」面板 | — |
| result_slot  (to Main) | EXEC_PUB 把 rx_buf 複製到這裡，Main 用 MOV 取走 | valid、busy、overrun；service_id；data[0..5] | 開「記憶體」面板 | 2 |
| Peri Timer | 由 EXEC_CSR 啟動；Peri 的 BR 輪詢 TIMER_DONE | period；done；restarts | 開「訊號」面板 | 7 |

**共用**

| 方塊（標題） | 代表什麼 | 數值列 | 點一下 | ⚙ 參數數 |
|---|---|---|---|---|
| Main/Peri CSR Arbiter | 兩個 Decoder 經它存取 CSR；先到先得，同時到 Main 先 | busy；Main waited、Peri waited（累計等待週期） | （無） | 2 |
| CSR | 程式命名的 CSR | 前 5 個 CSR，格式「名稱=0xNN」 | 開「CSR」面板 | 1 |
| Data Xfer | EXEC_XFER、EXEC_PUB 與 Main 讀結果槽共用的資料通道 | busy | （無） | 2 |
| i2ch | CSR → i2ch → i2cm_top | （無數值列） | （無） | 1 |
| i2cm_top | I2C 主控端 | （無數值列） | （無） | 4 |
| I2C device / EEPROM | 環境檔的 I2C 裝置，以及兩個 Decoder 取指令的 EEPROM | bus（固定文字「I2C」）；cycle（目前週期） | （無） | 4 |

### 7.4.3 連線與「一條指令點亮哪些線」

| 指令 | 點亮的連線（依序） | 一起閃的方塊 |
|---|---|---|
| Main `MOV` | descriptor → MOV（Decoder→Scratchpad）→ Scratchpad→ALU | （MOV 文字裡寫到的區域） |
| Main `MOV MAIN_CSR_DATA_BUF…` | descriptor → MOV → buffer→Scratchpad 的 MOV 線 → Scratchpad→ALU | |
| Main `ALU` | descriptor → Decoder→ALU → status（ALU→Status Flag） | ALU、Main Status Flag |
| Main `EXEC_CSR` | descriptor → EXEC_CSR → Arbiter→CSR | CSR Arbiter、CSR |
| Main `EXEC_CSR READ…` | 同上，再加 READ（Arbiter→MAIN_CSR_DATA_BUF） | CSR Arbiter、CSR、MAIN_CSR_DATA_BUF |
| Main `BR` | descriptor → BR（Status Flag→Decoder） | Main Status Flag |
| Main `JMP`／`CALL`／`RET`／`CASCADE` | descriptor | （CASCADE：Main Status Flag） |
| Peri `EXEC_XFER` | descriptor → Peri 匯流排 → EXEC_XFER → Data Xfer→i2ch → i2ch→i2cm_top → I2C → READ（到 PERI_RX_BUF） | Data Xfer、i2ch、i2cm_top、I2C device、PERI_RX_BUF |
| Peri `EXEC_PUB` | descriptor → READ → EXEC_PUB（rx→slot）→ to Main | PERI_RX_BUF、result_slot |
| Peri `EXEC_CSR` | descriptor → Peri 匯流排 → EXEC_CSR → Arbiter→CSR | CSR Arbiter、CSR |
| Peri `BR` | descriptor → BR（Polling→Decoder） | Polling / Status Flag |

### 7.4.4 裝置卡片

環境檔裡每個 `kind = virtual` 的 I2C 裝置（以及即時轉送、重播的裝置）在圖的下方有一張**卡片**，一條線從 i2cm_top 接到卡片區。沒有這種裝置的專案（例如範例 01、14）**不畫卡片**。詳見 7.14。

### 7.4.5 在方塊上設定參數（一步一步）

**範例 01：改「I2C device / EEPROM」的取指方式**（前提：7.2 的步驟 1、2 已做，參數仍是初始值）

1. 在架構圖**右下角**標題為「**I2C device / EEPROM**」的方塊上按**右鍵**。
   - 看到：選單有「**設定參數…**（Set parameters...）」（可按）、分隔線、「**整體參數（時脈、速度、排程）…**」、「**所有參數…**」。這個方塊沒有對應的面板，所以沒有「開啟它的面板」。

   ![在 I2C device / EEPROM 方塊上按右鍵的選單](guide/figures/isatop_context_menu.png)

2. 按「設定參數…」。
   - 看到：滑鼠旁跳出一個小視窗，標題「**I2C device / EEPROM：參數**」，列出 4 列，每列依序是：參數名稱、編輯器、單位、「初始值 …」、↺：

     | 參數 | 編輯器目前值 | 灰字 |
     |---|---|---|
     | `fetch.source` | 下拉 `eeprom` | 初始值 eeprom |
     | `fetch.read_mode` | 下拉 `sequential` | 初始值 sequential |
     | `fetch.transaction_overhead` | 數字 `2`，單位「ISA 週期」 | 初始值 2 |
     | `boot.load` | 下拉 `i2c` | 初始值 i2c |

   - 下方說明欄：小視窗打開時游標在第一列的編輯器上，所以說明欄一開始就是第一個參數（`fetch.source`）的說明：粗體參數名、範圍（`eeprom | sram | frontend`）與中文用途（「兩個解碼器從哪裡取指：…」）。在 FPGA 上有量法的參數，說明最後還有一段「在 FPGA 上：」。滑鼠移到（或游標移到）另一列時，說明欄換成那個參數。（沒有任何一列有焦點時，說明欄是「把滑鼠移到參數上，可以看到它的作用與在 FPGA 上的量法。」）
   - 最下面兩顆按鈕：「所有參數…」「關閉」。

   ![I2C device / EEPROM 的參數小視窗](guide/figures/isatop_dev_params_dialog.png)

3. 把 `fetch.read_mode` 的下拉改成 **`instant`**。
   - 看到（約 0.25 秒內，時間軸自動重跑一次）：
     - 時間軸摘要第一行：「**Main：52 條指令，Peri：0 條指令；停在週期 122**」
     - 第二行：「**與基準相比：結束時間移動 -99878 週期  ·  Main: 最多位移 94217 週期，最後 -94217，從第 1 條指令開始，兩次的程式在第 12 條指令分岔（只比到那裡）**」
     - 下方表格列出 11 列（被移動的指令），第一列：定序器 `Main`、# `1`、指令 `EXEC_CSR WRITE8 AE_CTRL, 0x01`、基準週期 `7294`、週期 `0`、位移 `-7294`（藍字，負數＝變早）。
     - 「I2C device / EEPROM」方塊的 ⚙ 變成**琥珀色**。
     - 狀態列參數按鈕變成「**參數：1 項已更改 \***」（`*` 表示這些值沒有存到檔案）。
   - 為什麼：取指令不再花匯流排時間，整個程式在 122 週期就跑完（52 條指令、停機）；基準（初始值）在 10 萬週期上限內只跑了 11 條。兩次的前 11 條是同一串指令，所以「從第 1 條開始位移」；第 12 條以後基準沒有資料，所以說「在第 12 條指令分岔」。這和命令列 `asmsim --param fetch.read_mode=instant` 的結果（停在第 122 週期）一致，見 7.15。

   ![fetch.read_mode 改成 instant 之後的時間軸](guide/figures/execution_after_instant.png)

4. 按同一列右邊的 **↺**。
   - 看到：下拉回到 `sequential`，⚙ 回到半透明白色，時間軸摘要回到「Main：11 條指令，Peri：0 條指令；停在週期 100000」與「與基準相同：沒有任何一個週期不同。」狀態列變成「**參數：初始值 \***」（值已回到初始值，但仍標示和檔案不同；這個專案沒有參數檔）。
5. 按「關閉」。

**範例 01：改 i2cm_top 的 I2C 時脈**（接續上面，參數已回到初始值）

1. 在「**i2cm_top**」方塊（Data Xfer 下方）按右鍵 →「設定參數…」。
   - 看到：標題「**i2cm_top：參數**」，4 列：`clock.i2c_hz`（400000，Hz）、`i2c.ack_delay`（0，ISA 週期／位元組）、`i2c.stretch`（0，ISA 週期／位元組）、`i2c.turnaround`（0，ISA 週期）。
2. 在 `clock.i2c_hz` 的數字框全選、輸入 `1000000`、按 `Enter`。（數字框要按 Enter 或離開欄位才生效，打字途中不會套用。）
   - 看到：時間軸摘要變成「**Main：32 條指令，Peri：0 條指令；停在週期 100000**」與「**與基準相比：結束時間移動 0 週期  ·  Main: 最多位移 56502 週期，最後 -56502，從第 1 條指令開始，兩次的程式在第 12 條指令分岔（只比到那裡）  ·  事件與匯流排傳輸最多移動 56502 週期**」。表格第一列：`Main`、`1`、`EXEC_CSR WRITE8 AE_CTRL, 0x01`、`7294`、`2920`、`-4374`。i2cm_top 的 ⚙ 變琥珀色。
   - 為什麼：I2C 快 2.5 倍，讀一條指令從 7,294 週期降到 2,920 週期（這正是 `asmc` 的 WCET 輸出「7294 → 2920 fetching」那兩個數字，見 7.15），所以同樣 10 萬週期內 Main 跑了 32 條。
3. 按 ↺ 還原，再按「關閉」。

**範例 14：改 Peri Timer 的計時器時脈**（另一個專案；前提：重新啟動 IDE，見下面的「注意」）

1. 同樣用新增專案精靈的「範例專案」把 `14 main peri sim` 複製成一個新專案並開啟，再按 `Ctrl+Shift+M`。
   - 看到：狀態列「**參數：2 項已更改 · main_peri.simparams**」（專案的參數檔設了 `frame.wcet_pgl = 120` 與 `i2ch.overhead = 4`）。
   - 時間軸摘要：「**Main：7 條指令，Peri：6 條指令；停在週期 100000**」與「**與基準相比：結束時間移動 0 週期  ·  Main: 沒有位移  ·  Peri: 沒有位移  ·  事件與匯流排傳輸最多移動 4 週期**」（「Main:」「Peri:」後面是半形冒號，畫面上就是這樣）——4 週期就是 `i2ch.overhead = 4`（每筆 EXEC_XFER 晚 4 週期開始）。
   - 「Frame Timing WCET」與「i2ch」兩個方塊的 ⚙ 已經是琥珀色。
2. 在左下方「**Peri Timer**」方塊按右鍵 →「設定參數…」。
   - 看到：標題「**Peri Timer：參數**」，7 列：`clock.timer_hz`（13500000）、`timer.prescaler`（free_running）、`timer.count`（n）、`timer.phase`（0）、`timer.peri.clock_div`（0）、`timer.peri.start_latency`（0）、`timer.peri.done_latency`（0）。
3. `clock.timer_hz` 全選、輸入 `6750000`、`Enter`。
   - 看到：摘要第二行變成「…**事件與匯流排傳輸最多移動 1200 週期**」；「Peri Timer」**和「Main Timer」**的 ⚙ 都變琥珀色（兩個計時器共用 `clock.timer_hz`）；狀態列「**參數：3 項已更改 · main_peri.simparams \***」（`*`＝參數檔的內容已在 IDE 裡改了、尚未存檔）。
   - 為什麼：Peri 程式把計時器設成 600 tick。原本 13.5 MHz＝每 tick 2 個 ISA 週期，改成 6.75 MHz＝每 tick 4 週期，600 tick 多等 600 × 2 = 1200 週期，所以計時器到期與之後的匯流排傳輸往後移 1200 週期。命令列驗證（取指不花時間時，Peri 發佈從第 6,686 週期變成第 7,884 週期）見 7.15。
4. 按 ↺ 還原（狀態列回到「參數：2 項已更改 · main_peri.simparams \*」），再按「關閉」。**不要存檔**，讓參數檔保持原樣（7.5 還要用）。

> **注意**：專案沒有 `.simparams` 時，參數值會**保留上一個專案的設定**（只有換到另一個**有**參數檔的專案時，才會重新讀參數）。所以要得到上面寫的數字，請從剛啟動的 IDE 開始，或先在「所有參數」視窗按「全部還原」。

### 7.4.6 整體參數（不屬於任何方塊）

在架構圖的**空白處**（不是方塊、不是卡片）按右鍵：選單只有「整體參數（時脈、速度、排程）…」與「所有參數…」。按前者，跳出標題「**整體參數**」的小視窗，4 列：`clock.cpu_hz`（27000000，Hz）、`sim.speed`（1000，ISA 週期／秒）、`sim.tie_order`（main_first）、`sim.fault_stops`（domain）。用法和方塊的小視窗相同。

### 7.4.7 積木上的參數（指令參數）

積木編輯器裡，在積木上按右鍵 →「設定參數…」，跳出「**（積木名稱）：指令參數**」小視窗，分兩段：「**指令週期（MOV）**」列出這道指令自己的週期參數，「**相關參數（周邊硬體、解碼器）**」列出會影響它的其他參數。哪道指令對應哪些參數，見 7.7 表格最右欄。積木的操作見第 4 章。

---

## 7.5 「所有參數」視窗（模擬器參數）

開法：ISA Top 標題列「所有參數…」、方塊小視窗的「所有參數…」、架構圖右鍵「所有參數…」，或在模擬器分頁按 `Ctrl+F`（直接把游標放在搜尋框）。視窗標題「**模擬器參數**（Simulator parameters）」。

| 區域 | 內容 |
|---|---|
| 上方按鈕 | 載入...（Load...）、儲存（Save）、另存為...（Save As...）、全部還原（Reset all）、用這些參數重新開始（Restart with these parameters，只在除錯中有作用：停止並以目前參數從週期 0 重新開始） |
| 檔案列 | 參數檔名稱；沒有檔案時顯示「（沒有檔案：這些值不會被儲存）」；有未存的修改時後面加「● 已更改」 |
| 搜尋框 | 提示文字「搜尋參數 (Ctrl+F)  —  按 Enter 直接編輯第一個符合的」；名稱、群組、單位、說明都比對，多個字要全部符合；中英文都可 |
| 只看有改的 | 勾選後只列出「有設定且（值和初始值不同，或狀態不是 planning，或有備註）」的參數 |
| 表格 | 依群組分組；欄位：參數、值、單位、初始值、狀態、備註。雙擊「值」直接改（數字、true/false、選項）；和初始值不同的值以**粗體橘色**顯示；「狀態」可選 planning／measured／confirmed（measured 綠字、confirmed 藍字）；「備註」沒寫時以淡色顯示參數用途；釘選到快速參數的參數名稱前有 ★ |
| 右鍵選單 | 還原為初始值、釘選到快速參數／從快速參數取消釘選 |
| 下方說明 | 選到的參數：名稱、範圍、單位、用途、在 FPGA 上怎麼量 |

**實際操作（範例 14，接續 7.4.5 第 4 步之後）**

1. 按 ISA Top 標題列「所有參數…」。
   - 看到：「模擬器參數」視窗；檔案列「main_peri.simparams  ● 已更改」（剛才改過又還原，緩衝區仍標為已更改）。
2. 勾「只看有改的」。
   - 看到：只剩兩個群組：「影像時序」下的 `frame.wcet_pgl`（值 `120`，粗體橘色）、「I2C 路徑」下的 `★ i2ch.overhead`（值 `4`，粗體橘色；★ 表示它在預設的快速參數裡）。備註欄是參數檔裡寫的備註（例如「暫定值，待量測」）。
3. 取消勾選，關閉視窗。

![模擬器參數視窗（只看有改的）](guide/figures/all_params_changed_only.png)


---

## 7.6 快速參數與速度

### 7.6.1 快速參數（`Ctrl+Shift+P`）

除錯（Debug）→ 快速參數...（Quick Parameters...），任何分頁都能開。上面是搜尋框（「搜尋參數（名稱、群組、功能說明）」），下面「**已釘選**」列出常用參數，預設 11 個：`sim.speed`、`main.fetch_cycles`、`peri.fetch_cycles`、`csr.access_main`、`csr.access_peri`、`latency.alu`、`clock.timer_hz`、`timer.prescaler`、`i2c.stretch`、`i2ch.overhead`、`reset.boot_cycles`。搜尋時顯示「符合的參數」前 14 個。每列右邊：★ 釘選／取消、↺ 回到初始值、→ 在「所有參數」視窗中顯示。

### 7.6.2 模擬速度

`sim.speed` 只決定**畫面上**模擬器跑多快（每秒幾個 ISA 週期），**不改變程式的行為與時間**。除錯工具列有「速度：」下拉（選項：全速、每秒 100000 週期、每秒 10000 週期、每秒 1000 週期、每秒 100 週期、每秒 10 週期、每秒 1 週期，也可直接輸入數字，`0` 或 `full`＝全速）；除錯選單「加快」（`Ctrl+Alt+↑`）、「減慢」（`Ctrl+Alt+↓`）。選了之後狀態列顯示「模擬器速度：全速」或「模擬器速度：每秒 N 週期」。預設 1000：範例 01 要約 6.5 分鐘才跑完 389,165 週期，所以下面的除錯步驟都先設成全速。

### 7.6.3 預設取指方式

除錯 → 預設取指方式（Default Fetch Model）兩個選項：「每道指令都從 I2C EEPROM 讀出（依硬體的口述說明）」＝`eeprom`（出廠值）、「開機時把程式載入 SRAM（依規格 v31）」＝`frontend`。這是 IDE 的使用者設定，不寫進專案；專案的 `.simparams` 自己設了 `fetch.source` 時以專案為準，選單最下面一行顯示「目前使用：…」或「這個專案自己設定了 fetch.source：…」。

---

## 7.7 `.simparams` 檔與全部參數

### 7.7.1 檔案格式

`.simparams` 是文字檔，只列出**和初始值不同**的參數：

```ini
; 模擬器的硬體參數：只列出與初始值（規劃值）不同的項目。
; 每個參數上方的註解說明它的用途；註解在每次存檔時重新寫入。
; 在 FPGA 上量測之後：KEY.status = measured（或 confirmed）　KEY.note = 量測方式
[params]
; Frame Timing 的 WCET：PGL 提交最壞要花的時間（消隱視窗剩餘時間不少於它，PGL_COMMIT_ELIGIBLE 才成立）
; (單位： ISA cycles; 初始值： 0; 範圍： 0 .. 2147483647)
frame.wcet_pgl = 120
frame.wcet_pgl.note = 暫定值：400 kHz 下真正的上界是 17,634 個週期（比 14,362 個週期的視窗還長），見 README
; 從 EXEC_XFER 到 I2C 主控端開始動作的額外週期（i2ch 方塊）
; (單位： ISA cycles; 初始值： 0; 範圍： 0 .. 1000000)
i2ch.overhead = 4
i2ch.overhead.note = 暫定值，待量測
```
（這是 `sample/14_main_peri_sim/main_peri.simparams` 的原文。）

- `KEY = 值`：數字可寫十進位、`0x..`、負數；開關寫 true／false（也接受 on／off、yes／no、1／0）；選項寫名稱。
- `KEY.status = planning | measured | confirmed`：值的來源（規劃值／FPGA 實測／已對照 RTL）。
- `KEY.note = 文字`：備註。
- `;` 與 `#` 開頭是註解，讀檔時略過。**IDE 每次存檔都依當時的介面語言重寫所有註解**，你手寫的註解不會保留；要留的說明請寫在 `KEY.note`。
- 專案檔 `.acproj` 用 `simparams = 檔名` 指定；「所有參數」視窗的「另存為...」存在專案資料夾內時會自動寫進這一行。

### 7.7.2 優先順序

後者蓋前者：**初始值 → 環境檔的 `[latency]`、`[timing]`、`[bus i2c]`、`[sim]` 區段 → 環境檔的 `[params]` 區段 → IDE 的參數（`.simparams`）／命令列 `--params`、`--param`**。命令列 `--param` 又比 `--params` 優先。

另外：週期模型的參數（`latency.*`、`clock.cpu_hz`、`clock.i2c_hz`）與取指參數也會交給組譯器算 WCET；但**環境檔**裡的 `[latency]`、`[bus i2c]`、`[params]` 不會進到建置（只影響模擬器）。

### 7.7.3 全部 71 個參數

說明：「意義」是 IDE 中文介面顯示的用途；「ISA Top 方塊」是右鍵「設定參數…」會列出它的方塊；「其他設定處」是積木右鍵「設定參數…」會列出它的指令（本身＝列在「指令週期」段，相關＝列在「相關參數」段）。**每個參數都可以**在「所有參數」視窗、快速參數、`.simparams`、`asmsim --param`／`--params` 設定；`asmc --param`／`--params` 也接受全部參數，但只有週期模型（`latency.*`、`clock.cpu_hz`、`clock.i2c_hz`）與取指相關的參數會影響它算的週期數與 WCET，映像檔永遠不受影響。所有參數目前都被模擬器使用（目錄中沒有標成「尚未被模擬器使用」的參數）。

#### 指令延遲（Instruction latency）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `latency.br_cond` | BR.COND 一道指令的執行週期（條件成立與否相同） | ISA 週期 | 1 | 0 … 100000 | — | JMP／CALL／RET／BR…（本身） |
| `latency.cascade` | CASCADE_BEGIN／CASCADE_END 一道指令的執行週期 | ISA 週期 | 1 | 0 … 100000 | — | CASCADE_BEGIN／END（本身） |
| `latency.alu` | ALU 加、減、比較、邏輯、移位一道指令的執行週期 | ISA 週期 | 1 | 0 … 100000 | — | ALU（非 MUL，本身） |
| `latency.mul` | ALU 乘法一道指令的執行週期 | ISA 週期 | 2 | 0 … 100000 | — | ALU MUL（本身） |
| `latency.mov_setup` | MOV 的固定週期（MOV 的執行週期＝固定週期＋每位元組週期 × 長度） | ISA 週期 | 1 | 0 … 100000 | — | MOV（本身） |
| `latency.mov_byte` | MOV 每搬一個位元組的週期 | ISA 週期 | 1 | 0 … 100000 | — | MOV、從結果槽的 MOV（本身） |
| `latency.slot_consume_setup` | 從 PERI_RESULT_SLOT 取用結果的 MOV 的固定週期（總週期＝固定週期＋每位元組週期 × 長度） | ISA 週期 | 2 | 0 … 100000 | — | 從 PERI_RESULT_SLOT 的 MOV（本身） |
| `latency.csr_access` | 一次 CSR 存取的週期（單位元組 EXEC_CSR＝1＋存取；SET8／CLR8 讀改寫＝1＋2 × 存取） | ISA 週期 | 2 | 0 … 100000 | — | 單位元組 EXEC_CSR（本身） |
| `latency.csr_byte` | 多位元組 EXEC_CSR 每個位元組的週期 | ISA 週期 | 2 | 0 … 100000 | — | EXEC_CSR WRITE_SP／READ_BUF（本身） |
| `latency.csr_done` | 多位元組 EXEC_CSR 結尾的週期 | ISA 週期 | 1 | 0 … 100000 | — | EXEC_CSR WRITE_SP／READ_BUF（本身） |
| `latency.pub_setup` | EXEC_PUB 的固定週期（總週期＝固定週期＋每位元組週期 × 長度） | ISA 週期 | 2 | 0 … 100000 | — | EXEC_PUB（本身） |
| `latency.pub_byte` | EXEC_PUB 每發佈一個位元組的週期 | ISA 週期 | 1 | 0 … 100000 | — | EXEC_PUB（本身） |
| `latency.event_dispatch` | 事件派送時轉向處理程序向量所花的週期 | ISA 週期 | 2 | 0 … 100000 | — | 帶 safe 的 BR（相關） |
| `latency.eret` | BR.ERET 回到返回位址所花的週期 | ISA 週期 | 2 | 0 … 100000 | — | BR.ERET（本身） |
| `latency.xfer_issue` | EXEC_XFER 發出交易的固定週期（不含匯流排上的時間） | ISA 週期 | 2 | 0 … 100000 | — | EXEC_XFER（本身） |

#### 時脈（Clocks）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `clock.cpu_hz` | ISA 時脈的頻率（規格 14.1）；所有「週期」都以它為單位 | Hz | 27000000 | 1000 … 1000000000 | （空白處）整體參數 | — |
| `clock.i2c_hz` | I2C 匯流排時脈的頻率；決定 EXEC_XFER 與從 EEPROM 取指的時間（27 MHz 下 400 kHz＝每個 SCL 脈衝 67.5 個 ISA 週期） | Hz | 400000 | 1000 … 10000000 | i2cm_top | EXEC_XFER（相關） |
| `clock.timer_hz` | Main 與 Peri 兩個計時器共用的計數時脈（13.5 MHz＝ISA 時脈除以 2，即每個 tick 2 個 ISA 週期） | Hz | 13500000 | 1000 … 1000000000 | Main Timer、Peri Timer | — |

#### 影像時序（Frame timing）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `timing.frame_cycles` | 一個畫面的長度；0＝沒有畫面時序（FRAME_END_EVT 不會發生） | ISA 週期 | 0 | 0 … 2147483647 | Frame Timing WCET | — |
| `timing.vblank_start` | 垂直消隱視窗在畫面中的起點 | ISA 週期 | 0 | 0 … 2147483647 | Frame Timing WCET | — |
| `timing.vblank_len` | 垂直消隱視窗的長度 | ISA 週期 | 0 | 0 … 2147483647 | Frame Timing WCET | — |
| `timing.line_cycles` | 一行的長度；0＝沒有行時序 | ISA 週期 | 0 | 0 … 2147483647 | Frame Timing WCET | — |
| `timing.hblank_start` | 水平消隱視窗在一行中的起點 | ISA 週期 | 0 | 0 … 2147483647 | Frame Timing WCET | — |
| `timing.hblank_len` | 水平消隱視窗的長度 | ISA 週期 | 0 | 0 … 2147483647 | Frame Timing WCET | — |
| `frame.wcet_pgl` | Frame Timing 的 WCET：PGL 提交最壞要花的時間（消隱視窗剩餘時間不少於它，PGL_COMMIT_ELIGIBLE 才成立） | ISA 週期 | 0 | 0 … 2147483647 | Frame Timing WCET | — |
| `frame.wcet_ae` | Frame Timing 的 WCET：AE 提交最壞要花的時間（AE_COMMIT_ELIGIBLE 的門檻） | ISA 週期 | 0 | 0 … 2147483647 | Frame Timing WCET | — |
| `frame.wcet_line` | Frame Timing 的 WCET：行提交最壞要花的時間（LINE_COMMIT_ELIGIBLE 的門檻） | ISA 週期 | 0 | 0 … 2147483647 | Frame Timing WCET | — |

#### 模擬器速度（Simulator pace）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `sim.speed` | IDE 讓模擬器以多快的速度執行（真實時間每秒幾個 ISA 週期），只為了方便觀看：20～100 可以逐道指令跟著看，0＝全速。不影響程式的行為與時序 | ISA 週期／秒 | 1000 | 0 … 1000000000 | （空白處）整體參數 | — |

#### 排程（Scheduling）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `sim.tie_order` | 兩個 sequencer 在同一週期都可以執行時誰先（計時事件永遠最先）。I2C 匯流排、CSR 仲裁器、Status Flag 各有自己的規則，不由它決定 | — | main_first | main_first ｜ peri_first | （空白處）整體參數 | — |
| `sim.unmapped_csr` | EXEC_CSR 存取環境檔沒有定義的位址時：當成 RAM，或視為 fault | — | ram | ram ｜ fault | CSR | — |
| `sim.fault_stops` | 發生 fault 時只停下那一個 sequencer，或兩個都停 | — | domain | domain ｜ all | （空白處）整體參數 | — |

#### 程式儲存（Program store）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `fetch.source` | 兩個解碼器從哪裡取指：eeprom＝每道指令都經 I2C 從 EEPROM 讀出（依硬體的口述說明）；frontend＝開機把 ROM 載入程式 SRAM、之後從 SRAM 讀（依規格 v31）；sram＝直接用組譯結果、不花時間 | — | eeprom | eeprom ｜ sram ｜ frontend | I2C device / EEPROM | — |
| `boot.load` | fetch.source = frontend 時，開機把兩份映像從 ROM 讀進程式 SRAM 要多久：i2c＝讀六個區域的匯流排時間；instant＝不花時間。載入完成前兩個 sequencer 都停住 | — | i2c | instant ｜ i2c | I2C device / EEPROM | — |
| `frontend.sram_latency` | fetch.source = frontend 時，程式 SRAM 從送出讀取要求到回應的 SRAM 週期數（每個 ISA 週期 2 個 SRAM 週期） | SRAM 週期 | 1 | 1 … 16 | Main-instruction Decoder、Peri-instruction Decoder | — |
| `frontend.sram_policy` | fetch.source = frontend 時，兩個 Frontend 如何共用一個 SRAM 讀取埠：shared＝先到先得、同時則 Main 先；slots＝每個 ISA 週期 Main、Peri 各有一個時槽 | — | shared | shared ｜ slots | Main-instruction Decoder、Peri-instruction Decoder | — |
| `frontend.hold_cycles` | fetch.source = frontend 時，Frontend 在 CMD_HOLD（取下一道指令之前）停留的週期 | ISA 週期 | 0 | 0 … 1000 | Main-instruction Decoder、Peri-instruction Decoder | — |
| `frontend.dec_cycles` | fetch.source = frontend 時，Frontend 在 CMD_DEC（檢查並組成正規化命令）停留的週期 | ISA 週期 | 1 | 0 … 1000 | Main-instruction Decoder、Peri-instruction Decoder | — |
| `frontend.fire_cycles` | fetch.source = frontend 時，Frontend 在 CMD_FIRE（等執行引擎接受要求）停留的週期 | ISA 週期 | 1 | 0 … 1000 | Main-instruction Decoder、Peri-instruction Decoder | — |
| `fetch.read_mode` | fetch.source = eeprom 時，解碼器如何從 EEPROM 讀一道指令：sequential＝每個連續區段一次讀取；per_byte＝每個位元組各自一次讀取；instant＝不花匯流排時間 | — | sequential | sequential ｜ per_byte ｜ instant | I2C device / EEPROM | 每一種指令（相關） |
| `fetch.transaction_overhead` | 解碼器每次讀 EEPROM 的交易額外週期 | ISA 週期 | 2 | 0 … 100000 | I2C device / EEPROM | — |

#### 解碼器（Decoders）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `main.fetch_cycles` | Main 解碼器在每道指令上多花的週期（取描述子與解碼） | ISA 週期 | 0 | 0 … 1000 | Main-instruction Decoder | Main 的每一種指令（相關） |
| `peri.fetch_cycles` | Peri 解碼器在每道指令上多花的週期（取描述子與解碼） | ISA 週期 | 0 | 0 … 1000 | Peri-instruction Decoder | Peri 的每一種指令（相關） |
| `csr.access_main` | Main 這一側一次 CSR 存取的週期；-1＝與 latency.csr_access 相同 | ISA 週期 | -1 | -1 … 100000 | Main-instruction Decoder | Main 單位元組 EXEC_CSR（本身） |
| `csr.access_peri` | Peri 這一側一次 CSR 存取的週期；-1＝與 latency.csr_access 相同 | ISA 週期 | -1 | -1 … 100000 | Peri-instruction Decoder | Peri 單位元組 EXEC_CSR（本身） |
| `reset.boot_cycles` | 從重置結束到兩個 sequencer 執行第一道指令的週期 | ISA 週期 | 0 | 0 … 1000000 | Main-instruction Decoder、Peri-instruction Decoder | — |

#### 事件（Events）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `event.dispatch_extra` | 事件派送在 latency.event_dispatch 之外多花的週期（檢查點取樣、載入向量） | ISA 週期 | 0 | 0 … 100000 | — | 帶 safe 的 BR（相關） |
| `event.eret_extra` | BR.ERET 在 latency.eret 之外多花的週期 | ISA 週期 | 0 | 0 … 100000 | — | BR.ERET（本身） |

#### 計時器（Timers）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `timer.main.clock_div` | Main 計時器的時脈：0＝與另一個計時器一樣數 clock.timer_hz（正常情況）；填數字＝只有這個計時器每隔那麼多個 ISA 週期一個 tick（測試用） | ISA 週期／tick | 0 | 0 … 65535 | Main Timer | — |
| `timer.main.start_latency` | Main 計時器：從啟動它的 EXEC_CSR 到第一個 tick 的週期 | ISA 週期 | 0 | 0 … 1000000 | Main Timer | — |
| `timer.main.done_latency` | Main 計時器：從最後一個 tick 到 BR 看得到完成旗標的週期 | ISA 週期 | 0 | 0 … 1000000 | Main Timer | — |
| `timer.peri.clock_div` | Peri 計時器的時脈：0＝與另一個計時器一樣數 clock.timer_hz（正常情況）；填數字＝只有這個計時器每隔那麼多個 ISA 週期一個 tick（測試用） | ISA 週期／tick | 0 | 0 … 65535 | Peri Timer | — |
| `timer.peri.start_latency` | Peri 計時器：從啟動它的 EXEC_CSR 到第一個 tick 的週期 | ISA 週期 | 0 | 0 … 1000000 | Peri Timer | — |
| `timer.peri.done_latency` | Peri 計時器：從最後一個 tick 到 BR 看得到完成旗標的週期 | ISA 週期 | 0 | 0 … 1000000 | Peri Timer | — |
| `timer.prescaler` | 兩個計時器的 tick 怎麼產生：free_running＝除頻後的時脈一直在跑，tick 落在固定的格線上，等待時間與啟動時機有關；restart＝啟動時除頻器也重新開始，每次等待都剛好是週期 × 每 tick 的週期數 | — | free_running | free_running ｜ restart | Main Timer、Peri Timer | — |
| `timer.count` | 週期設為 N 時實際數幾個 tick：n＝N 個；n_plus_1＝N＋1 個（在下溢時才完成） | — | n | n ｜ n_plus_1 | Main Timer、Peri Timer | — |
| `timer.phase` | 只用於 free_running：重置後第一個 tick 所在的週期（tick 的格線由它起算） | ISA 週期 | 0 | 0 … 65535 | Main Timer、Peri Timer | — |

#### I2C 路徑（I2C path）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `i2ch.overhead` | 從 EXEC_XFER 到 I2C 主控端開始動作的額外週期（i2ch 方塊） | ISA 週期 | 0 | 0 … 1000000 | i2ch | EXEC_XFER（相關） |
| `i2c.ack_delay` | I2C 每個位元組階段在 ACK 上多花的週期 | ISA 週期／位元組 | 0 | 0 … 1000 | i2cm_top | EXEC_XFER（相關） |
| `i2c.stretch` | I2C 每個位元組階段的時脈延展週期 | ISA 週期／位元組 | 0 | 0 … 1000000 | i2cm_top | EXEC_XFER（相關） |
| `i2c.turnaround` | 帶暫存器位址的讀取在換向（重複起始）時多花的週期 | ISA 週期 | 0 | 0 … 1000000 | i2cm_top | EXEC_XFER（相關） |

#### CSR 仲裁器（CSR arbiter）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `csr.arbiter_policy` | Main／Peri 共用的 CSR 仲裁器：先到先得，被占用時另一邊的 EXEC_CSR 要等。兩邊同一週期抵達時由它決定誰先（none＝不模擬競爭） | — | main_first | none ｜ main_first ｜ peri_first ｜ round_robin | Main/Peri CSR Arbiter | EXEC_CSR（相關） |
| `csr.arbiter_penalty` | CSR 仲裁器空出來之後，等待的一方還要多等的週期（交接） | ISA 週期 | 0 | 0 … 100000 | Main/Peri CSR Arbiter | EXEC_CSR（相關） |

#### 資料通道（Data path）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `datapath.contention` | 是否模擬 Data Xfer 的競爭：Peri 的 EXEC_PUB 與 Main 從 PERI_RESULT_SLOT 的 MOV 共用它，被占用時要等 | — | false | true ｜ false | Data Xfer | EXEC_PUB、從結果槽的 MOV、Peri 的 EXEC_XFER（相關） |
| `datapath.contention_cycles` | Data Xfer 空出來之後，等待的一方還要多等的週期 | ISA 週期 | 0 | 0 … 100000 | Data Xfer | 同上（相關） |

#### 結果槽（Result slot）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `slot.copy_extra` | EXEC_PUB 把 rx_buf 複製到結果槽多花的週期：指令變長，結果也晚這麼久才看得到 | ISA 週期 | 0 | 0 … 100000 | result_slot  (to Main) | EXEC_PUB（本身） |
| `slot.valid_delay` | 從複製完成到 Main 看得到 PERI_RESULT_VALID 的延遲 | ISA 週期 | 0 | 0 … 100000 | result_slot  (to Main) | EXEC_PUB、從結果槽的 MOV（相關） |

#### 狀態旗標（Status flags）

| 參數 | 意義（IDE 中文說明） | 單位 | 初始值 | 範圍／選項 | ISA Top 方塊 | 其他設定處 |
|---|---|---|---|---|---|---|
| `flag.arbiter_policy` | Main／Peri 共用的 Status Flag 單元：會讀旗標的 BR 占用它，另一邊的 BR 要等。兩邊同一週期抵達時由它決定誰先（none＝不模擬競爭） | — | main_first | none ｜ main_first ｜ peri_first ｜ round_robin | Main Status Flag、Polling / Status Flag | 條件 BR（相關） |
| `flag.access_cycles` | 一道 BR 占用 Status Flag 單元多久 | ISA 週期 | 1 | 1 … 100000 | Main Status Flag、Polling / Status Flag | 條件 BR（相關） |
| `flag.arbiter_penalty` | Status Flag 單元空出來之後，等待的 BR 還要多等的週期（交接） | ISA 週期 | 0 | 0 … 100000 | Main Status Flag、Polling / Status Flag | 條件 BR（相關） |
| `flag.sample_delay_main` | Main 的 BR 看到的是幾個週期以前的旗標（計時器、影像視窗、結果槽等；不含 ALU 旗標） | ISA 週期 | 0 | 0 … 100000 | Main Status Flag | Main 條件 BR（相關） |
| `flag.sample_delay_peri` | Peri 的 BR 看到的是幾個週期以前的旗標 | ISA 週期 | 0 | 0 … 100000 | Polling / Status Flag | Peri 條件 BR（相關） |

---

## 7.8 編輯版面（拖曳方塊、繞線）

內建版面的方塊位置是依 ISA Top 設計圖的描述排的；你可以自己移動方塊，連線會自動繞開。

1. 按 ISA Top 標題列的「**編輯版面**」（按下狀態）。
   - 看到：標題列出現綠字「編輯版面中：拖曳方塊即可移動；Ctrl+Z 復原；再按一次「編輯版面」結束」；畫布顯示 20 單位格線，右邊與下面多出一大片可擺放的空白；這時**左鍵點方塊不會開面板**。
2. 把滑鼠移到方塊上（游標變成移動樣式），按住左鍵拖曳。
   - 看到：預覽框跟著移動並對齊 10 單位格線；可以放的位置是綠色，不能放（離其他方塊不到 20、進入卡片區、超出左邊或上邊）是紅色。在紅色處放開，方塊留在原位；`Esc` 取消拖曳。拖到視窗邊緣 30 px 內，畫面會自動捲動。
   - 放開後：和這個方塊相連的線、被它壓到的線重新繞線（只走水平與垂直線）。找不到路線的線畫成直線，輸出面板記一行「ISA Top：… 找不到繞開方塊的路線（先畫成直線）」。
3. 「版面 ▾」選單：
   - 「復原上一個變更」（`Ctrl+Z`，最多 50 步）
   - 「全部重新繞線」：每條線都改走自動繞線的路線
   - 「重設版面」：回到原本載入的版面（只有改過時可按）
   - 「匯出版面檔…」：存成 `.layout`（預設檔名 `isa_top.layout`）
   - 「匯入版面檔…」：有錯誤時跳出「無法使用：原因」並拒絕
   - 「改用內建版面」：只有正在使用版面檔時可按
4. 再按一次「編輯版面」結束。

![編輯版面模式](guide/figures/isatop_edit_layout.png)


你的修改會存在本機設定（內建版面存在 `isatop.edits.builtin`），下次開 IDE 還是同樣的版面。

> 拖曳必須用真的滑鼠操作；自動化 UI 測試無法在 offscreen 模式送出拖曳事件。

---

## 7.9 除錯時的 ISA Top（一步一步）

前提：範例 01 已開啟（7.2 步驟 1），參數是初始值，模擬器分頁已開（7.2 步驟 2）。

1. 在專案樹雙擊 `hello.asm` 開啟它，在**第 24 行**（`EXEC_CSR WRITE_SP GYRO_X_CORR_L, len=2, ptr=0`）的行號左邊點一下（或把游標放在第 24 行按 `F9`）。
   - 看到：第 24 行左邊出現紅點（中斷點）。
2. 在除錯工具列的「速度：」下拉選「**全速**」。
   - 看到：狀態列「模擬器速度：全速」。（預設每秒 1000 週期，要跑 6 分多鐘才到中斷點。）
3. 切回「模擬器」分頁，按 `F5`。
   - 看到：模擬器在中斷點停下，編輯器把第 24 行標成目前執行的位置。ISA Top 各方塊的值：

     | 方塊 | 列 | 值 |
     |---|---|---|
     | Main-instruction Decoder | PC／executed／fault | `0x0012`／`50`／`none`；標題列右邊有 **STEP ▶**（單步焦點預設是 Main） |
     | ISA Main Code | PC | `0x0012` |
     | Peri-instruction Decoder | PC／executed | `0x0000`／`0`（這個範例沒有 Peri 程式） |
     | MAIN_SCRATCHPAD | [0..7] | `05 00 01 00 05 00 00 00`（計數器 5、步進 1、上限 5） |
     | ALU | OPA／OPB／OUT | `05 00`／`05 00`／`05 00` |
     | ALU | cmp_true／zero／negative | `● on`／`○ off`／`○ off` |
     | Main Status Flag | ALU_CMP_TRUE | `● on` |
     | I2C device / EEPROM | cycle | `382472` |

   - 時間軸改成**即時模式**（「即時：執行中的模擬器」預設勾選）：摘要以「即時：停在週期 382472」開頭，後面接「  ·  歷史裡有 N 條 Main 與 0 條 Peri 指令」（全速時 N 可能少於 50：有一部分事件來不及送到時間軸，見 7.13），下一行「在時間軸上雙擊：把模擬器倒回到那個週期（更晚的部分會被忘掉；從那裡繼續執行）。」；「執行」「存下這次」等分析用的按鈕變灰。
   - 這些數字和命令列 `asmsim` 停在同一個中斷點時一致（`stop: breakpoint at cycle 382472`、`main.pc: 0x0012`、`instructions=50`，見 7.15）。

   ![範例 01 停在中斷點時的 ISA Top](guide/figures/isatop_at_breakpoint.png)

4. 按 `F10`（單步跳過）。
   - 看到：Main Decoder 的 PC 變成 `0x0014`、executed `51`；`EXEC_CSR` 連線（Decoder → CSR Arbiter）與 Arbiter→CSR 連線亮起琥珀色，CSR Arbiter、CSR 方塊閃一下；寫入的是 CSR `0x120`（`GYRO_X_CORR_L`）= `0x05`、`0x121` = `0x00`。「CSR」方塊顯示程式命名的前 5 個 CSR，依組譯結果符號表的順序（sample 01 是 `AE_CTRL`、`GYRO_X_CORR_L`、`PERI_CTRL`、`PERI_TPER`、`PERI_TPER_H`），所以 `GYRO_X_CORR_L` 是第二列，變成 `GYRO_X_CORR_L=0x05` 並閃黃色。
5. 按 `Shift+F5` 停止。

---

## 7.10 執行狀態（時間軸）

### 7.10.1 控制列

| 元件 | 英文原文 | 說明 |
|---|---|---|
| 即時：執行中的模擬器 | live: the running simulator | 除錯中才可勾；勾選（預設）時時間軸顯示正在除錯的模擬器的歷史 |
| 跟隨 | follow | 即時模式才可勾；讓最新部分一直在視野右邊；縮放或拖曳時間軸會自動取消，再勾一次追上最新 |
| 執行 | Run | 分析模式：用目前參數另外跑一次 |
| 參數一改就自動執行 | run when a parameter changes | 預設勾選：參數或程式一改，約 0.25 秒後重跑 |
| 比較對象 | compare with | 「比較對象：初始值」（預設；用初始值再跑一次當基準）、「比較對象：存下的那次」、「比較對象：無」 |
| 存下這次 | Save this run | 把這次當基準，比較對象自動切成「存下的那次」 |
| 週期上限 | （數字框，後綴「 週期」） | 分析模式最多跑幾個週期：預設 100000，範圍 1000～20000000，每格 10000 |
| 全部看到 | Fit | 整段縮放到視窗 |
| 第一個差異 | First difference | 跳到最先被移動的指令並放大 |

第二列是六個類別開關（各自的顏色）：**事件**（洋紅）、**匯流排**（青綠）、**結果（Peri → Main）**（綠）、**計時器**（橘）、**消隱視窗**（藍）、**等共用資源**（橘紅）。

接著是摘要、統計行、說明行（預設「游標停在標記、色條或箭頭上：看它是什麼。點標記：跳到造成它的那條指令。」）、時間軸圖，最下面是差異表（欄：定序器、#、指令、基準週期、週期、位移；位移正數紅字＝變晚、負數藍字＝變早；最多列 400 筆；點一列，時間軸聚焦到那條指令）。

### 7.10.2 兩種模式

| 模式 | 什麼時候 | 時間軸畫什麼 |
|---|---|---|
| 分析模式 | 沒有在除錯，或取消「即時」 | 用目前參數獨立跑一次（不影響除錯），Main、Peri 兩條軌道（方塊寬度＝指令花的週期），下方疊一條「基準」軌道，最下面是兩個定序器的累積位移折線 |
| 即時模式 | 除錯中且勾「即時」 | 正在除錯的模擬器最近的歷史（7.13）；紅色虛線「現在」標出目前週期 |

### 7.10.3 標記、色條與連線

| 類別 | 畫成什麼 |
|---|---|
| 結果（Peri → Main） | Peri 軌道上 `EXEC_PUB` 的菱形，到 Main 取走的圓點之間一條帶箭頭的線，線旁寫等了幾週期；還沒取走是虛線；被蓋掉（overrun）是紅色叉 |
| 事件 | 提出→派送：斜線色條；派送→返回：實心色條 |
| 計時器 | 啟動→到期：軌道下緣的色條；到期前又被啟動畫成虛線框 |
| 匯流排 | I2C 傳輸結束的方塊（NACK 寫在說明裡） |
| 消隱視窗 | 兩條軌道背後一片淡藍 |
| 等共用資源 | 等 I2C 匯流排、CSR 仲裁器、Status Flag 單元、Data Xfer 的那段時間 |

游標停在標記上，說明行顯示它是什麼（例如「service 1 的結果：Peri 在週期 N 發佈，Main 在週期 M 取走（等了 K 週期）」）；點標記跳到造成它的指令。統計行例如「結果：發佈 N 筆、取走 M 筆，在結果槽裡等了平均…／最多…週期」「計時器： Peri N 次、平均 … 週期；」「匯流排：N 次傳輸，M 次沒有回應」「等共用資源：Main … 次（共 … 週期）、Peri …」。

---

## 7.11 執行時序：週期怎麼算

一道指令的時間＝**取指**＋**執行**（＋等共用資源）。

**執行週期**（`.lst` 清單的 CYC 欄就是它）：

| 指令 | 執行週期（初始值） | 範例 01 清單的 CYC |
|---|---|---|
| `MOV`（n 位元組） | `latency.mov_setup` + `latency.mov_byte` × n = 1 + n | 2 位元組 → 3 |
| `ALU`（非 MUL） | `latency.alu` = 1 | 1 |
| `EXEC_CSR WRITE8` | 1 + `latency.csr_access` = 3 | 3 |
| `EXEC_CSR SET8／CLR8`（讀改寫） | 1 + 2 × `latency.csr_access` = 5 | 5 |
| `EXEC_CSR WRITE_SP`（2 位元組） | 1 + `latency.csr_byte` × 2 + `latency.csr_done` = 6 | 6 |
| `BR`／`JMP` | `latency.br_cond` = 1 | 1 |

**取指週期**（`fetch.source = eeprom`）：一次讀 n 個位元組要傳 `2 + 位址位元組數 + n` 個位元組階段，每階段 9 個 SCL 脈衝。
週期＝⌈9 × 階段數 × `clock.cpu_hz` ÷ `clock.i2c_hz`⌉ ＋ 階段數 × (`i2c.ack_delay` + `i2c.stretch`) ＋ `fetch.transaction_overhead`。
27 MHz／400 kHz、2 個位址位元組時：讀 1 位元組 3,040 週期、2 位元組 3,647、4 位元組 4,862。一道指令要讀程式碼、描述子（EXEC_XFER 另加 DeviceMap）、常數，各一次讀取。`asmsim --decoded` 每一行最後的數字就是它（範例 01 實測：`ALU ADD` 6080、`MOV` 7902、`BR`／`JMP` 6687、單位元組 `EXEC_CSR` 7294、從常數池的 `MOV` 11549）。
`fetch.source = frontend` 時改用 `frontend.*` 各狀態的週期（每道只有幾週期）；`fetch.source = sram` 或 `fetch.read_mode = instant` 時取指不花時間。

**WCET**：建置時 `.wcet` 查詢會算「執行＋取指」，輸出面板顯示例如「WCET commit_write: 7300 cycles (6 executing + 7294 fetching the instructions)」。**不含**等另一個 sequencer 的時間。

---

## 7.12 倒轉（回到過去的某個週期）

除錯中、暫停時，在**時間軸上雙擊**：在指令上＝回到那條指令開始的週期，在空白處＝回到滑鼠所在的週期。

- 看到：狀態列「正在把模擬器倒回週期 N」；之後 ISA Top、各面板、編輯器游標都顯示**那個週期**的狀態。
- 更晚的歷史會被忘掉，可以從那裡單步或繼續。
- 原理：模擬器每 10,000 週期存一個快照、保留 500 個，倒轉＝還原最近的快照再往前重播，所以只能回到**最近約 500 萬週期**內。
- 有即時連線（真實 sensor）的專案，倒轉前會先詢問（會重新讀寫真實 sensor，或由錄製回答）。

---

## 7.13 軌跡環形緩衝與連線

- 除錯時 IDE 持續記錄**最近的指令與標記**（兩個序列器的指令、事件的提出／派送／返回、I2C 傳輸結束、發佈、取走、overrun、故障），預設保留最近 **60,000 條指令**（設定鍵 `trace.rows`，1,000～2,000,000），滿了丟最舊的；摘要會寫「（從週期 N 開始：更早的 M 條已經丟掉）」。
- **全速**時一次更新送不完所有事件，沒送到的那一段在時間軸上畫成**斜線**並寫「事件缺漏」，摘要寫「有 N 段模擬器跑得太快、沒能全部記錄（斜線）」。要完整紀錄就把速度調慢。
- 停止除錯：緩衝清空，時間軸回到分析模式。

---

## 7.14 裝置狀態（卡片）

用範例 20 或 21（三顆虛擬 sensor）就看得到：

| 卡片顏色 | 意思 |
|---|---|
| 藍 | 虛擬 I2C 模組（`kind = virtual`） |
| 綠 | 即時轉送到真實 sensor（例如 `CH341 #0`，範例 22） |
| 琥珀 | 連線失敗後改用虛擬模組（標籤「虛擬（CH341 #0 失敗）」） |
| 紫 | 從錄製檔重播（範例 25，標籤 `replay mpu6050_bench.rec`） |

卡片內容：名稱與位址、sensor 定義（沒有時「沒有 sensor 定義」）、最近一筆交易（「最近」，例如 `R 0x43 x6 : 05 1F FD 71 00 00`；沒有時「尚無 XFER」）、每個欄位**現在這一刻**的產生值與單位（量測尚未完成時「-（尚未量測）」）、「XFER N 次   NACK M」。還沒除錯時數值是「開始 Debug（F5）後顯示數值」。

![範例 21 除錯中的三張裝置卡片](guide/figures/device_cards_sample21.png)


- Peri 對哪個裝置做 EXEC_XFER，i2cm_top 到那張卡片的支線亮起（NACK 是紅色），卡片裡碰到的列閃淡黃色。
- 點卡片：開啟硬體設計器並選到那個裝置（提示「點一下：在硬體設計器中顯示」）。
- 除錯中改了硬體描述：卡片標題旁出現「（硬體已變更：重新開始 Debug 才會套用）」。
- 倒轉時卡片也回到那個時間點（XFER 次數、最近一筆、數值）。

---

## 7.15 用命令列證明：參數一改，週期就變

以下每個指令都在複製出來的範例資料夾內實際執行過，輸出原樣貼上。IDE 的時間軸用的是同一個模擬器核心。

**(1) 取指方式：`fetch.read_mode`（範例 01）**

在 10.0.2 複製出來的範例資料夾 `ac_work` 裡執行（工具在 PATH 上）：

<!-- check: run session=c7 copy=sample cd=sample rc=0 -->
```
$ cd 01_hello_csr
$ asmsim -I ../common hello.asm --scenario hello.scn
     stop: condition at cycle 389165 (until main.halted)
ok   line 3: the counter reached the limit
ok   line 4: WRITE_SP wrote the counter to the CSR (low byte)
ok   line 5: WRITE8, SET8 and CLR8 left bit 4 set
ok   line 6: main.faulted == 0
scenario: PASS (4 checks, 0 failures)
$ asmsim -I ../common hello.asm --scenario hello.scn --param fetch.read_mode=instant
     stop: condition at cycle 122 (until main.halted)
...（4 個 ok 同上）
scenario: PASS (4 checks, 0 failures)
```
程式結果相同（4 項檢查都通過），停機時間從 389,165 變成 122 週期。

**(2) 指令延遲：`latency.alu`（範例 01，取指不花時間以便看清楚）**

<!-- check: run session=c7 rc=0 -->
```
$ asmsim -I ../common hello.asm --scenario hello.scn --param fetch.read_mode=instant --param latency.alu=3
     stop: condition at cycle 142 (until main.halted)
...
scenario: PASS (4 checks, 0 failures)
```
122 → 142，多 20 週期。手算：迴圈跑 5 圈，每圈 2 道 ALU（`ADD`、`CMP.EQ`），共 10 道，每道從 1 週期變 3 週期，10 × 2 = 20。✔

**(3) I2C 時脈：`clock.i2c_hz`（範例 14）**

<!-- check: run session=c7 rc=0 -->
```
$ cd ../14_main_peri_sim
$ asmsim main_peri.asm -I ../common --env main_peri_env.cfg --params main_peri.simparams --scenario main_peri.scn
     stop: condition at cycle 111854 (until slot.valid)
ok   line 3: Peri published SID_IMU_GYRO_RAW
ok   line 4: gyro X raw = 10, high byte first
     stop: condition at cycle 458953 (until csr[0x120] == 10)
ok   line 6: Main committed the corrected X to the CSR
ok   line 7: peri.error == 0
scenario: PASS (4 checks, 0 failures)
$ asmsim main_peri.asm -I ../common --env main_peri_env.cfg --params main_peri.simparams --scenario main_peri.scn --param clock.i2c_hz=1000000
     stop: condition at cycle 44780 (until slot.valid)
...
     stop: condition at cycle 451437 (until csr[0x120] == 10)
...
```
Peri 發佈從 111,854 提早到 44,780；Main 寫入 CSR 從 458,953 變 451,437。組譯器的 WCET 也跟著變：

<!-- check: run session=c7 rc=0 -->
```
$ asmc main_peri.asm -I ../common --params main_peri.simparams -o /tmp/mp
Main: code 31 bytes, image 106 bytes -> /tmp/mp.main.bin
Peri: code 16 bytes, image 33 bytes -> /tmp/mp.peri.bin
WCET commit_write: 7300 cycles (6 executing + 7294 fetching the instructions)
the WCET is planning-only, not a guarantee: readiness is L0 structural (asmc --readiness says what is missing)
fetch time counted as: I2C EEPROM, one read per region, 400000 Hz; waiting for the other sequencer (shared bus, arbiters) is not counted
$ asmc main_peri.asm -I ../common --params main_peri.simparams --param clock.i2c_hz=1000000 -o /tmp/mp
...
WCET commit_write: 2926 cycles (6 executing + 2920 fetching the instructions)
...
fetch time counted as: I2C EEPROM, one read per region, 1000000 Hz; waiting for the other sequencer (shared bus, arbiters) is not counted
```
（輸出路徑在實際執行時是暫存資料夾，這裡寫成 `/tmp/mp`。）

**(4) 計時器：`clock.timer_hz`、`timer.count`（範例 14，取指不花時間）**

<!-- check: run session=c7 excerpt rc=0 -->
```
$ asmsim main_peri.asm -I ../common --env main_peri_env.cfg --params main_peri.simparams --scenario main_peri.scn --param fetch.read_mode=instant
     stop: condition at cycle 6686 (until slot.valid)
     stop: condition at cycle 435640 (until csr[0x120] == 10)
$ ... --param fetch.read_mode=instant --param clock.timer_hz=6750000
     stop: condition at cycle 7884 (until slot.valid)
     stop: condition at cycle 435640 (until csr[0x120] == 10)
$ ... --param fetch.read_mode=instant --param timer.count=n_plus_1
     stop: condition at cycle 6688 (until slot.valid)
     stop: condition at cycle 435640 (until csr[0x120] == 10)
```
（`...` 代表和第一行相同的前段；只列出 `stop` 行。）Peri 計時器 600 tick：時脈減半，每 tick 從 2 變 4 週期，發佈晚 1,198 週期（≈ 600 × 2，差的 2 週期是 `free_running` 的 tick 格線對齊）；`n_plus_1` 多數一個 tick，晚 2 週期。Main 寫入時間不變，因為它在等消隱視窗（第一個視窗 435,638～450,000）。

**(5) Frame Timing WCET：`frame.wcet_pgl`（範例 14）**

<!-- check: run session=c7 rc=1 -->
```
$ asmsim main_peri.asm -I ../common --env main_peri_env.cfg --params main_peri.simparams --scenario main_peri.scn --param frame.wcet_pgl=20000
     stop: condition at cycle 111854 (until slot.valid)
ok   line 3: Peri published SID_IMU_GYRO_RAW
ok   line 4: gyro X raw = 10, high byte first
     stop: cycle_limit at cycle 100111854
FAIL line 6: Main committed the corrected X to the CSR   [csr[0x120] == 10 is false]
ok   line 7: peri.error == 0
scenario: FAIL (4 checks, 1 failures)
```
WCET 20,000 比消隱視窗（14,362 週期）還長，`PGL_COMMIT_ELIGIBLE` 永遠不成立，Main 一直等，不提交（結束碼 1）。這正是範例 14 README 說「要看到的」失敗。

**(6) 中斷點時的狀態（對照 7.9）**

情境檔 `bp.scn`（自己建立，放在任何資料夾）：
<!-- check@2: run session=c7 cd=sample/01_hello_csr sub="/路徑/=>/tmp/" rc=0 -->
<!-- check: save session=c7 file=/tmp/bp.scn -->
```
break main:finish
run 10000000
dump
```
```
$ asmsim -I ../common hello.asm --scenario /路徑/bp.scn
     breakpoint 1 at main:finish (pc 18)
     stop: breakpoint at cycle 382472 (Main breakpoint at pc 18)
     state:
cycle: 382472
main.pc: 0x0012
main.state: running  instructions=50
main.scratch:  05 00 01 00 05 00 00 00 00 00 00 00 00 00 00 00 
...
main.alu: opa=0x0005 opb=0x0005 out=0x00000005
main.flags: cmp=1 zero=0 neg=0 carry=0 borrow=0 ovs=0 ov16=0
...
scenario: PASS (0 checks, 0 failures)
```

---

## 7.16 本章小結

- 「模擬器」分頁＝上半 ISA Top（19 個方塊、連線、裝置卡片）＋下半時間軸。
- 有 ⚙ 的方塊按右鍵「設定參數…」；空白處右鍵是「整體參數」；積木右鍵是指令參數；全部都在「所有參數」。
- 改參數後：⚙ 變琥珀色、狀態列「參數：N 項已更改」、時間軸自動重跑並和基準比較。
- 參數存在 `.simparams`；命令列 `asmsim --param` 得到一樣的數字。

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

# 第 10 章 命令列工具

IDE 做的事情（建置、模擬、反組譯、硬體描述、積木）都有對應的命令列工具，適合批次檢查、CI 與沒有畫面的電腦：

| 工具 | 做什麼 |
|---|---|
| `asmc` | 組譯器：`.asm` → 邏輯映像、清單、對照表、EEPROM 燒錄檔、WCET |
| `asmsim` | 模擬器：執行程式或燒錄檔、情境腳本檢查、追蹤、錄製／重播 |
| `asmdis` | 反組譯器：邏輯映像或燒錄檔 → `.asm`，並可檢查能不能組回同一份 |
| `asmhw` | 硬體描述 `.achw` → 定義檔與模擬器環境檔 |
| `asmblk` | 積木檔 `.acblk` ↔ `.asm` |
| `acide_hwcheck` | USB-I2C 轉接器的驗證工具：列出轉接器、監看插拔、掃描 bus、診斷報告（10.6；只有 Windows 版列得出轉接器） |

所有工具的結束碼：**0 成功、1 內容有問題（組譯錯誤、情境腳本失敗、fault、檢查不符）、2 用法或檔案讀寫錯誤**（`asmsim` 另有 3，見 10.2；`acide_hwcheck` 的 3、4 見 10.6）。工具的訊息都是英文（翻譯只涵蓋 IDE 介面）。

## 10.0 本手冊的指令慣例（所有章節通用）

本手冊所有命令列的例子（第 2～11 章）都照這一節的寫法。本章的指令都實際執行過，輸出原樣貼上（只有很長的輸出用 `...` 省略）。

### 10.0.1 工具放在 PATH 上

手冊直接寫工具的名稱（`asmc …`、`asmsim …`），不寫完整路徑。所以先讓系統找得到這五個工具：

| 安裝方式 | 工具在哪裡 | 怎麼加進 PATH |
|---|---|---|
| Windows 發佈資料夾（第 0 章 0.1） | 發佈資料夾本身：`asmc.exe`、`asmsim.exe`、`asmdis.exe`、`asmhw.exe`、`asmblk.exe` 和 `AssemblyCoreIDE.exe` 放在一起 | 每開一個命令視窗設一次（見下面） |
| Rocky Linux 8 的 RPM（第 0 章 0.2） | `/usr/lib64/assemblycore-ide/bin/`；RPM 已經在 `/usr/bin` 建好同名的連結 | 不用做任何事 |
| 自己從原始碼建置（開發用） | 建置資料夾，例如 `build/` | 在原始碼根目錄執行 `export PATH=$PWD/build:$PATH` |

Windows（把 `D:\Tools\AssemblyCore` 換成你放發佈資料夾的位置；只對這個視窗有效）：

- cmd：`set PATH=D:\Tools\AssemblyCore;%PATH%`
- PowerShell：`$env:Path = "D:\Tools\AssemblyCore;" + $env:Path`

Windows 上打 `asmc` 或 `asmc.exe` 都可以。設好後，`asmc --help` 的第一行應該是 `usage: asmc [options] file.asm [file2.asm ...]`。

### 10.0.2 範例放在哪裡：一律先複製再用

| 資料夾 | Windows | Rocky Linux（RPM） |
|---|---|---|
| 範例專案 `sample` | `<發佈資料夾>\sample` | `/usr/lib64/assemblycore-ide/sample` |
| 手冊用到的範例檔 `guide`（各章的完成品、參考輸出、`check_example.py`） | `<發佈資料夾>\guide` | `/usr/lib64/assemblycore-ide/guide` |
| 本手冊 `Guide_Manual.md`、`Guide_Manual.pdf` | 發佈資料夾 | `/usr/lib64/assemblycore-ide/` |

**不要直接在這些資料夾裡建置或修改**：Rocky 上它們是唯讀的（建置要寫 `out/`，會失敗）；Windows 上會改到原件，其他範例也可能受影響（例如共用的 `sample\common\defs.inc`）。

- **IDE**：用「新增專案」精靈的「範例專案」（第 2 章），它會把範例複製到你指定的資料夾。
- **命令列**：把整個 `sample` 複製成 `ac_work`，在複製的資料夾裡操作。

Windows（cmd）：

<!-- check: skip reason="Windows cmd" -->
```
xcopy /E /I D:\Tools\AssemblyCore\sample %USERPROFILE%\ac_work
cd /d %USERPROFILE%\ac_work\01_hello_csr
asmc --help
```

Rocky Linux：

<!-- check: run session=cli copy=sample cd=sample/01_hello_csr root=~/ac_work skiplines=2 -->
```
$ cp -r /usr/lib64/assemblycore-ide/sample ~/ac_work
$ cd ~/ac_work/01_hello_csr
$ asmc --help | head -1
usage: asmc [options] file.asm [file2.asm ...]
```

（從原始碼建置時，第一行改成在原始碼根目錄執行 `cp -r sample ~/ac_work`。本手冊檢查這些指令時，複製到的是暫存資料夾而不是 `~/ac_work`；位置不影響結果。）

本章以下的指令都在這份 `ac_work` 裡執行；`cd ../03_call_models` 這類指令就是在複製出來的範例資料夾之間移動。

### 10.0.3 輸出資料夾會自動建立

`-o out/hello`、`--trace out/run.trace` 這類輸出指到的資料夾不存在時，工具會自己建立（好幾層也可以）。所以手冊的指令前面都不先 `mkdir`。只有真的寫不進去（沒有寫入權限、有一個同名的**檔案**擋住）時才失敗，結束碼 2，見第 11 章 11.5「無法寫入輸出檔」。

### 10.0.4 手冊用到的幾個 shell 指令

工具本身在每個系統上都一樣（路徑寫 `/` 或 `\` 都接受）。手冊另外只用了少數幾個 Linux shell 指令，大多只是為了「只看輸出的一部分」，你也可以直接用編輯器開檔案看。在 Windows 上照下表換：

| 手冊寫的（Linux） | 做什麼 | Windows cmd | PowerShell |
|---|---|---|---|
| `cp -r A B` | 複製整個資料夾 | `xcopy /E /I A B` | `Copy-Item -Recurse A B` |
| `cp A B` | 複製一個檔案 | `copy A B` | `Copy-Item A B` |
| `mkdir -p A/B` | 建立資料夾（含上層） | `mkdir A\B` | `mkdir A/B` |
| `cat F` | 顯示整個檔案 | `type F` | `Get-Content F` |
| `ls` | 列出檔案 | `dir /b` | `Get-ChildItem -Name` |
| `head -N F`、`… \| head -N` | 只看前 N 行 | `more F`（一頁一頁看） | `Get-Content F -TotalCount N`、`… \| Select-Object -First N` |
| `tail -N` | 只看最後 N 行 | 用 `more` 看到最後 | `… \| Select-Object -Last N` |
| `sed -n A,Bp F` | 只看第 A～B 行 | 用編輯器開檔，跳到第 A 行 | `Get-Content F \| Select-Object -Skip (A-1) -First (B-A+1)` |
| `wc -l` | 算行數 | `find /c /v ""` | `Measure-Object -Line` |
| `grep TEXT F` | 只看含 TEXT 的行 | `findstr TEXT F` | `Select-String TEXT F` |
| `cmp A B` | 比對兩個檔案是否完全相同（相同時不印任何東西） | `fc /b A B` | `fc.exe /b A B` |
| `echo $?` | 上一個指令的結束碼 | `echo %ERRORLEVEL%` | `$LASTEXITCODE` |
| `A && B` | A 成功才執行 B | 相同 | 分兩行打（PowerShell 7 也接受 `&&`） |
| `2>&1` | 錯誤訊息（標準錯誤）也一起送進管線 | 相同 | 相同 |

注意：cmd 自己的指令（`type`、`copy`、`mkdir`、`more`）的路徑要寫 `\`，例如 `type out\hello.lst`；寫 `/` 會被當成選項。

`python3 …`（9.4 的 `check_samples.py`、`guide` 裡的 `check_example.py`）需要 Python 3。Windows 發佈資料夾**不附** Python；沒有 Python 也能用 IDE 與全部五個工具。

---

## 10.1 asmc（組譯器）

### 10.1.1 全部選項（`asmc --help`）

<!-- check: run session=cli cmd="asmc --help" -->
```
usage: asmc [options] file.asm [file2.asm ...]
  -o PREFIX            output name prefix (default: the first input without extension)
  --call-model M       inline (default) | softret   how CALL / RET are lowered
  --profile FILE       target profile (table depths, latencies, softret slots); see profiles/default.profile
  -I DIR               include search directory (also the including file's directory)
  --list               write PREFIX.lst   (listing with addresses, bytes, cycles, decoded descriptors)
  --map                write PREFIX.map   (sections, table usage, procedures, symbols, WCET)
  --summary            print the build summary: image / code / SRAM / EEPROM sizes and every table against their limits
                       (>=90% and OVER marked), the WCET, the call model, the readiness level (also when the build fails)
  --dbg                write PREFIX.dbg.json (debug information for the simulator / IDE)
  --hex                write PREFIX.main.hex / PREFIX.peri.hex (Intel HEX of the logical images)
  --artifacts          write the v31 artifact set next to the images (see below)
  --wcet A:B           worst-case cycles between Main labels A and B (repeatable)
  --params FILE        the simulator's hardware parameters (a .simparams file: [params], key = value) for the cycle counts and the WCET
  --param KEY=VALUE    one hardware parameter, e.g. clock.i2c_hz=1000000 (repeatable; wins over --params)
  --fetch-time         count the time to fetch each instruction in the WCET with the default parameters (implied by --params / --param)
  --pad-tables         pad every descriptor table to the profile depth
  --werror             warnings fail the build
  --dataflow M         off | warn (default) | error   the data-flow check (docs/ASM_SYNTAX.md, W5xx)
  --no-warn CODE       drop a warning code, e.g. W502 (repeatable)
  --eeprom             also write the EEPROM image (see below)
  --print-profile      print the effective profile and exit
  --profile-gaps       list what the effective profile still leaves unconfirmed (planning values) and exit
  --readiness          the readiness level of the profile (and the parameters given): L0 structural / L1 binary-approved /
                       L2 timing-approved, what it allows, what is missing for the next one; then exit
  --explain CODE       what a diagnostic code means and how to fix it (e.g. E202, W514), with its spec v31 name
  --list-codes         every diagnostic code with its spec v31 name
  --upgrade-v24 DIR    convert source written for spec v24 to v31 (MOV into MAIN_CSR_DATA_BUF, EXEC_CSR WRITE_BUF): the inputs
                       (.asm files, or one .acproj and the files it names) are written to DIR with the same relative paths --
                       the originals are not touched -- then assembled. Every changed line gets a mark: [V31-AUTO] mechanical,
                       [V31-CHECK] confirm, [V31-TODO] not converted. DIR/V24_UPGRADE_REPORT.txt lists them; docs/V24_UPGRADE.md
                       explains the rules. Exit status 0: converted and assembles; 1: TODO marks or assembly errors remain
  -h, --help           this text
Always writes PREFIX.main.bin / PREFIX.peri.bin (the LOGICAL images: code, descriptor tables, const pool / DeviceMap; no ImageLayout inside)
and PREFIX.main.layout.json / PREFIX.peri.layout.json (the six ImageLayout offsets, delivered to the sideband latches). A .bin is meaningless
without its layout.json: keep them together.
--artifacts adds: PREFIX.sram.hex (the 32-bit words of the one shared program SRAM), PREFIX.boot.json (boot load plan), PREFIX.memory.json
(placement proof), PREFIX.sections.json, PREFIX.descriptors.json, PREFIX.services.json, PREFIX.events.json, PREFIX.validation.json,
PREFIX.manifest.json.
--params / --param / --fetch-time make asmc count as AssemblyCoreIDE and the simulator do: the parameters of the cycle model (latency.*,
clock.*_hz) replace the profile's numbers, and the WCET adds what the decoders spend FETCHING each instruction (fetch.source: the I2C EEPROM by
default, the program SRAM with frontend, nothing with sram or fetch.read_mode = instant). Waiting for the other sequencer is not counted.
Without them the WCET is the execution alone, as before. The images never depend on them. `asmsim --list-params` lists the parameters.
--eeprom adds what is burned into the I2C EEPROM the decoders fetch from: PREFIX.eeprom.bin (the image), PREFIX.eeprom.hex (Intel HEX for a
programmer), PREFIX.eeprom.json (where each of the six regions starts; asmsim --eeprom and asmdis --eeprom read it) and PREFIX.eeprom.sym (the
names: labels, CSRs, services, devices -- asmdis --eeprom gives them back to the disassembly). The addresses are the
profile's eeprom_*_addr.   Exit status: 0 ok, 1 assembly errors, 2 usage / I/O error.
```

| 選項 | 說明 |
|---|---|
| `-o PREFIX` | 輸出檔名前綴；預設是第一個輸入檔去掉副檔名 |
| `--call-model M` | `inline`（預設）或 `softret`：硬體沒有的 CALL／RET 怎麼翻譯 |
| `--profile FILE` | 目標 profile（表格深度、延遲、softret 位置），預設 `profiles/default.profile` |
| `-I DIR` | include 搜尋資料夾（也會找 include 它的檔案所在的資料夾）；可重複 |
| `--list` | 寫 `PREFIX.lst`：位址、位元組、週期（CYC）、解碼後的描述子 |
| `--map` | 寫 `PREFIX.map`：區段、表格用量、程序、符號、WCET |
| `--summary` | 印出建置摘要：映像／程式碼／SRAM／EEPROM 大小、每個表格對上限（≥90% 與 OVER 會標示）、WCET、呼叫模型、就緒等級（建置失敗時也印） |
| `--dbg` | 寫 `PREFIX.dbg.json`：給模擬器與 IDE 的除錯資訊 |
| `--hex` | 寫邏輯映像的 Intel HEX：`PREFIX.main.hex`／`PREFIX.peri.hex` |
| `--artifacts` | 寫 v31 整組輸出：`sram.hex`、`boot.json`、`memory.json`、`sections.json`、`descriptors.json`、`services.json`、`events.json`、`validation.json`、`manifest.json` |
| `--wcet A:B` | Main 標籤 A 到 B 的最壞週期數；可重複 |
| `--params FILE` | `.simparams` 硬體參數：用在週期數與 WCET |
| `--param KEY=VALUE` | 一個硬體參數；可重複，比 `--params` 優先 |
| `--fetch-time` | 用參數的初始值把取指時間算進 WCET（給了 `--params`／`--param` 就自動開） |
| `--pad-tables` | 每個描述子表都補到 profile 的深度 |
| `--werror` | 有警告就算建置失敗 |
| `--dataflow M` | 資料流檢查：`off`、`warn`（預設）、`error` |
| `--no-warn CODE` | 不顯示某個警告碼；可重複 |
| `--eeprom` | 另外寫 EEPROM 燒錄檔：`PREFIX.eeprom.bin`、`.eeprom.hex`、`.eeprom.json`（六個區域的位置）、`.eeprom.sym`（名稱） |
| `--print-profile` | 印出實際使用的 profile 後結束 |
| `--profile-gaps` | 列出 profile 還沒確認的（規劃值）項目後結束 |
| `--readiness` | 就緒等級（L0 結構／L1 二進位核准／L2 時序核准）、允許做什麼、缺什麼，然後結束 |
| `--explain CODE` | 某個診斷碼的意思與修法（含 v31 名稱） |
| `--list-codes` | 列出全部診斷碼 |
| `--upgrade-v24 DIR` | 把 v24 寫法轉成 v31，寫到 DIR（原檔不動），然後組譯；每一行改動都有標記 |
| `-h`, `--help` | 說明 |

一定會寫的檔案：`PREFIX.main.bin`／`PREFIX.peri.bin`（邏輯映像）與 `PREFIX.main.layout.json`／`PREFIX.peri.layout.json`（六個 ImageLayout 偏移）。**`.bin` 沒有它的 `layout.json` 就無法解讀，兩個要放在一起。**

### 10.1.2 最基本的建置（範例 01）

<!-- check: run session=cli -->
```
$ asmc -I ../common hello.asm -o out/hello
Main: code 21 bytes, image 74 bytes -> out/hello.main.bin
$ ls out
hello.main.bin
hello.main.layout.json
```

只有 Main 程式，所以只有 `main` 兩個檔案。程式碼 21 位元組，加上描述子表與常數池共 74 位元組。

### 10.1.3 所有輸出一次產生

<!-- check: run session=cli -->
```
$ asmc -I ../common hello.asm -o out/hello --list --map --dbg --hex --eeprom --artifacts --wcet start:done
Main: code 21 bytes, image 74 bytes -> out/hello.main.bin
note: 10 profile group(s) are unconfirmed planning values, so the images and timing are planning-only (asmc --profile-gaps)
EEPROM: 74 bytes -> out/hello.eeprom.bin (main.code @0x0000 24, main.desc @0x0018 44, main.const @0x0044 6, peri.code @0x004A 0, peri.desc @0x004A 0, peri.devmap @0x004A 0)
WCET start:done: unbounded
the WCET is planning-only, not a guarantee: readiness is L0 structural (asmc --readiness says what is missing)
readiness: L0 structural (asmc --readiness)
$ ls out
hello.boot.json
hello.dbg.json
hello.descriptors.json
hello.eeprom.bin
hello.eeprom.hex
hello.eeprom.json
hello.eeprom.sym
hello.events.json
hello.lst
hello.main.bin
hello.main.hex
hello.main.layout.json
hello.manifest.json
hello.map
hello.memory.json
hello.sections.json
hello.services.json
hello.sram.hex
hello.validation.json
```

- `note: 10 profile group(s) are unconfirmed planning values`：預設 profile 有 10 組數字還是規劃值（`--profile-gaps` 列出）。
- `EEPROM: 74 bytes -> ... (main.code @0x0000 24, ...)`：燒錄檔六個區域各自的起點與長度。
- `WCET start:done: unbounded`：從 `start` 到 `done` 的路徑經過 `loop` 迴圈，組譯器無法得知迴圈的次數上限，所以說「無上界」（unbounded）。

清單檔 `hello.lst` 的開頭（CYC 欄＝執行週期，不含取指）：

<!-- check: run session=cli -->
```
$ sed -n 1,40p out/hello.lst
; ==== Main : code 21 bytes, image 74 bytes (call model: inline) ====
; PC    BYTES          CYC  SOURCE
0000  00 01           3  7     EXEC_CSR WRITE8 AE_CTRL, 0x01
0002  01 10           5  8     EXEC_CSR SET8   AE_CTRL, 0x10
0004  02 01           5  9     EXEC_CSR CLR8   AE_CTRL, 0x01
0006  80              3  10    MOV CONST(0, 2) -> MAIN_SCRATCHPAD[0..1]
0007  81              3  11    MOV CONST(1, 2) -> MAIN_SCRATCHPAD[2..3]
0008  82              3  12    MOV CONST(5, 2) -> MAIN_SCRATCHPAD[4..5]
0009  83              3  14    MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA
000A  84              3  15    MOV MAIN_SCRATCHPAD[2..3] -> ALU_OPB
000B  C0              1  16    ALU ADD unsigned
000C  85              3  17    MOV ALU_OUT[0..1] -> MAIN_SCRATCHPAD[0..1]
000D  83              3  18    MOV MAIN_SCRATCHPAD[0..1] -> ALU_OPA
000E  86              3  19    MOV MAIN_SCRATCHPAD[4..5] -> ALU_OPB
000F  C1              1  20    ALU CMP.EQ unsigned
0010  40              1  21    BR.COND ALU_CMP_TRUE, finish
0011  41              1  22    JMP loop
0012  20 20           6  24    EXEC_CSR WRITE_SP GYRO_X_CORR_L, len=2, ptr=0
0014  42              1  26    JMP done

; ---- tables ----
; MainMoveDesc_32b @0018 (7 x 4 bytes)
;   [0] 70000001  MAIN_CONST_POOL[0..1] -> MAIN_SCRATCHPAD[0..1]
;   [1] 70020201  MAIN_CONST_POOL[2..3] -> MAIN_SCRATCHPAD[2..3]
...
```

### 10.1.4 呼叫模型與 WCET（範例 03）

<!-- check: run session=cli -->
```
$ cd ../03_call_models
$ asmc -I ../common call_models.asm -o out/inline --wcet start:done
Main: code 13 bytes, image 20 bytes -> out/inline.main.bin
WCET start:done: 18 cycles
WCET one_pass: 18 cycles
the WCET is planning-only, not a guarantee: readiness is L0 structural (asmc --readiness says what is missing)
$ asmc -I ../common call_models.asm -o out/softret --call-model softret --wcet start:done
Main: code 27 bytes, image 79 bytes -> out/softret.main.bin
WCET start:done: 92 cycles
WCET one_pass: 92 cycles
the WCET is planning-only, not a guarantee: readiness is L0 structural (asmc --readiness says what is missing)
```

inline：程式碼 13 位元組、18 週期；softret：程式碼 27 位元組、92 週期。這個範例的程序很短，所以 inline 展開後反而比較小；softret 每個呼叫點與 RET 都要多幾條指令（RET 要比對返回編號），程序越長、呼叫越多，softret 省下的空間才越明顯。

### 10.1.5 用硬體參數算 WCET（範例 14）

<!-- check: run session=cli -->
```
$ cd ../14_main_peri_sim
$ asmc main_peri.asm -I ../common -o out/mp
Main: code 31 bytes, image 106 bytes -> out/mp.main.bin
Peri: code 16 bytes, image 33 bytes -> out/mp.peri.bin
WCET commit_write: 6 cycles
the WCET is planning-only, not a guarantee: readiness is L0 structural (asmc --readiness says what is missing)
$ asmc main_peri.asm -I ../common --params main_peri.simparams -o out/mp
Main: code 31 bytes, image 106 bytes -> out/mp.main.bin
Peri: code 16 bytes, image 33 bytes -> out/mp.peri.bin
WCET commit_write: 7300 cycles (6 executing + 7294 fetching the instructions)
the WCET is planning-only, not a guarantee: readiness is L0 structural (asmc --readiness says what is missing)
fetch time counted as: I2C EEPROM, one read per region, 400000 Hz; waiting for the other sequencer (shared bus, arbiters) is not counted
$ asmc main_peri.asm -I ../common --params main_peri.simparams --param clock.i2c_hz=1000000 -o out/mp
Main: code 31 bytes, image 106 bytes -> out/mp.main.bin
Peri: code 16 bytes, image 33 bytes -> out/mp.peri.bin
WCET commit_write: 2926 cycles (6 executing + 2920 fetching the instructions)
the WCET is planning-only, not a guarantee: readiness is L0 structural (asmc --readiness says what is missing)
fetch time counted as: I2C EEPROM, one read per region, 1000000 Hz; waiting for the other sequencer (shared bus, arbiters) is not counted
```

`commit_write` 是範例原始碼裡的 `.wcet` 查詢。沒有參數只算執行（6 週期）；有參數就加上取指時間。邏輯映像與燒錄檔都不受參數影響。

### 10.1.6 警告的開關（範例 06）

<!-- check: run session=cli rc=0 -->
```
$ cd ../06_diagnostics
$ asmc -I ../common warnings.asm -o out/w 2>&1 | tail -1
31 warning(s)
$ asmc -I ../common warnings.asm -o out/w --no-warn W501 2>&1 | tail -1
26 warning(s)
$ asmc -I ../common warnings.asm -o out/w --dataflow off 2>&1 | tail -1
8 warning(s)
$ asmc -I ../common warnings.asm -o out/w --werror 2>&1 | tail -1
asmc: 0 error(s), 31 warning(s); nothing written
$ asmc -I ../common warnings.asm -o out/w --dataflow error 2>&1 | tail -1
asmc: 23 error(s), 8 warning(s); nothing written
```

（用 `2>&1 | tail -1` 只看最後一行；前面是逐條的警告，印在標準錯誤。）`--no-warn W501` 拿掉 5 個 W501；`--dataflow off` 只留下非資料流的 8 個；`--werror` 時 31 個警告都算錯誤、結束碼 1；`--dataflow error` 時 23 個資料流警告變成 E5xx 錯誤、結束碼 1。`--werror` 與 `--dataflow error` 時**什麼檔案都不寫**。

### 10.1.7 診斷碼說明、就緒等級、profile

<!-- check: run session=cli -->
```
$ asmc --explain W514
W514: A big-endian (high byte first) 2-byte sensor value goes into the little-endian ALU without a byte swap.
  spec v31 name: E_SENSOR_BYTE_ORDER
  how to fix: Swap through the scratchpad with two 1-byte MOVs, then MOV the swapped pair into ALU_OPA/ALU_OPB.
$ asmc --list-codes | head -8
E101                               Unknown instruction or directive.
E102                               The operands are malformed.
E103                               Bad expression, or a symbol is not defined.
E104                               A symbol, label or event id is defined twice.
E105                               A directive is in the wrong place (e.g. an instruction before .main/.peri, .org, nested .proc).
E106                               .include failed.
E201  E_DESCRIPTOR_INDEX           A number is out of range for its field.
E202  E_MOV_REGION_OR_RANGE        Illegal MOV: wrong region direction, out-of-range bytes, overlapping same-region copy, or a constant not going to the scratchpad (E_CONST_DEST).
$ asmc --list-codes | wc -l
51
$ asmc --readiness
readiness: L0 structural
  you may:      check the program (syntax, fields, ranges, data flow), look at the layout, simulate and compare alternatives
  do not claim: that the image boots or runs correctly on the hardware, or that any cycle count is a guarantee

  missing for L1 binary-approved:
    [profile] pc_width -- Program counter and code size
...
```

全部 51 個碼的說明整理在第 11 章 11.2。

### 10.1.8 從規格 v24 升級（`--upgrade-v24`）

舊寫法的程式（v24：`MOV … -> MAIN_CSR_DATA_BUF`、`EXEC_CSR WRITE_BUF`）可以自動轉換。轉換結果寫到另一個資料夾，原檔不動。下例在 `~/ac_work/v24/` 建立 `old.asm`（v24 寫法）：

<!-- check: write file=old.asm session=cli cd=sample/v24 text='.include "defs.inc"\n.main\nstart:\n    MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]\n    MOV MAIN_SCRATCHPAD[0..1] -> MAIN_CSR_DATA_BUF[0..1]\n    EXEC_CSR WRITE_BUF GYRO_X_CORR_L, len=2, ptr=0\ndone:\n    JMP done' -->
<!-- check: run session=cli cd=sample/v24 -->
```
$ cat old.asm
.include "defs.inc"
.main
start:
    MOV CONST(5, 2) -> MAIN_SCRATCHPAD[0..1]
    MOV MAIN_SCRATCHPAD[0..1] -> MAIN_CSR_DATA_BUF[0..1]
    EXEC_CSR WRITE_BUF GYRO_X_CORR_L, len=2, ptr=0
done:
    JMP done
$ asmc -I ../common --upgrade-v24 up old.asm
v24 -> v31 upgrade of ~/ac_work/v24 (2026-12-14) into ~/ac_work/v24/up

Marks: 0 AUTO (a glance is enough), 2 CHECK (confirm, then delete the mark), 0 TODO (not converted - fix by hand; the file does not assemble until then).
Rules U01..U06: docs/V24_UPGRADE.md.

csrbuf bytes moved to the scratchpad:
  MAIN_CSR_DATA_BUF[0..1] -> MAIN_SCRATCHPAD[2..3]

~/ac_work/v24/old.asm   (line = in the upgraded file; was = in the original)
  line 20 (was 5)  [V31-CHECK U01]  v31 5.1: a MOV cannot write MAIN_CSR_DATA_BUF; ...
      v24 was: MOV MAIN_SCRATCHPAD[0..1] -> MAIN_CSR_DATA_BUF[0..1]
  line 25 (was 6)  [V31-CHECK U02]  v31 4.3: WRITE_BUF is now WRITE_SP and sends MAIN_SCRATCHPAD[2..3] ...
      v24 was: EXEC_CSR WRITE_BUF GYRO_X_CORR_L, len=2, ptr=0

Assembling the upgraded files: OK (0 error(s), 0 warning(s))
```

（輸出裡的絕對路徑在這裡寫成 `~/ac_work`；兩行很長的說明以 `...` 截斷。）轉換後的 `up/old.asm` 第 24～25 行變成：

```
    MOV MAIN_SCRATCHPAD[0..1] -> MAIN_SCRATCHPAD[2..3]
    ...（標記註解）
    EXEC_CSR WRITE_SP GYRO_X_CORR_L, len=2, ptr=2
```

`up/V24_UPGRADE_REPORT.txt` 列出所有標記。`[V31-CHECK]` 確認後把標記刪掉；`[V31-TODO]` 必須手改。**一定要加 `-I`**：少了 include 路徑，工具讀不到 `defs.inc`，轉換結果無法組譯（第 11 章）。

---

## 10.2 asmsim（模擬器）

### 10.2.1 全部選項（`asmsim --help`）

<!-- check: run session=cli cmd="asmsim --help" -->
```
usage: asmsim [options] file.asm [more.asm ...]
       asmsim [options] --eeprom PREFIX.eeprom.bin [file.asm ...]
  --eeprom FILE        run what is burned into the EEPROM (asmc --eeprom): the decoders fetch every instruction from these bytes. With
                       the source too, the source only names things (labels, lines); without it, the binary alone is run
  --eeprom-map FILE    the map of the EEPROM image (default: PREFIX.eeprom.json next to it)
  --verify-eeprom FILE check a burned EEPROM image against the program (no run): every byte of the six regions, then every
                       instruction as the decoders read it; exit status 1 if anything differs. Its map (FILE's .json) is checked too
  --env FILE           environment file (CSR behaviours, I2C devices, video timing; docs/SIM.md)
  --scenario FILE      run a scenario script instead of a plain run
  --cycles N           plain run: stop after N cycles (default 1000000)
  --until EXPR         plain run: stop when EXPR becomes true, e.g. "csr[0x120] == 10"
  --call-model M       inline (default) | softret
  --profile FILE       target profile (latencies, table depths)
  --params FILE        hardware parameters (a [params] section: key = value; docs/SIM_VISUAL_DESIGN.md)
  --param KEY=VALUE    one hardware parameter, e.g. main.fetch_cycles=1 (repeatable; wins over --params and the environment file)
  --list-params        every hardware parameter with its group, unit, initial value, range and how to measure it
  --dataflow M         off | warn (default) | error   the assembler's data-flow check
  --no-warn CODE       drop a warning code, e.g. W502 (repeatable)
  -I DIR               include directory
  --trace FILE         instruction trace of both domains (text)
  --events FILE        every event as CSV
  --vcd FILE           value-change dump (GTKWave)
  --record FILE        write every transaction the I2C devices answered to a recording (.rec, docs/SIM.md 4e)
  --replay DEV=FILE    device DEV answers from a recording instead of its model (repeatable; the file's lines for DEV, in order)
  --replay-mismatch M  stop (default) | virtual   when the program sends a transaction the recording does not have next: stop
                       (exit status 3), or go on with the device's own model from its initial state (a note says so)
  --dump               print the final state
  --decoded            print what the decoders make of the program they fetch (EEPROM address, bytes, instruction, fetch cycles, source);
                       a line that is not what the assembler produced is marked !!
Exit status: 0 ok, 1 assembly error / failed scenario / fault, 2 usage or I/O error, 3 a replayed device got a transaction its recording
does not have (--replay-mismatch stop).
```

| 選項 | 說明 |
|---|---|
| `--eeprom FILE` | 執行燒錄檔：解碼器從這些位元組取每一道指令。同時給原始碼時，原始碼只提供名稱（標籤、行號） |
| `--eeprom-map FILE` | 燒錄檔的對照表；預設是旁邊的 `PREFIX.eeprom.json` |
| `--verify-eeprom FILE` | 不執行，只把燒錄檔和程式比對：六個區域的每個位元組，再比對解碼器讀到的每道指令；有不同結束碼 1 |
| `--env FILE` | 環境檔：CSR 行為、I2C 裝置、影像時序 |
| `--scenario FILE` | 執行情境腳本（下中斷點、執行、檢查） |
| `--cycles N` | 一般執行最多 N 週期（預設 1000000） |
| `--until EXPR` | 一般執行到條件成立，例如 `"csr[0x120] == 10"` |
| `--call-model M` | `inline`（預設）或 `softret` |
| `--profile FILE` | 目標 profile |
| `--params FILE` | 硬體參數檔（`.simparams`） |
| `--param KEY=VALUE` | 一個硬體參數；可重複；比 `--params` 與環境檔優先 |
| `--list-params` | 列出全部參數：群組、單位、初始值、範圍、量測方法 |
| `--dataflow M`、`--no-warn CODE` | 同 `asmc` |
| `-I DIR` | include 資料夾 |
| `--trace FILE` | 兩個定序器的指令追蹤（文字） |
| `--events FILE` | 所有事件（CSV） |
| `--vcd FILE` | 波形檔（GTKWave） |
| `--record FILE` | 把 I2C 裝置回答過的每筆交易寫成錄製檔（`.rec`） |
| `--replay DEV=FILE` | 裝置 DEV 改由錄製檔依序回答；可重複 |
| `--replay-mismatch M` | 程式送出的交易和錄製的下一筆不同時：`stop`（預設，結束碼 3）或 `virtual`（改用裝置自己的模型繼續） |
| `--dump` | 結束時印出完整狀態 |
| `--decoded` | 印出解碼器從燒錄檔解出的每道指令（位址、位元組、指令、取指週期、原始碼）；和組譯器產生的不同時標 `!!` |

結束碼：0 正常、1 組譯錯誤／情境腳本失敗／fault、2 用法或檔案錯誤、3 重播的裝置收到錄製裡沒有的交易。

### 10.2.2 一般執行（範例 01）

<!-- check: run session=cli -->
```
$ cd ../01_hello_csr
$ asmsim -I ../common hello.asm
stopped: idle at cycle 389165 - both domains halted or faulted
$ asmsim -I ../common hello.asm --cycles 100000
stopped: cycle limit at cycle 100000
$ asmsim -I ../common hello.asm --until 'csr[0x120] == 5'
stopped: condition at cycle 382472 - until csr[0x120] == 5
```

- 不給 `--cycles` 時最多跑 100 萬週期；兩個定序器都停機（或 fault）就提早結束（`idle`）。
- `--until` 的條件和情境腳本、IDE「執行到運算式成立」的寫法相同。

### 10.2.3 改參數、看最終狀態

<!-- check: run session=cli -->
```
$ asmsim -I ../common hello.asm --param fetch.read_mode=instant --dump
stopped: idle at cycle 122 - both domains halted or faulted
cycle: 122
main.pc: 0x0014
main.state: halted  instructions=52
main.scratch:  05 00 01 00 05 00 00 00 00 00 00 00 00 00 00 00 
                 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 
...
main.alu: opa=0x0005 opb=0x0005 out=0x00000005
main.flags: cmp=1 zero=0 neg=0 carry=0 borrow=0 ovs=0 ov16=0
...
signal alu.cmp_true: 1
...
csr[0x10]: 16
csr[0x120]: 5
csr[0x121]: 0
pending events: 0
```

`csr[0x10]: 16`＝AE_CTRL 最後是 0x10（WRITE8 0x01、SET8 0x10、CLR8 0x01）；`csr[0x120]: 5`＝計數器的結果。更多參數的實測見第 7 章 7.15。

### 10.2.4 看解碼器實際讀到什麼（`--decoded`）

<!-- check: run session=cli -->
```
$ asmsim -I ../common hello.asm --decoded | head -8
stopped: idle at cycle 389165 - both domains halted or faulted
Main (decoded from the EEPROM; the number is the cycles of reading it over the I2C bus):
     000  @0000  00 01     EXEC_CSR WRITE8 0x010, 0x01                       7294  ; EXEC_CSR WRITE8 AE_CTRL, 0x01
     002  @0002  01 10     EXEC_CSR SET8 0x010, 0x10                         7294  ; EXEC_CSR SET8   AE_CTRL, 0x10
     004  @0004  02 01     EXEC_CSR CLR8 0x010, 0x01                         7294  ; EXEC_CSR CLR8   AE_CTRL, 0x01
     006  @0006  80        MOV MAIN_CONST_POOL[0..1] -> MAIN_SCRATCHPAD[0..1]   ; const 00 00   11549  ; MOV CONST(0, 2) -> MAIN_SCRATCHPAD[0..1]
     007  @0007  81        MOV MAIN_CONST_POOL[2..3] -> MAIN_SCRATCHPAD[2..3]   ; const 01 00   11549  ; MOV CONST(1, 2) -> MAIN_SCRATCHPAD[2..3]
     008  @0008  82        MOV MAIN_CONST_POOL[4..5] -> MAIN_SCRATCHPAD[4..5]   ; const 05 00   11549  ; MOV CONST(5, 2) -> MAIN_SCRATCHPAD[4..5]
$ asmsim -I ../common hello.asm --decoded | tail -3
     012  @0012  20 20     EXEC_CSR WRITE_SP 0x120, len=2, ptr=0             7294  ; EXEC_CSR WRITE_SP GYRO_X_CORR_L, len=2, ptr=0
     014  @0014  42        JMP done                                          6687  ; JMP done
0 instruction(s) differ from what the assembler produced; problems in the bytes: A 0, B 0
```

每一行最後的數字是經 I2C 讀這道指令（程式碼、描述子、常數）的週期數。最後一行 `0 instruction(s) differ` 表示燒錄檔和組譯結果一致。有差異的例子見第 11 章（範例 16）。

### 10.2.5 情境腳本（範例 02）

<!-- check: run session=cli -->
```
$ cd ../02_imu_gyro
$ asmsim -I ../common imu_gyro.asm --env imu_env.cfg --scenario imu_gyro.scn
     breakpoint 1 at peri:read_data (pc 19)
     stop: breakpoint at cycle 538584 (Peri breakpoint at pc 19)
ok   line 5: stop reason is breakpoint (was breakpoint)
ok   line 6: Peri pc is read_data (was 19)
     stop: condition at cycle 564115 (until slot.valid)
ok   line 9: the result is SID_IMU_GYRO_RAW
ok   line 10: gyro X raw = 10, high byte first (the order on the bus)
ok   line 11: poll.ready == 1
     stop: condition at cycle 796927 (until csr[0x120] == 10)
ok   line 13: corrected X committed to the CSR
ok   line 14: peri.error == 0
     elapsed cycles checked next
ok   line 16: I2C time dominates: every instruction is read from the I2C EEPROM first (fetch.read_mode = sequential), then the sensor transfers (spec 14.4)
scenario: PASS (8 checks, 0 failures)
```

`ok` 是通過的檢查，`FAIL` 是失敗（結束碼 1）；`stop:` 行說明每次停在哪裡、為什麼。

### 10.2.6 追蹤、事件、波形

<!-- check: run session=cli -->
```
$ asmsim -I ../common imu_gyro.asm --env imu_env.cfg --cycles 200000 --trace out/run.trace --events out/run.csv --vcd out/run.vcd
stopped: cycle limit at cycle 200000
$ head -5 out/run.trace
[        0] M   bus eeprom.fetch 6687 cycles (80, 1)
[        0] P   stall i2c
[     6687] M 0000  BR.COND PERI_RESULT_VALID, dispatch
[     6687] P   bus eeprom.fetch 7294 cycles (80, 1)
[     6688] M   stall i2c
$ head -4 out/run.csv
cycle,domain,type,pc,what,text,a,b,c
0,main,bus,0,"eeprom.fetch","6687 cycles",80,1,3
0,peri,stall,0,"i2c","",6687,0,0
6687,main,issue,0,"BR.COND PERI_RESULT_VALID, dispatch","",1,0,0
$ head -6 out/run.vcd
$date asmcore $end
$version AssemblyCore simulator $end
$timescale 1 ns $end
$scope module sim $end
$var wire 32 ! main_pc $end
$var wire 32 " peri_pc $end
```

- `.trace`：`[週期] M/P 位址 指令`；`bus eeprom.fetch 6687 cycles` 是取指的匯流排交易，`stall i2c` 是在等 I2C 匯流排（另一邊正在用）。
- `.csv`：欄位 `cycle,domain,type,pc,what,text,a,b,c`，可以用試算表開。
- `.vcd`：用 GTKWave 開，看 `main_pc`、`peri_pc` 與各訊號。

### 10.2.7 燒錄檔：執行、比對

<!-- check: run session=cli rc=0 -->
```
$ cd ../15_eeprom_images
$ asmsim ../14_main_peri_sim/main_peri.asm -I ../common --verify-eeprom good.eeprom.bin
EEPROM image good.eeprom.bin (139 bytes) against ../14_main_peri_sim/main_peri.asm:
OK: 139 byte(s) compared, 0 differ, 0 instruction(s) differ
$ asmsim ../14_main_peri_sim/main_peri.asm -I ../common --verify-eeprom bad_constant.eeprom.bin
EEPROM image bad_constant.eeprom.bin (139 bytes) against ../14_main_peri_sim/main_peri.asm:
  main.const   @0066  expected 00, burned 05
  Main 00C @000C: decodes to  MOV MAIN_CONST_POOL[0..1] -> MAIN_SCRATCHPAD[16..17]   ; const 05 00
               should be   MOV MAIN_CONST_POOL[0..1] -> MAIN_SCRATCHPAD[16..17]   ; const 00 00   ; MOV MAIN_CONST_POOL[@GYRO_BIAS] -> MAIN_SCRATCHPAD[16..17]
MISMATCH: 139 byte(s) compared, 1 differ, 1 instruction(s) differ
$ asmsim --eeprom good.eeprom.bin --cycles 100000
stopped: cycle limit at cycle 100000
$ asmsim --eeprom good.eeprom.bin --env ../14_main_peri_sim/main_peri_env.cfg --cycles 100000
../14_main_peri_sim/main_peri_env.cfg: line 15 [csr POLL_MASK]: no addr, and the program defines no .csr named 'POLL_MASK'
../14_main_peri_sim/main_peri_env.cfg: line 19 [csr POLL_CTRL]: no addr, and the program defines no .csr named 'POLL_CTRL'
../14_main_peri_sim/main_peri_env.cfg: line 24 [csr PERI_CTRL]: no addr, and the program defines no .csr named 'PERI_CTRL'
../14_main_peri_sim/main_peri_env.cfg: line 31 [csr PERI_TPER]: no addr, and the program defines no .csr named 'PERI_TPER'
../14_main_peri_sim/main_peri_env.cfg: line 36 [csr MAIN_TPER]: no addr, and the program defines no .csr named 'MAIN_TPER'
../14_main_peri_sim/main_peri_env.cfg: line 41 [csr MAIN_CTRL]: no addr, and the program defines no .csr named 'MAIN_CTRL'
$ asmsim ../14_main_peri_sim/main_peri.asm -I ../common --eeprom good.eeprom.bin --env ../14_main_peri_sim/main_peri_env.cfg --params ../14_main_peri_sim/main_peri.simparams --scenario ../14_main_peri_sim/main_peri.scn
     stop: condition at cycle 111854 (until slot.valid)
ok   line 3: Peri published SID_IMU_GYRO_RAW
ok   line 4: gyro X raw = 10, high byte first
     stop: condition at cycle 458953 (until csr[0x120] == 10)
ok   line 6: Main committed the corrected X to the CSR
ok   line 7: peri.error == 0
scenario: PASS (4 checks, 0 failures)
```

- `--verify-eeprom`：好的燒錄檔 `OK`；`bad_constant` 只改了常數池的一個位元組（語法上完全合法），比對時找出 `expected 00, burned 05`，結束碼 1。
- `--eeprom` 只給燒錄檔、不給原始碼也能執行；但**環境檔用名稱指定 CSR 時，必須連原始碼一起給**（燒錄檔裡沒有名稱），否則像上面那樣出錯、結束碼 1。最後一個指令就是正確的用法：結果和直接執行原始碼完全一樣（111854／458953）。

### 10.2.8 錄製與重播（範例 25）

<!-- check: run session=cli -->
```
$ cd ../25_replay_mpu6050
$ asmsim board.gen.inc replay_mpu6050.asm --env board.gen.env.cfg --params replay_mpu6050.simparams --scenario replay_mpu6050.scn --replay mpu6050=mpu6050_bench.rec
     stop: condition at cycle 104561 (until slot.valid)
ok   line 4: first WHO_AM_I (SID_WHO_AM_I)
ok   line 5: the recorded MPU6050 answered 0x68
     stop: condition at cycle 201823 (until !slot.valid)
     stop: condition at cycle 482665 (until slot.valid)
ok   line 8: then the gyroscope (SID_GYRO_RAW)
ok   line 9: gyro X = 525 counts (4.0 dps), as recorded
ok   line 10: gyro Y = -130 counts (-0.99 dps)
ok   line 11: gyro Z = 65 counts (0.50 dps)
     stop: condition at cycle 638898 (until !slot.valid)
     stop: condition at cycle 900277 (until slot.valid)
ok   line 14: and again
ok   line 15: the second recorded sample (X 570, Y -176, Z -32)
     stop: condition at cycle 1056510 (until !slot.valid)
     stop: cycle_limit at cycle 1206510
ok   line 18: Main wrote gyro X little-endian to GYRO_X_RAW
ok   line 19: Main wrote WHO_AM_I to IMU_WHO_AM_I
ok   line 20: no result was dropped
ok   line 21: the ready bit came before the timeout
scenario: PASS (12 checks, 0 failures)
$ asmsim board.gen.inc replay_mpu6050.asm --env board.gen.env.cfg --params replay_mpu6050.simparams --cycles 2000000 --record out/my.rec
stopped: cycle limit at cycle 2000000
$ head -12 out/my.rec
# AssemblyCore recording (docs/SIM.md 4e): the transactions the I2C devices answered, in order.
# <cycle> <device> R|W <reg>/<addrLen> <len> ack|nack [bytes ...] [src=<what answered>]
#! version = 1
#! by = asmsim
#! program = replay_mpu6050.asm
#! device = mpu6050 addr=0x68 kind=virtual
39514 mpu6050 W 0x6B/1 1 ack 00 src=sim
65047 mpu6050 W 0x38/1 1 ack 01 src=sim
91187 mpu6050 R 0x75/1 1 ack 68 src=sim
426739 mpu6050 R 0x3A/1 1 ack 01 src=sim
469291 mpu6050 R 0x43/1 6 ack CF 4C 0F 19 00 1F src=sim
844351 mpu6050 R 0x3A/1 1 ack 01 src=sim
```

- `--replay mpu6050=mpu6050_bench.rec`：裝置 `mpu6050` 的每筆交易由錄製檔的下一筆回答；12 項檢查通過。
- `--record`：把這次執行裝置回答過的交易寫成錄製檔（`src=sim` 表示由模擬器的虛擬模組回答）。錄製檔可以再拿來 `--replay`。

### 10.2.9 參數錯誤

<!-- check: run session=cli rc=2 -->
```
$ cd ../01_hello_csr
$ asmsim -I ../common hello.asm --param latency.alu=-5
asmsim: --param latency.alu=-5: latency.alu: -5 is outside 0..100000
$ asmsim -I ../common hello.asm --param latency.foo=1
asmsim: --param latency.foo=1: unknown parameter 'latency.foo' (asmsim --list-params lists them)
$ asmsim -I ../common hello.asm --param fetch.source=flash
asmsim: --param fetch.source=flash: fetch.source: 'flash' is not one of eeprom | sram | frontend
```

參數錯誤時什麼都不執行，結束碼 2。`asmsim --list-params` 列出全部參數（每個參數三行：名稱與初始值、用途、量測方法）：

<!-- check: run session=cli -->
```
$ asmsim --list-params | head -12

Instruction latency
  latency.br_cond                = 1          ISA cycles           [0..100000]
      BR.COND, taken or not
      measure: N back-to-back BR.COND: total cycles / N
  latency.cascade                = 1          ISA cycles           [0..100000]
      CASCADE_BEGIN / CASCADE_END
      measure: a cascade of N parts: total cycles / (2N)
  latency.alu                    = 1          ISA cycles           [0..100000]
      ALU add / sub / compare / logic / shift
      measure: N back-to-back ALU operations: total cycles / N
  latency.mul                    = 2          ISA cycles           [0..100000]
```

---

## 10.3 asmdis（反組譯器）

### 10.3.1 全部選項（`asmdis --help`）

<!-- check: run session=cli cmd="asmdis --help" -->
```
usage: asmdis --main|--peri [options] image.bin
       asmdis --eeprom PREFIX.eeprom.bin [--check] [--strict] [-o FILE]     both domains of a burned EEPROM image, with its names
  --main | --peri      which domain the image belongs to (required)
  --layout FILE        the ImageLayout of the image (PREFIX.main.layout.json written by asmc). Default: image.layout.json next to
                       image.bin. Since spec v31 the layout is NOT inside the image, so it is required.
  --sram FILE          instead of image.bin: read the logical image back from the SRAM word file (PREFIX.sram.hex) through the
                       profile's image base word (an independent check of the word packing); needs --length
  --eeprom FILE        instead of image.bin: the EEPROM image asmc --eeprom wrote (PREFIX.eeprom.bin): the domain's code, descriptor
                       tables and const pool / DeviceMap are read from the regions of its map file (what the decoder fetches)
  --eeprom-map FILE    the map of the EEPROM image (default: PREFIX.eeprom.json next to it); holds the region addresses and the ImageLayout
  --eeprom-sym FILE    the names (default: PREFIX.eeprom.sym next to it, if there is one): labels, CSRs, services, devices
  --no-names           do not use the symbol file (L_xxxx labels and numbers)
  --strict             with --eeprom and --check: a warning (a data-flow rule, an unreachable instruction) fails the check too
  With --eeprom and no --main/--peri both domains are written as one source, and --check runs it through the assembler (every rule of
  the specification and the profile) and compares the image it makes with the burned one, region by region.
  --length N           logical image size in bytes (with --sram; default: the end of the last section of the layout file)
  --events FILE        PREFIX.events.json of asmc --artifacts: the event vectors of this domain become labels and '.vector' lines
  --profile FILE       the profile the image was assembled with (byte order, DeviceMap packing, ALU codes, SRAM image bases)
  --code-size N        exact size of the code in bytes (default: inferred, see docs/DISASM.md)
  --labels FILE        label names, one per line: <address> <name>   (e.g. 0x0004 handle_gyro)
  --label-prefix P     prefix of generated labels (default L_)
  --long-jumps         write unconditional branches as BR.COND ALWAYS / BR.ALWAYS instead of JMP
  --annotate           add address and raw bytes as comments
  --check              assemble the result again and compare it with the input image
  -o FILE              write the source to FILE (default: standard output)
Exit status: 0 ok, 1 the image could not be disassembled cleanly or --check found a difference, 2 usage / I/O error.
```

| 選項 | 說明 |
|---|---|
| `--main`／`--peri` | 邏輯映像屬於哪個定序器（用 `.bin` 時必填） |
| `--layout FILE` | 邏輯映像的 ImageLayout（`PREFIX.main.layout.json`）；預設是旁邊的 `image.layout.json`。v31 起 layout 不在邏輯映像內，所以一定要有 |
| `--sram FILE` | 改從 SRAM word 檔（`PREFIX.sram.hex`）讀回邏輯映像，獨立檢查 word 的打包 |
| `--eeprom FILE` | 改讀燒錄檔：依對照表的區域讀程式碼、描述子表、常數池／DeviceMap |
| `--eeprom-map FILE` | 燒錄檔對照表；預設旁邊的 `PREFIX.eeprom.json` |
| `--eeprom-sym FILE` | 名稱檔；預設旁邊的 `PREFIX.eeprom.sym` |
| `--no-names` | 不用名稱檔（標籤變成 `L_xxxx`、CSR 變成數字） |
| `--strict` | 和 `--eeprom --check` 一起用：有警告也算失敗 |
| `--length N` | 搭配 `--sram`：邏輯映像大小 |
| `--events FILE` | `PREFIX.events.json`：事件向量變成標籤與 `.vector` |
| `--profile FILE` | 組譯時用的 profile |
| `--code-size N` | 程式碼的確切大小 |
| `--labels FILE` | 標籤名稱檔：每行 `<位址> <名稱>` |
| `--label-prefix P` | 產生的標籤前綴（預設 `L_`） |
| `--long-jumps` | 無條件分支寫成 `BR.COND ALWAYS` 而不是 `JMP` |
| `--annotate` | 每行加上位址與原始位元組的註解 |
| `--check` | 把結果再組譯一次，和輸入比對 |
| `-o FILE` | 輸出檔；預設印到螢幕 |

### 10.3.2 反組譯邏輯映像（範例 01，用 10.1.3 的輸出）

<!-- check: run session=cli rc=2 -->
```
$ cd ../01_hello_csr
$ asmdis --main out/hello.main.bin --check --annotate -o out/back.asm
check: OK - the disassembly assembles to the identical 74-byte image
$ sed -n 1,8p out/back.asm
; asmcore disassembly: Main, 21 bytes of code
.main
.const __pool db 0x00, 0x00, 0x01, 0x00, 0x05, 0x00
    EXEC_CSR WRITE8 0x010, 0x01    ; 0000: 00 01
    EXEC_CSR SET8 0x010, 0x10    ; 0002: 01 10
    EXEC_CSR CLR8 0x010, 0x01    ; 0004: 02 01
    MOV MAIN_CONST_POOL[0..1] -> MAIN_SCRATCHPAD[0..1]    ; 0006: 80
    MOV MAIN_CONST_POOL[2..3] -> MAIN_SCRATCHPAD[2..3]    ; 0007: 81
$ asmdis --main --sram out/hello.sram.hex --check -o out/back2.asm out/hello.main.bin
check: OK - the disassembly assembles to the identical 74-byte image
$ asmdis --peri out/hello.main.bin --layout out/hello.main.layout.json
asmdis: out/hello.main.layout.json: the layout file is for the Main domain, not Peri
```

最後一個例子故意把 Main 的 layout 給 `--peri`：工具拒絕（結束碼 2）。

### 10.3.3 反組譯燒錄檔

<!-- check: run session=cli rc=1 -->
```
$ asmdis --eeprom out/hello.eeprom.bin --check -o out/back3.asm
check: OK - 0 decode error(s), 0 spec error(s), 0 warning(s), it assembles to the identical image
$ cd ../15_eeprom_images
$ asmdis --eeprom good.eeprom.bin --check -o good.asm
check: OK - 0 decode error(s), 0 spec error(s), 0 warning(s), it assembles to the identical image
$ head -12 good.asm
; disassembled from good.eeprom.bin, names from good.eeprom.sym
; names from the symbol file
.csr GYRO_X_CORR_L = 0x120
.csr PERI_CTRL = 0x302
.csr PERI_TPER = 0x310
.csr PERI_TPER_H = 0x311
.csr MAIN_TPER = 0x320
.csr MAIN_TPER_H = 0x321
.csr MAIN_CTRL = 0x322
.service SID_IMU_GYRO_RAW = 1
; asmcore disassembly: Main, 31 bytes of code
.main
$ asmdis --eeprom bad_runs_off_end.eeprom.bin --check -o bad.asm
spec error E303 line 47: Main code can run off its end: the last instruction must be an unconditional branch
check: FAILED - 0 decode error(s), 1 spec error(s), 0 warning(s), it does not assemble
$ asmdis --eeprom bad_reserved_bits.eeprom.bin --check -o bad.asm
decode error D201 Main pc 0 (line 15): MainBranchDesc reserved bits are not zero
spec warning W402 line 18: unreachable instruction 'MOV PERI_RESULT_META[0..1] -> ALU_OPA'
check: DIFFERENT - it assembles to another image: 50 byte(s) differ, the first in main.code at 0x0001
check: FAILED - 1 decode error(s), 0 spec error(s), 1 warning(s), it assembles to a DIFFERENT image
```

- `check: OK … it assembles to the identical image`：反組譯出來的程式能組回完全相同的燒錄檔。
- 燒錄檔壞掉時列出 `decode error D2xx`（解碼錯誤）與 `spec error Exxx`（違反規格），最後 `check: FAILED`，結束碼 1。各碼的意思見第 11 章。
- 名稱來自 `.eeprom.sym`；沒有它時標籤變成 `L_0000` 之類。

---

## 10.4 asmhw（硬體描述）

### 10.4.1 全部用法（`asmhw --help`）

<!-- check: run session=cli cmd="asmhw --help" -->
```
usage:
  asmhw gen    board.achw [-o PREFIX]          write the assembler definitions and the simulator environment; they go to the files named
                                               by include_file / env_file in the description, else board.gen.inc / board.gen.env.cfg
                                               (-o PREFIX writes PREFIX.inc / PREFIX.env.cfg instead; existing files are overwritten)
  asmhw check  board.achw                      validate; also runs the real assembler and simulator on the generated files
  asmhw import --inc defs.inc [--env env.cfg] -o board.achw    build a description from existing files (nothing is lost)
A hardware description is the single source of truth for CSRs (address, bit meanings), I2C devices, services and constants:
see docs/HARDWARE.md. Exit status: 0 ok, 1 the description has errors, 2 usage / I/O error.
```

| 子指令 | 說明 |
|---|---|
| `gen board.achw [-o PREFIX]` | 寫組譯器定義檔與模擬器環境檔。沒有 `-o` 時寫到描述裡 `include_file`／`env_file` 指定的檔案（沒指定則 `board.gen.inc`／`board.gen.env.cfg`）；**已存在的檔案會被覆蓋** |
| `check board.achw` | 驗證；也會用產生的檔案實際跑組譯器與模擬器 |
| `import --inc defs.inc [--env env.cfg] -o board.achw` | 從現有的定義檔與環境檔建立描述（不遺失內容） |

### 10.4.2 實際執行（範例 11）

<!-- check: run session=cli -->
```
$ cd ../11_hardware_designer
$ asmhw check board.achw
board.achw: ok
$ asmhw gen board.achw -o out/board
wrote out/board.inc and out/board.env.cfg
$ cmp out/board.inc board.gen.inc && cmp out/board.env.cfg board.gen.env.cfg && echo same
same
$ asmhw import --inc ../common/defs.inc --env ../02_imu_gyro/imu_env.cfg -o out/imported.achw
wrote out/imported.achw: 7 CSR(s), 1 device(s), 2 service(s), 0 constant(s)
```

- `gen -o out/board` 寫到 `out/`，和範例裡的 `board.gen.*` 逐位元組相同（`cmp` 沒有輸出、印出 `same`）。
- **小心 `import` 之後的 `gen`**：`import` 建立的描述，`include_file` 會指向你給的 `--inc` 檔案；之後不加 `-o` 執行 `gen`，就會**覆蓋**那個檔案（例如 `sample/common/defs.inc`）。要 `gen` 時請加 `-o`，或先在描述裡改掉 `include_file`／`env_file`。

---

## 10.5 asmblk（積木檔）

### 10.5.1 全部用法（`asmblk --help`）

<!-- check: run session=cli cmd="asmblk --help" -->
```
usage:
  asmblk import prog.asm [-o prog.acblk]      assembler text -> block file (a line the blocks do not cover is kept as a Raw block)
  asmblk gen    prog.acblk [-o prog.asm]      block file -> assembler text (default name: prog.generated.asm)
  asmblk check  prog.acblk | prog.asm         check the structure of a block file; for a .asm also assemble the text before and after
                                              the round trip and compare the images
  asmblk blocks                               list the blocks, by drawer, with their fields
Exit status: 0 ok, 1 problems found, 2 usage / I/O error.
```

### 10.5.2 實際執行（範例 12）

<!-- check: run session=cli -->
```
$ cd ../12_block_files
$ asmblk blocks | head -10
== INSTRUCTIONS (stack on each other) ==
CSR
  csr_write8               write CSR                   register value
  csr_set8                 set CSR bits                register mask
  csr_clr8                 clear CSR bits              register mask
  csr_read8                read CSR byte              [Main]  register into
  csr_write_sp             write CSR from scratchpad  [Main]  register bytes scratchpad byte
  csr_read_buf             read CSR bytes             [Main]  register bytes buffer byte
Control
  br_cond                  branch if                  [Main]  condition to event checkpoint
$ asmblk check hello.acblk
hello.acblk: warning block b26: 'AE_CTRL' is not defined (it may be defined in an included file or the hardware description)
hello.acblk: warning block b28: 'AE_CTRL' is not defined (it may be defined in an included file or the hardware description)
hello.acblk: warning block b30: 'AE_CTRL' is not defined (it may be defined in an included file or the hardware description)
hello.acblk: warning block b66: 'GYRO_X_CORR_L' is not defined (it may be defined in an included file or the hardware description)
hello.acblk: 68 block(s), structure ok
$ asmblk gen hello.acblk -o out/hello.asm
hello.acblk: warning block b26: 'AE_CTRL' is not defined (it may be defined in an included file or the hardware description)
hello.acblk: warning block b28: 'AE_CTRL' is not defined (it may be defined in an included file or the hardware description)
hello.acblk: warning block b30: 'AE_CTRL' is not defined (it may be defined in an included file or the hardware description)
hello.acblk: warning block b66: 'GYRO_X_CORR_L' is not defined (it may be defined in an included file or the hardware description)
wrote out/hello.asm
$ cmp out/hello.asm hello.generated.asm && echo same
same
$ asmblk import ../01_hello_csr/hello.asm -o out/hello.acblk
wrote out/hello.acblk: 26 line(s) -> 68 block(s)
$ asmblk check ../02_imu_gyro/imu_gyro.asm
...（22 行「is not defined」警告）
../02_imu_gyro/imu_gyro.asm: ok - the text before and after the round trip assemble to the same images
../02_imu_gyro/imu_gyro.asm: 144 block(s), structure ok
```

- 「`'AE_CTRL' is not defined`」這類警告：積木檔本身不讀 include 檔，名稱定義在 `defs.inc` 或硬體描述裡時就會這樣提醒，**不影響結果**（最後一行 `structure ok`）。
- `gen` 的結果和範例裡的 `hello.generated.asm` 完全相同。
- `check` 給 `.asm` 時，會把文字轉成積木再轉回文字，兩份都組譯並比對映像（`ok - the text before and after the round trip assemble to the same images`）。

---

## 10.6 acide_hwcheck（USB-I2C 轉接器驗證工具）

`acide_hwcheck` 不開 IDE 就能確認這台電腦看得到哪些 USB-I2C 轉接器、bus 上讀得到什麼，給第 6 章 6.6 的實機驗證用（步驟在 `docs/EDGE_HW_VERIFICATION.md`）。它在 Windows 發佈資料夾裡、IDE 執行檔旁邊（`acide_hwcheck.exe`，和廠商 DLL 放在一起）。**只有 Windows 版列得出轉接器**；Linux 版每種類型都列不出來（說明原因），可以用來確認指令本身。它只讀、不寫入任何專案檔案；輸出是英文。

### 10.6.1 全部用法（`acide_hwcheck --help`）

<!-- check: skip reason="acide_hwcheck is built next to the IDE, not with the five tools this checker runs; its listings depend on the adapters plugged in" -->
```
$ acide_hwcheck --help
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

| 指令 | 說明 | 驗證項目 |
|---|---|---|
| `list` | 每種連線類型一行：幾台（每台一行 `<標籤>  type=… index=… serial=…`，CH341 多 `no-nack`）、`none plugged in`，或 `cannot be listed -- <原因>`；最後一行 `total: …` | V-1 |
| `watch [--seconds N]` | 先列出目前的轉接器，之後每次插上或拔除印一行 `<時間>  plugged in   …`／`<時間>  pulled out   …`，N 秒後（預設 30）或按 Ctrl+C 結束 | V-2 |
| `scan --type T` | 掃描一台轉接器的位址 0x08～0x77：每個有回應的位址讀到的值、認得的 sensor，接著 `plan (dry run: nothing is written)` 列出 IDE 插上時會加入的連線與裝置（6.5）。`--serial`／`--index` 選哪一台（都不給：第一台），`--khz` 改速度（要是該類型的速度之一），`--project` 讓規劃考慮專案已有的裝置，`--sensors` 指定 sensor 定義資料夾（預設發佈資料夾的 `lib/sensors/`） | V-5、V-6、V-11 |
| `report` | 第 6 章 6.6 的報告。它不讀 IDE 的設定與綁定，也沒有掃描紀錄；要看那些，用 IDE 的 說明 > Adapter Diagnostics... | 附在紀錄表 |

共同選項：`--out FILE` 把輸出也寫到檔案；`--ch341-driver library|sdk` 選 CH341 走哪一套程式（同 IDE 設定 `live.ch341_driver`）。結束碼：**0 成功、2 用法錯誤、3 找不到指定的轉接器、4 掃描失敗或轉接器開不起來**（例如 IDE 正在除錯中使用它）。

### 10.6.2 常用的指令

在 Windows 的命令視窗（發佈資料夾已加進 PATH，10.0.1）；`<序號>` 換成 `list` 印出的序號：
<!-- check: skip reason="needs USB-I2C adapters (Windows build); not verified on hardware yet" -->
```
$ acide_hwcheck list
$ acide_hwcheck watch --seconds 60
$ acide_hwcheck scan --type ch347 --serial <序號> --project D:\ac_work\22_ch341_mpu6050\22_ch341_mpu6050.acproj
$ acide_hwcheck scan --type ch341 --index 0 --khz 100
$ acide_hwcheck report --out adapter_report.txt
```
（**未實機驗證**：本手冊撰寫時沒有接轉接器執行過，所以不附輸出；輸出的格式見 `docs/EDGE_HW_VERIFICATION.md` 第 2、3 節。）

---

## 10.7 本章指令的實測環境

2026-12-14，WSL（Linux）上自己建置的工具（10.0.1 的第三種方式）。所有指令都在 `sample` 的複製資料夾執行；範例本身沒有被修改。Windows 發佈資料夾裡的 `.exe` 是同一份原始碼建置的，輸出相同。

## 10.8 本章重點

- 先把工具放上 PATH（10.0.1），把 `sample` 複製一份再操作（10.0.2）；輸出資料夾不用先建（10.0.3）。Windows 上用 10.0.4 的對照表換掉 `cat`、`head` 這類 shell 指令。
- 結束碼：0 成功、1 內容有問題、2 用法或檔案讀寫錯誤；`asmsim` 的 3 是重播對不上。
- `asmc`：`-I ../common` 找 `defs.inc`；`--list`／`--map`／`--eeprom`／`--artifacts` 加寫輸出；`--wcet A:B` 與 `--params` 算最壞週期；`--explain 碼` 查診斷碼。`.bin` 一定要和它的 `layout.json` 放在一起。
- `asmsim`：`--cycles`／`--until` 決定跑多久，`--scenario` 跑情境腳本，`--trace`／`--events`／`--vcd` 留紀錄，`--eeprom` 執行燒錄檔、`--verify-eeprom` 和原始程式比對，`--record`／`--replay` 錄製與重播 I2C 裝置的回答。
- `asmdis --check`：反組譯並確認能組回同一份；燒錄檔語法沒錯但內容錯時，只有 `asmsim --verify-eeprom` 抓得到。
- `asmhw check／gen／import`：檢查硬體描述、產生定義檔與環境檔、從現有檔案建立描述。
- `asmblk check／gen`：檢查積木檔、產生 `.asm`。
- `acide_hwcheck list／watch／scan／report`：實機驗證前先確認轉接器與 bus（只讀，不寫專案檔案）；結果與報告附在 `docs/EDGE_HW_RECORD.md`。
- 出錯時看第 11 章：診斷碼（11.1～11.3）、fault 與燒錄檔（11.4）、命令列常見錯誤（11.5）。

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

- **症狀**：`asmsim --replay …` 停下，最後一行 `replay mismatch: 裝置: …`，結束碼 3。例如錄製用完了：`the recording has no more transactions (6 used); the program sent R 0x43/1 len 6`；或程式送的交易不同：`transaction 5 of the recording is R 0x43/1 len 6 (cycle 469291); the program sent R 0x43/1 len 4`（第 6 章 6.8.4 的兩個實例）。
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
- **原因**：沒接 CH341、驅動沒裝，或發佈資料夾裡的 `CH341DLLA64.DLL` 被刪掉（第 0 章 0.1.3）。
- **解法**：安裝驅動並接上轉接器；或選「改用虛擬 I2C 模組」繼續（卡片變琥珀色，標籤「虛擬（CH341 #0 失敗）」）。已經寫到真實 sensor 的設定不會帶過去。（本手冊撰寫時沒有接硬體實測（未確認）。）

### Windows：缺少 DLL、程式打不開

- **症狀**：在沒有安裝 Visual Studio 的電腦開 IDE 或工具，提示缺 `msvcp140.dll`、`vcruntime140.dll` 等。
- **原因**：只複製了 exe，或發佈資料夾少了 VC++ 執行階段（第 0 章 0.1.3：5 個 DLL 必須和 exe 在同一個資料夾）。
- **解法**：重新複製**整個**發佈資料夾（第 0 章 0.1.2）。

**開發用（需要 Python 3 與原始碼儲存庫）**：建置發佈資料夾的人可以在儲存庫根目錄執行 `python3 tools/check_dist.py`（只讀檔、不改任何東西）檢查發佈資料夾缺不缺 DLL。這個腳本不在發佈資料夾裡。

<!-- check: run repo excerpt rc=0 -->
```
$ python3 tools/check_dist.py
/mnt/d/swork/AssemblyCore/dist/msvc2026: 36 program(s) and DLL(s) read, 61 DLL name(s) imported
  in the folder: 11
  Windows:       50
OK       every DLL is in the folder or part of Windows
```

它也檢查 10 個轉接器廠商 DLL（第 0 章 0.1.3）都在，少一個就列為 MISSING。有缺 VC++ 執行階段的時候，`python3 tools/check_dist.py --fix` 會從本機 Visual Studio 的 redist 資料夾補上（本手冊撰寫時沒有缺，未實際執行 `--fix`）。

### 開發用：Windows 上自動化測試（offscreen）的畫面文字都是方框

只和在 Windows 上執行 IDE 自動化測試的開發者有關。

- **原因**：Qt 的 offscreen 平台在 Windows 上找不到字型。
- **解法**：設環境變數 `QT_QPA_FONTDIR` 指到 `%WINDIR%\Fonts`。在 cmd 裡要寫 `set "QT_QPA_PLATFORM=offscreen"`（引號包住整段），否則平台名稱會多一個空白（`offscreen `）、程式以結束碼 9 結束。

### Rocky Linux 8

- **症狀 1**：`ldd /usr/bin/assemblycore-ide` 說找不到 Qt 函式庫。**原因**：`ldd` 誤判（把捷徑的資料夾當成 `$ORIGIN`）；**實際執行正常**，不用處理。
- **症狀 2**：啟動失敗時 Qt 印出「xcb-cursor0 or libxcb-cursor0 is needed」。**原因**：這個提示不代表真的缺：Qt 只在系統路徑找，不看套件自帶的資料夾。請看前面真正的錯誤訊息。
- **症狀 3**：從 Ubuntu 等較新系統編出來的程式在 Rocky 8 上無法執行。**原因**：需要 glibc 2.38，Rocky 8 只有 2.28。**解法**：用 RPM 套件安裝（`sudo dnf install ./assemblycore-ide-2026.12.14-1.el8.x86_64.rpm`，不需要網路）。
- 未驗證：真正的 Rocky 8.10 桌面（實際開視窗、中文字型、輸入法）（未確認）。

# 附錄

## A. 快捷鍵

以下是 IDE 選單與編輯器實際使用的按鍵。標為「標準」的是 Qt 的標準按鍵，依平台而定：表中是 Windows 的值；Linux 上依桌面環境，可能不同。執行中的完整清單可以從 **說明 > 快捷鍵(K)** 開啟（三欄：選單、命令、快捷鍵）。

### A.1 主視窗

| 選單 | 命令 | 快捷鍵 |
|---|---|---|
| 檔案 | 新增專案(N)… | Ctrl+Shift+N |
| 檔案 | 開啟專案(P)… | Ctrl+Shift+O |
| 檔案 | 關閉專案(P) | Ctrl+Shift+W |
| 檔案 | 將目前檔案以積木顯示(B) | Ctrl+Alt+B |
| 檔案 | 開啟檔案(O)… | Ctrl+O（標準） |
| 檔案 | 新增檔案(F)… | Ctrl+N |
| 檔案 | 儲存(S) | Ctrl+S |
| 檔案 | 全部儲存(A) | Ctrl+Shift+S |
| 檔案 | 關閉分頁(C) | Ctrl+W |
| 檔案 | 結束(X) | Ctrl+Q |
| 編輯 | 復原(U)／重做(R) | Ctrl+Z／Ctrl+Y（標準） |
| 編輯 | 剪下／複製／貼上 | Ctrl+X／Ctrl+C／Ctrl+V（標準） |
| 編輯 | 尋找／取代(F) | Ctrl+F |
| 編輯 | 找下一個(N) | F3（標準） |
| 編輯 | 在專案中尋找(J)… | Ctrl+Shift+F |
| 編輯 | 跳到行(G)… | Ctrl+G |
| 編輯 | 切換註解(C) | Ctrl+/ |
| 編輯 | 複製此行(D) | Ctrl+D |
| 編輯 | 上移此行(U)／下移此行(N) | Alt+Up／Alt+Down |
| 編輯 | 跳到定義(D) | F12（或 Ctrl+點符號） |
| 編輯 | 尋找所有參照(R) | Shift+F12 |
| 編輯 | 重新命名符號(R)… | F2 |
| 建置 | 建置(B) | F7 |
| 除錯 | 開始除錯／繼續 | F5 |
| 除錯 | 暫停 | F6 |
| 除錯 | 停止 | Shift+F5 |
| 除錯 | 重新開始 | Ctrl+Shift+F5 |
| 除錯 | 單步進入 | F11 |
| 除錯 | 單步跳過 | F10 |
| 除錯 | 單步跳出 | Shift+F11 |
| 除錯 | 單步 Main | Ctrl+F11 |
| 除錯 | 單步 Peri | Ctrl+Shift+F11 |
| 除錯 | 執行到游標處 | Ctrl+F10 |
| 除錯 | 切換中斷點 | F9（或點行號欄） |
| 除錯 | 模擬器 | Ctrl+Shift+M |
| 除錯 | 快速參數... | Ctrl+Shift+P |
| 除錯 | 自動除錯 | Ctrl+Shift+D |
| 除錯 | 加快／減慢 | Ctrl+Alt+Up／Ctrl+Alt+Down |
| 工具 | 設定(S)... | Ctrl+, |
| 說明 | 指令速查(I) | F1 |

### A.2 組合語言編輯器

| 按鍵 | 作用 |
|---|---|
| Ctrl+Space | 叫出補完清單 |
| Tab | 插入空白到下一個 4 的倍數欄；有選取時整段縮排 |
| Shift+Tab | 取消縮排（最多 4 格） |
| Enter | 新行沿用縮排；在「標籤:」行後多縮 4 格 |
| Ctrl+點符號 | 跳到定義 |
| Esc | 關閉補完清單／尋找列 |

### A.3 積木編輯器

和第 4 章 4.13 是同一份清單。

| 按鍵 | 作用 |
|---|---|
| 雙擊／Enter／F2 | 編輯選取積木的欄位 |
| Tab／Shift+Tab | 編輯欄位時跳到下一個／上一個欄位 |
| Esc | 取消編輯、取消拖曳、關閉 Typeblock；沒有這些時取消選取 |
| 直接打字母等可見字元／Ctrl+Space | 開啟 Typeblock（打字新增積木）；清單中用 ↑／↓ 或 Tab 選，Enter 加入 |
| 方向鍵 | 在積木間移動選取 |
| 拖曳／Alt+拖曳 | 拖一塊積木和接在它下面的全部／只拖這一塊 |
| Ctrl+Z／Ctrl+Y（或 Ctrl+Shift+Z） | 復原／重做 |
| Ctrl+C／Ctrl+X／Ctrl+V | 複製／剪下／貼上 |
| Ctrl+D | 就地複製選取的積木 |
| Ctrl+A | 全選 |
| Delete | 刪除選取的積木 |
| Ctrl+E（或 Ctrl+/） | 停用／啟用選取的積木 |
| Ctrl+S | 儲存積木檔與它產生的 `.asm` |
| Ctrl+Alt+B | 把目前的 `.asm` 以積木顯示 |
| 滾輪 | 以游標為中心縮放 |
| Ctrl++（或 Ctrl+=）／Ctrl+-／Ctrl+0 | 放大／縮小／回到 100% |
| Shift+滾輪／Alt+滾輪 | 左右捲動／上下捲動 |
| 右鍵拖曳（空白處）、中鍵拖曳、空白鍵＋左鍵拖曳 | 平移畫布 |
| F5／Shift+F5 | 開始（繼續）除錯／停止 |
| Ctrl+F11／Ctrl+Shift+F11 | 單步 Main／單步 Peri |

## B. 檔案類型

| 副檔名 | 是什麼 | 誰寫的 |
|---|---|---|
| `.acproj` | 專案檔（純文字 `key = value`，第 2 章 2.3） | 精靈建立；IDE 修改 |
| `.asm` | 組合語言原始碼（開啟對話框也接受 `.s`） | 使用者 |
| `.inc` | 被 `.include` 的原始碼 | 使用者 |
| `.acblk` | 積木程式（會產生對應的 `.asm`） | 積木編輯器 |
| `.bak` | 把文字檔轉成積木時保留的原檔備份 | IDE |
| `.scn` | 情境腳本 | 使用者 |
| `.achw` | 硬體描述 | 硬體設計器 |
| `.simparams` | 模擬器硬體參數 | 模擬器頁 |
| `.profile`／`.ini` | 目標 profile（容量、表深、延遲） | 使用者 |
| `.cfg`（接手時也收 `.env`、`.ini`） | 模擬器環境檔（CSR 行為、I2C 裝置） | 使用者 |
| `.rec` | 模擬錄製檔 | 模擬器 |
| `.txt`／`.csv`／`.vcd` | 匯出的追蹤或事件 | 模擬器 |
| `PREFIX.main.bin`、`.peri.bin` | 每個 domain 的邏輯映像 | F7 |
| `PREFIX.main.layout.json`、`.peri.layout.json` | 映像的 ImageLayout | F7 |
| `PREFIX.main.hex`、`.peri.hex` | 邏輯映像的 Intel HEX | F7 |
| `PREFIX.eeprom.bin`／`.hex`／`.json`／`.sym` | EEPROM 燒錄檔、Intel HEX、區域對照、名稱表 | F7／EEPROM 工具 |
| `PREFIX.lst` | 組譯清單 | F7 |
| `PREFIX.map` | 區段、表格用量、符號、WCET | F7 |
| `PREFIX.dbg.json` | 除錯資訊 | F7 |
| `PREFIX.sram.hex`、`.boot.json`、`.memory.json`、`.sections.json`、`.descriptors.json`、`.services.json`、`.events.json`、`.validation.json`、`.manifest.json` | 規格 v31 產物 | F7 |
| `*.disasm.asm` | 反組譯另存的原始碼（預設檔名） | EEPROM 工具 |
| `V24_UPGRADE_REPORT.txt` | v24 升級報告 | 升級工具 |
| `.acide/drafts/` | 當機復原草稿（資料夾） | IDE |
| `settings.ini` | IDE 的使用者設定（第 0 章 0.5） | IDE |

## C. 名詞解釋

| 名詞 | 說明 |
|---|---|
| Main／Peri | 晶片裡的兩個 sequencer（定序器）。Main 處理運算與 CSR，Peri 負責週邊（I2C 感測器）讀取並發佈結果 |
| Decoder | 硬體中從 EEPROM 讀出並解碼指令的單元；模擬器預設也照這個方式取指令 |
| CSR | 控制／狀態暫存器，以 12 位元位址存取；程式用 `.csr 名稱 = 位址` 命名 |
| `MAIN_SCRATCHPAD`（scratch） | Main 的暫存區位元組；常數、ALU 結果都經過它 |
| `MAIN_CSR_DATA_BUF`（csrbuf） | CSR 讀取的緩衝區；v31 起 `MOV` 不能寫它 |
| `MAIN_CONST_POOL` | 常數池；`CONST(值, 長度)` 的值放在這裡，相同的常數只放一份 |
| ALU_OPA／ALU_OPB／ALU_OUT／ALU_STATUS | ALU 的兩個運算元、結果與狀態 |
| 結果槽（result slot） | Peri 發佈、Main 取用的資料交換位置 |
| 描述子（descriptor） | 指令的參數表格（MOV、分支、CSR、ALU 各一張）；opcode 只存索引 |
| ImageLayout | 邏輯映像中程式碼、描述子表、常數池等的六個偏移 |
| 邏輯映像 | 一個 domain 的程式碼＋描述子＋常數，`PREFIX.main.bin` |
| 燒錄檔（EEPROM 燒錄檔） | 六個區域按 profile 的位址放進 I2C EEPROM 的檔案（`PREFIX.eeprom.bin`）；介面有時也稱「EEPROM 映像」 |
| profile | 目標晶片的參數（容量、表深、延遲、EEPROM 位址）；未確認的值是規劃值 |
| 就緒等級（readiness） | L0 結構、L1 二進位核准、L2 時序核准；決定輸出能信任到什麼程度 |
| WCET | 最壞情況執行週期數，`.wcet` 或 `--wcet` 查詢；目前是規劃值 |
| 呼叫模型 | `CALL`／`RET` 的實作方式：`inline`（展開）或 `softret`（共用本體＋返回編號） |
| 資料流檢查 | 組譯時檢查值在讀之前是否已寫入（W501／W502 等） |
| 取指方式 | 模擬器取得指令的方式：每道指令從 I2C EEPROM 讀（預設），或開機時載入 SRAM（front end，規格 v31） |
| 背景建置／debounce | 停止打字一段時間（預設 300 ms）後自動建置，只更新畫面不寫檔 |
| 快速修正 | 對「只有一種最可能修法」的診斷，右鍵「修正 …」自動改正 |
| 自動除錯 | 一次找出並修正問題，再全速模擬找出執行時的問題 |
| 復原草稿 | 每隔一段時間保存未存檔的修改，當機後可找回 |
| `[V31-AUTO]`／`[V31-CHECK]`／`[V31-TODO]` | v24 升級工具在副本中留下的標註 |
| A／B 類問題 | 燒錄檔的 byte 不是合法編碼（A，紅）／合法但違反規格（B，橘） |
| DeviceMap | Peri 程式的 I2C 裝置表。每一項記一個裝置的 I2C 位址等資料，用 `.devmap` 宣告（或由硬體描述產生）；`EXEC_XFER dev=名稱` 用項目編號指定要讀寫哪個裝置。放在 Peri 的邏輯映像裡 |
| 服務（service） | Peri 發佈結果時附上的編號（service id，1～15），用 `.service 名稱 = 編號` 命名。`EXEC_PUB service=…` 發佈；Main 從結果槽取用時比對這個編號，就知道是哪一種資料 |
| 情境腳本（`.scn`） | 模擬器的自動檢查腳本：一行一個動作（下中斷點、執行到條件成立、`expect` 檢查數值），最後印出 PASS 或 FAIL。用命令列 `asmsim --scenario` 執行（`check_samples.py` 也會跑）；IDE 沒有執行情境腳本的按鈕 |
| ISA Top | IDE「模擬器」分頁上半的架構圖：把 Main、Peri 和它們共用的硬體畫成方塊與連線，除錯時每個方塊即時顯示模擬器裡的數值（第 7 章） |
| 環境檔（`.cfg`） | 告訴模擬器「晶片外面有什麼」的設定檔：每個 CSR 的行為、I2C 裝置與它們的模型、錯誤注入、`[sim]` 設定。組譯器不讀它。可以手寫，或由硬體描述產生（`board.gen.env.cfg`） |
| 硬體描述（`.achw`） | 一塊板子的完整描述：常數、CSR、I2C 裝置、sensor 定義、服務、模擬器環境、轉接器連線。用硬體設計器或 `asmhw` 編輯與檢查；由它產生給組譯器的定義檔（`board.gen.inc`）和給模擬器的環境檔（`board.gen.env.cfg`） |
| 虛擬 I2C 模組（`kind = virtual`） | 模擬器內建的兩種裝置模型之一，行為像一顆真的 sensor：寫入有效、有暫存器指標、數值由產生器隨模擬時間變化、可以模擬量測時間與注入錯誤（第 5 章） |
| scripted（`kind = scripted`，預設） | 另一種內建裝置模型：一張「讀某個暫存器就回這些 byte」的表；寫入沒有效果 |
| Sensor 定義（`[sensor 名稱]`） | 告訴模擬器某一型 sensor 的數值放在哪個暫存器、怎麼編碼、倍率多少；虛擬 I2C 模組靠它把「25 °C」這樣的數值換成 sensor 會回的 byte。模擬器本身不認得任何型號 |
| Edge 裝置 | 接在晶片外面 I2C 匯流排上的市售 sensor（溫度、陀螺儀…）。第 5 章用模擬器假扮它，第 6 章接真的 |
| latch | 硬體裡「記住發生過某件事」的位元：事件發生後一直保持，直到程式清掉。例如 Peri 的 done／error／poll latch，Peri 程式每一輪開始時寫 `PERI_CTRL` 清掉上一輪的 |
| tick | 計時器數一下的單位。計時器時脈預設 13.5 MHz，1 tick＝2 個 ISA 週期（約 74 ns）；計時器的週期暫存器以 tick 為單位 |
| `slot.overrun` | 模擬器的一個訊號（情境腳本與 `--until` 可以讀）：Peri 在 Main 取走上一筆結果之前又發佈、前一筆遺失時變成 1。`expect slot.overrun == 0` 就是檢查「沒有掉資料」 |
