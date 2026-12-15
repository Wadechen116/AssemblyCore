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

![硬體設計器的「裝置資料來源」頁](figures/ch6_datasource_page.png)

（即時轉送中，ISA Top 上的裝置卡片會變成綠色並標示「CH341 #0」；這個畫面需要接上 CH341 實機才能截圖，本手冊未附圖，【未實機驗證】。）
