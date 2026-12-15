# 從 v24 升級

<!-- 寫給維護者：本文的「」只用來引用 IDE 畫面上的文字（繁體中文介面），tools/check_doc_ui_strings.py 會逐一核對
     AssemblyCoreIDE/ui/translations/acide_zh_TW.ts（ctest doc_ui_strings）。其他引號請用 “” 或 **粗體**。 -->

你手上有一份依規格 v24 寫的組合語言程式，在現在的組譯器（規格 v31）建置失敗或結果不對。這份文件告訴你：改了什麼、怎麼用升級工具轉換、轉換後的標註怎麼看、哪些地方一定要自己檢查，以及常見的陷阱。

每條轉換規則（U01～U06）的完整說明與依據在 [V24_UPGRADE.md](V24_UPGRADE.md)；v24 與 v31 規格的全部差異在 [SPEC_V24_VS_V31.md](SPEC_V24_VS_V31.md)。「」內是 IDE 畫面上的文字（繁體中文介面）。

## 1. 改了什麼

### 1.1 一定要改原始碼的三件事

| | v24 | v31 | 舊寫法在 v31 的結果 |
|---|---|---|---|
| 常數或計算結果的暫存位置 | `MOV ... -> MAIN_CSR_DATA_BUF`（csrbuf） | MOV **不能**寫 csrbuf，要寫 `MAIN_SCRATCHPAD`（scratchpad） | E202 `MAIN_CSR_DATA_BUF cannot be a MOV destination` |
| 常數池可以搬到哪裡 | 只能搬到 csrbuf | 只能搬到 scratchpad，再搬進 `ALU_OPA`／`ALU_OPB` | E202 `MAIN_CONST_POOL can only be moved to MAIN_SCRATCHPAD` |
| 多位元組寫 CSR | `EXEC_CSR WRITE_BUF`，資料來自 csrbuf | 改名 `WRITE_SP`，資料來自 scratchpad（`ptr` 指向 scratchpad） | E204 `EXEC_CSR WRITE_BUF no longer exists` |

csrbuf 在 v31 只由 `EXEC_CSR READ8`／`READ_BUF` 寫入，MOV 只能讀它。

### 1.2 不用改原始碼、重新組譯就好的

- **新功能**（用不用由你決定）：硬體事件（`.vector`、分支加 `safe`、`BR.ERET`）。舊程式沒有用到，照常運作。
- **輸出檔**：Main／Peri 的 ImageLayout 不再接在映像檔尾端，改成另外的 `.main.layout.json`；另外多了 SRAM、開機載入計畫、驗證報告等檔案（[第 2 章 2.5](../guide/chapters/02_first_project.md)）。舊的燒錄流程若直接讀 `.main.bin` 的尾端，要改。
- **程式大小上限**由 profile 決定；分支目標超過 255 時報 E310，不會被截斷。
- **就緒等級**：狀態列的「就緒等級：L0」表示輸出只是結構正確；沒有核准的 profile 就不能當成可開機的正式映像。
- **時序**：模擬器預設每道指令都先經 I2C 從 EEPROM 讀出，週期數比以前的估算大很多，這不是程式變慢。

### 1.3 沒變的

指令位元組格式、各區段的排列順序、MOV 描述子欄位與區域編號、ALU、分支條件名稱、Cascade、Peri 的 `EXEC_XFER`／`EXEC_PUB`、DeviceMap、結果槽：兩版相同。**`.peri` 的程式不用改。**

## 2. 升級前

1. **要有專案檔**：IDE 的升級以專案（`.acproj`）為單位。只有 `.asm` 檔時用命令列（第 4 節），或先在 IDE 建一個專案把檔案加進去。
2. **include 路徑要設好**：專案的 `include_dir`（命令列是 `-I`）。工具要讀到所有 `.include` 的檔案，才知道哪些 scratchpad 位元組已經被用掉。
3. **原始專案不會被修改**：結果寫到另一個資料夾，工具拒絕寫回專案自己的資料夾。仍建議先用版本控制存一份。
4. IDE 會連同**尚未存檔**的修改一起轉換。

## 3. 在 IDE 裡升級

1. 開啟 v24 的專案。
2. 選單「工具 > 從規格 v24 升級...」。
   → 對話框「從規格 v24 升級」，說明三種標註；「副本寫到：」預設是 `<專案資料夾>_v31`，可以按「瀏覽...」換一個資料夾。
   → 沒有開專案時，只會顯示「請先開啟（或儲存）專案。」
3. 按「升級」。
   → 轉換並組譯一次；「輸出」面板列出完整報告。
   → 結果視窗顯示 AUTO／CHECK／TODO 各幾個、副本能不能組譯、報告檔 `V24_UPGRADE_REPORT.txt` 的路徑。
   → 程式裡沒有要轉的東西時，顯示「沒有需要升級的內容：找不到寫入 MAIN_CSR_DATA_BUF 的 MOV，也沒有 EXEC_CSR WRITE_BUF。副本在 `D:\work\old_v31`。」
4. 按「開啟升級後的專案」：開啟副本，游標停在第一個標註。（「顯示報告」用系統預設的程式打開報告檔。）
5. 照第 5、6 節逐一處理標註，最後按 F7 建置。

「說明 > 從規格 v24 升級」可以隨時打開規則文件 [V24_UPGRADE.md](V24_UPGRADE.md)。

→ 詳見 [第 8 章 8.5](../guide/chapters/08_advanced.md)。

## 4. 用命令列升級

```
asmc --upgrade-v24 <輸出資料夾> <專案.acproj>
asmc --upgrade-v24 <輸出資料夾> -I <include資料夾> a.asm b.asm ...
```

結束碼：**0** 轉完且能組譯；**1** 還有 TODO 或組譯錯誤；**2** 用法或讀寫錯誤。例如（[第 10 章 10.1.8](../guide/chapters/10_cli.md) 的實例，長的說明以 `...` 截斷）：

```
$ asmc -I ../common --upgrade-v24 up old.asm
Marks: 0 AUTO (a glance is enough), 2 CHECK (confirm, then delete the mark), 0 TODO (not converted - fix by hand; ...).
csrbuf bytes moved to the scratchpad:
  MAIN_CSR_DATA_BUF[0..1] -> MAIN_SCRATCHPAD[2..3]
  line 20 (was 5)  [V31-CHECK U01]  v31 5.1: a MOV cannot write MAIN_CSR_DATA_BUF; ...
  line 25 (was 6)  [V31-CHECK U02]  v31 4.3: WRITE_BUF is now WRITE_SP and sends MAIN_SCRATCHPAD[2..3] ...
Assembling the upgraded files: OK (0 error(s), 0 warning(s))
```

輸出資料夾裡有轉換後的原始碼（沒有要改的檔案也一起寫）、專案檔與它列出的其他檔案，以及報告 `V24_UPGRADE_REPORT.txt`。

## 5. 讀懂標註

每一行被改過的指令，上方都有一段註解：

```asm
    ; [V31-CHECK U01] v31 5.1: a MOV cannot write MAIN_CSR_DATA_BUF; the value now goes to MAIN_SCRATCHPAD[2..3] - a position the
    ;                 tool picked (MAIN_SCRATCHPAD[0..1] is in use). CONFIRM that nothing outside these files (...) uses MAIN_SCRATCHPAD[2..3].
    ;     v24 was: MOV CONST(0x1234, 2) -> MAIN_CSR_DATA_BUF[0..1]
    MOV CONST(0x1234, 2) -> MAIN_SCRATCHPAD[2..3]
```

- 中括號裡是**等級**與**規則編號**；後面說明工具做了什麼，要你確認的地方以 `CONFIRM` 開頭。
- `v24 was:` 是原本那一行，原封不動保留，方便對照或還原。
- 工具**新加的指令**行尾有 `; ADDED by the v24 upgrade (U04)`。
- 每個改過的檔案開頭有一段說明，列出這個專案“csrbuf 哪幾個位元組搬到 scratchpad 哪裡”的對照表。

| 等級 | 意思 | 你要做的 |
|---|---|---|
| `[V31-AUTO]` | 機械式轉換：位置和原本相同，專案裡沒有別的程式用到 | 看一眼，刪掉標註 |
| `[V31-CHECK]` | 已轉換，但工具做了選擇（挑了位置、加了指令、保留了讀法） | 照 `CONFIRM` 那句確認，確認後刪掉標註 |
| `[V31-TODO]` | **沒有轉換**，那一行維持原樣 | 自己改。改好之前檔案無法組譯（刻意的） |

**找出所有標註**：搜尋 `V31-`。「編輯 > 在專案中尋找」（Ctrl+Shift+F）把結果列在「參照」面板，按兩下跳過去；單一檔案用「編輯 > 尋找／取代」（Ctrl+F）。標註只是註解，不影響組譯結果。

規則一覽（完整說明見 [V24_UPGRADE.md 第 4 節](V24_UPGRADE.md)）：

| 規則 | 處理什麼 | 等級 |
|---|---|---|
| U01 | `MOV ... -> MAIN_CSR_DATA_BUF[a..b]` 改寫到 scratchpad | 位置相同 AUTO，不同 CHECK |
| U02 | `WRITE_BUF` 改成 `WRITE_SP`，`ptr` 改成資料搬到的位置 | AUTO 或 CHECK |
| U03 | 讀 MOV 寫過的 csrbuf，改成讀 scratchpad | AUTO 或 CHECK |
| U04 | `WRITE_BUF` 送出的是 READ 讀回的資料：**新增**一行 MOV 先複製到 scratchpad | CHECK |
| U05 | 同一段 csrbuf 有時被 MOV 寫、有時被 READ 寫 | CHECK |
| U06 | 無法安全轉換（符號未定義、scratchpad 沒有空位、範圍跨到不同位置） | TODO |

## 6. 一定要自己檢查的

工具看得到整個專案的原始碼，但**看不到**專案以外的程式、只寫在註解或文件裡的約定、以及要依執行順序才知道的事。位置挑錯**不會報錯**，卻會在晶片上悄悄蓋掉別的資料。逐項確認：

- [ ] **每個 `[V31-CHECK]` 的新位置**：專案外的程式（另一個專案、開機流程）、事件 handler、或只在文件裡約定的用途，都沒有用到那段 scratchpad。
- [ ] **U04 加的指令**：程式多了一道 MOV，大小與時序都變了。看「建置摘要」面板的描述子表用量與 WCET 是否仍在範圍內。
- [ ] **U05**：每一個讀 csrbuf 的地方，要的是 MOV 準備的那一份、還是 READ 讀回的那一份？工具一律假設讀取保留讀 csrbuf、`WRITE_BUF` 送的是 MOV 準備的資料。
- [ ] **`[V31-TODO]`**：自己改寫（常數或計算結果放進 scratchpad 的空位，`WRITE_SP` 的 `ptr` 指向它）。
- [ ] **用了 `CALL` 的程式**：SoftRet 的返回槽也在 scratchpad（profile 的 `ret_slot_base`、`ret_stage_base`），新位置不能與它重疊。
- [ ] **專案資料夾外的檔案**（例如別處共用的 `.inc`）：需要修改時**不會寫出**，報告裡列為 `NOT WRITTEN`，結果視窗也會提醒；請另外升級。
- [ ] **全部確認、刪掉標註後**：按 F7，「問題」面板沒有錯誤；留意 W502（讀了沒寫過的位元組）之類的資料流警告。
- [ ] **行為對照**：用情境腳本或除錯，確認寫出的 CSR 值和 v24 版本預期的一樣；要上板時重新產生 EEPROM 燒錄檔，並用「建置 > 驗證 EEPROM 燒錄檔…」比對讀回的內容。

## 7. 常見陷阱

| 看到 | 原因 | 怎麼辦 |
|---|---|---|
| 命令列最後 `Assembling the upgraded files: FAILED`，並有 `cannot read 'defs.inc'` | 沒給 `-I`，讀不到 include 的檔案 | 刪掉這次的輸出資料夾，加上 `-I` 重跑：`asmc -I ../common --upgrade-v24 up old.asm`。**不要**沿用失敗那次的輸出 |
| 工具拒絕輸出 | 輸出資料夾就是專案自己的資料夾 | 換一個資料夾（IDE 預設的 `<專案資料夾>_v31` 即可） |
| 用右鍵「修正所有可確定修正的問題」把 E204 修好了，結果卻不對 | 快速修正只把 `WRITE_BUF` **改名**成 `WRITE_SP`，資料不會搬到 scratchpad，`ptr` 仍指著舊位置 | 有 v24 寫法的程式用升級工具轉，而不是逐個快速修正 |
| 刪了標註才發現位置有衝突 | `[V31-CHECK]` 沒有照 `CONFIRM` 確認就刪 | 標註的 `v24 was:` 行就是原文；從原專案重新升級一次最保險 |
| 週期數比 v24 時代的估算大很多 | 模擬器預設每道指令都從 I2C EEPROM 讀出 | 不是升級造成的；見 [第 7 章 7.1.2](../guide/chapters/07_simulator_isatop.md) |
| `Nothing to upgrade`，可是建置仍失敗 | 錯誤不是這三條 v24 規則造成的 | 照「問題」面板逐個修，見 [常見錯誤與修法](COMMON_ERRORS.md) |

> 這些規則是工具依目前能讀到的 v24／v31 規格做的判斷；規格更明確後（例如 scratchpad 的固定配置），CHECK 會變少（[V24_UPGRADE.md 第 6 節](V24_UPGRADE.md)）。工具目前是用依規格手寫的 v24 程式驗證的，**還沒有用真實的 v24 程式驗證過**：轉換結果有疑問時，請保留原程式與報告回報給開發團隊。
