# 從規格 v24 升級到 v31（A9，2026-12-11）

用規格 v24 寫的 `.asm` 程式，在現在的組譯器（v31）會組譯失敗。這份文件說明升級工具做什麼、每個標註的意思，以及每條規則目前的依據。

> **重要：這些規則是工具依「目前能讀到的 v24／v31 規格」做的判斷，不是規格本身的定義。**
> 規格對 scratchpad 的配置、CSR 的用途沒有規定，所以工具只能「盡量轉、不確定就標註」。
> 規格日後若更明確（見第 6 節），規則可以再定義得更好，標註也會變少。

## 1. 要升級的是什麼

升級的對象是**使用者寫的組合語言原始碼**。組譯器、模擬器、IDE 已經是 v31，晶片與 EEPROM 不在範圍內。

v31 改了三條舊程式會用到的規則（`docs/SPEC_V24_VS_V31.md` A3、A4、A5）：

| | v24 | v31 |
|---|---|---|
| 常數或計算結果放哪裡 | 用 `MOV` 寫進 `MAIN_CSR_DATA_BUF`（csrbuf） | `MOV` **不能**寫 csrbuf，要寫到 `MAIN_SCRATCHPAD`（scratchpad） |
| 多位元組寫 CSR | `EXEC_CSR WRITE_BUF`，資料來自 csrbuf | 改名 `WRITE_SP`，資料來自 scratchpad |
| csrbuf | MOV 可寫可讀 | 只有 `EXEC_CSR READ8`／`READ_BUF` 會寫它，MOV 只能讀 |

分支描述子的 `event_safe`、`BR.ERET`、程式碼大小上限、輸出檔格式等其他改動，**不需要改原始碼**，重新組譯即可。

## 2. 怎麼用

- **IDE**：開啟專案 →「工具 > 從 v24 升級…」→ 選擇輸出資料夾（預設 `<專案資料夾>_v31`）→「升級」。
  完成後顯示 AUTO／CHECK／TODO 的數量與能否組譯，可直接開啟升級後的專案，游標停在第一個標註。
- **命令列**：`asmc --upgrade-v24 <輸出資料夾> <專案.acproj>`，或 `asmc --upgrade-v24 <輸出資料夾> [-I 目錄] a.asm b.asm ...`。
  結束碼 0 = 轉完且能組譯；1 = 還有 TODO 或組譯錯誤；2 = 用法或讀寫錯誤。

兩種方式都一樣：
- **原始專案不會被修改**。工具拒絕輸出到專案自己的資料夾。
- 輸出資料夾裡有：轉換後的原始碼（沒有要改的也一起寫）、專案檔與它列出的其他檔案（情境、硬體描述、profile…）、報告 `V24_UPGRADE_REPORT.txt`。
- IDE 會使用尚未存檔的編輯內容。
- 轉完會自動組譯一次，結果寫在報告最後。
- 專案資料夾外面的檔案（例如別處的共用 `.inc`）有需要修改時**不會寫出**，報告中列為 NOT WRITTEN，請另外升級。

## 3. 標註怎麼看

每一行被改過的指令，上面都有一到數行註解，格式如下：

```asm
    ; [V31-CHECK U01] v31 5.1: a MOV cannot write MAIN_CSR_DATA_BUF; the value now goes to MAIN_SCRATCHPAD[2..3] - a position the
    ;                 tool picked (MAIN_SCRATCHPAD[0..1] is in use). CONFIRM that nothing outside these files (...) uses MAIN_SCRATCHPAD[2..3].
    ;     v24 was: MOV CONST(0x1234, 2) -> MAIN_CSR_DATA_BUF[0..1]
    MOV CONST(0x1234, 2) -> MAIN_SCRATCHPAD[2..3]
```

- 第一行的中括號：**等級**與**規則編號**（第 4 節）。後面的文字說明工具做了什麼；需要確認的地方以 `CONFIRM` 開頭。
- `v24 was:`：原本那一行，原封不動保留，方便對照或還原。
- 工具**新加的指令**在行尾註明 `; ADDED by the v24 upgrade (U04)`。
- 每個改過的檔案最上方有一段說明：三種等級的意思，以及這個專案「csrbuf 哪幾個位元組搬到 scratchpad 哪裡」的對照表。

| 等級 | 意思 | 要做什麼 |
|---|---|---|
| `[V31-AUTO]` | 機械式轉換：位置與原本相同，專案裡沒有其他程式用到 | 看一眼即可，確認後刪除標註 |
| `[V31-CHECK]` | 已轉換，但工具做了選擇（挑了位置、加了指令、保留了讀法） | **照標註的 CONFIRM 確認**，確認後刪除標註 |
| `[V31-TODO]` | **沒有轉換**，該行維持原樣 | 手動修改。修改前檔案無法組譯（這是刻意的，避免帶著錯誤繼續） |

在 IDE 或編輯器搜尋 `V31-` 就能找到全部標註。標註只是註解，不影響組譯結果；全部確認完、刪除標註後，程式就是乾淨的 v31 程式。

## 4. 規則（U01～U06）

標籤：**[推導]** 由規格條文直接推得；**[設計]** 規格沒規定，由工具自己決定，規格明確後可能要改。

工具先掃描整個專案（含 `.include` 的檔案），把 csrbuf 的每個位元組分成：
- **MOV 寫的**：v24 程式自己放的資料，要搬到 scratchpad。
- **READ 寫的**：`READ8`／`READ_BUF`／`.assume` 填的，v31 仍放在 csrbuf，不搬。
- 有些位元組兩種都有，見 U05。

搬移時每一段連續的位元組，**優先放在 scratchpad 相同的位置**（例如 csrbuf[4..5] → scratchpad[4..5]）。被占用時，改放在最低的空位。整個專案用同一份對照，同一段 csrbuf 一定搬到同一個地方。**[設計]**

工具視為「已占用」的 scratchpad 位元組：
- 專案中任何 `MAIN_SCRATCHPAD[...]`（含 `SCRATCH`、`SCRATCHPAD` 縮寫）、`.assume MAIN_SCRATCHPAD[...]`、既有 `WRITE_SP` 的範圍；
- 程式用到 `CALL` 時，SoftRet 的返回槽 `ret_slot_base..31` 與 `ret_stage_base..+1`（profile）。

| 規則 | 處理的情況 | 工具的做法 | 等級 | 依據 |
|---|---|---|---|---|
| U01 | `MOV ... -> MAIN_CSR_DATA_BUF[a..b]` | 目的改成 scratchpad 的對應位置 | 位置相同 AUTO，不同 CHECK | [推導] v31 §5.1；位置選擇 [設計] |
| U02 | `EXEC_CSR WRITE_BUF csr, len=N, ptr=P` | 改成 `WRITE_SP`，`ptr` 改成資料搬到的位置 | 位置相同且資料都由 MOV 寫入 AUTO，否則 CHECK | [推導] v31 §4.3（`csr_op` 編碼不變）；假設 v24 的 `len=`、`ptr=` 寫法與現在相同 [推導] |
| U03 | `MOV MAIN_CSR_DATA_BUF[a..b] -> ...`，而這些位元組是 MOV 寫的 | 來源改成 scratchpad 的對應位置 | 位置相同 AUTO，不同 CHECK | [推導] |
| U04 | `WRITE_BUF` 送出的位元組是 READ 填進 csrbuf 的（讀回再寫出） | **新增一行** `MOV csrbuf -> scratchpad` 複製，再 `WRITE_SP` | CHECK（多一個指令：大小與時序改變） | [推導] v31 §4.3／§5.1；複製位置 [設計] |
| U05 | 同一段 csrbuf 同時被 MOV 和 READ 寫入 | MOV 的寫入照樣搬到 scratchpad；**讀取保留讀 csrbuf**；`WRITE_BUF` 假設送的是 MOV 準備的資料 | CHECK：請確認每個讀取要的是哪一份 | [設計]：工具不分析執行路徑，無法判斷某次讀取拿到的是哪一份 |
| U06 | 無法安全轉換：範圍算不出來（符號未定義）、scratchpad 沒有空位、一段範圍跨到搬去不同位置的位元組 | **不改**，原行保留 | TODO | — |

一律不動的內容：
- `.peri` 區段；
- READ 寫入的 csrbuf 讀取（v31 仍合法）；
- 已經是 v31 寫法的程式。沒有要升級的內容時，報告會寫「Nothing to upgrade」。

## 5. 為什麼「挑位置」需要人確認

工具看得到整個專案的原始碼，但**看不到**以下這些：
- 專案外的程式，例如另一個專案或開機流程，是否也使用同一段 scratchpad；
- 程式「心裡」保留的位置：寫在註解或文件裡、但程式碼沒有直接寫出的約定；
- 依執行順序才知道的事：同一段 csrbuf 在某條路徑由 MOV 寫入、在另一條由 READ 寫入。

位置選錯**不會報錯**，卻會在晶片上悄悄蓋掉別的資料。所以只要工具做了選擇，就標 CHECK 讓人確認，而不是當作確定。

## 6. 規格更明確後可以改進的地方

| 規格若補上 | 工具可以改成 |
|---|---|
| scratchpad 的固定配置（哪些位元組給誰用） | 依配置放置，U01～U04 的 CHECK 可以降為 AUTO |
| v24 的官方語法對照（`WRITE_BUF` 的完整寫法、別名） | 支援更多舊寫法，減少 U06 |
| csrbuf／scratchpad 在事件 handler 中的使用約定 | 自動檢查 handler 是否衝突，而不是請人確認 |
| 資料流分析納入升級（目前的 W5xx 檢查已有路徑資訊） | U05 可依執行路徑判斷每個讀取該讀哪一份，減少 CHECK |

規則若有修改，請更新本文件的規則表與標籤，並同步修改 `core/src/upgrade.cpp` 與 `tests/main.cpp`（`t_upgrade`）。

## 7. 程式與測試

- 核心：`core/include/asmcore/upgrade.h`、`core/src/upgrade.cpp`（`asmcore::upgradeV24`，不含 Qt）。
- 命令列：`cli/main.cpp`（`--upgrade-v24`）。
- IDE：`AssemblyCoreIDE/services/v24_upgrade.*`（寫出副本、組譯、報告）、`MainWindow::upgradeFromV24`（「工具」選單）。
- 測試：
  - 組譯器 `t_upgrade`：各規則；位置相同時，轉換結果與手寫 v31 版的映像逐位元組相同。
  - 模擬器 `t_upgraded_runs`：轉換後實際執行，CSR 寫出的值正確。
  - services `t_v24_upgrade`；UI `upgradesAProjectFromSpecV24`。
- 測試輸入是依規格手寫的 v24 寫法：repo 從第一個版本就是 v31，找不到真正的 v24 程式。**用真實 v24 程式驗證，是待辦項目。**
