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

![積木編輯器整體畫面](figures/ch4_block_editor_overview.png)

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

![sample 13 的畫布與狀態列](figures/ch4_sample13_canvas.png)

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

![拖曳時的綠框與紅色斜紋](figures/ch4_drag_feedback.png)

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

![執行中的積木：數值標籤、閃動與熱度](figures/ch4_run_view.png)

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

![完成的 count 積木程式](figures/ch4_count_program.png)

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
