# 硬體設計器（Hardware Designer）

規格只**命名**很多東西，卻沒有給數字或意義：CSR 的位址與每個位元做什麼、I2C 裝置的位址與暫存器、服務（service）的資料內容與位元組序、常數。
這些是「這塊板子」的事實，原本散落在三個地方，而且必須手動保持一致：

| 以前 | 內容 |
|---|---|
| `defs.inc` | `.csr` `.csrbit` `.service` `.devmap` `.const` `.equ`（給組譯器） |
| 環境檔 `*.cfg` | `[csr]` 種類與動作、`[device]` 暫存器值、`[sim]` `[timing]`（給模擬器） |
| 腦袋 | 兩者要一致 |

**硬體描述（`.achw`）是唯一的事實來源**，兩個檔案都由它產生，所以不會不一致：

```
board.achw ──asmhw gen / 設計器──►  board.gen.inc      （組譯器定義）
                                └►  board.gen.env.cfg  （模擬器環境）
```

## 在 IDE 裡使用

**File → Hardware**

| 項目 | 作用 |
|---|---|
| New Hardware Description… | 在目前專案新增一份描述：建立 `.achw` 與兩個產生檔，專案加入 `hardware = …`，產生的定義檔排在 sources **第一個**，環境檔設為專案的環境 |
| Open Hardware Designer | 開啟專案的描述（也可以在專案樹的 Hardware 群組雙擊） |
| Adopt Existing Definitions… | **接手既有專案**：選現有的 `defs.inc`（與環境檔），讀進來產生描述。產生檔會寫回**原來的檔名**，所以專案裡所有 `.include "defs.inc"` 都不必改 |

設計器（一個頁籤）左邊是元件樹，右邊是選到的元件的屬性表單，下方是**問題清單**與兩個**預覽**（產生的定義與環境）：

| 元件 | 你填的 | 產生 |
|---|---|---|
| 板子 | 名稱、說明、產生檔的檔名 | — |
| 常數 | `.equ` 具名數值、`.const`（1 或 2 位元組） | `.equ`、`.const` |
| CSR 暫存器 | 名稱、位址、種類（ram／value／action／status／const）、重置值、訊號綁定、**每個位元**的模擬動作與組譯器角色 | `.csr`、`.csrbit`、`[csr]` |
| I2C 裝置 | 名稱、7 位元位址、DeviceMap 項目、種類（`scripted` 或虛擬 I2C 模組 `virtual`）、暫存器內容表（列的類型跟著種類：`virtual` 是 init／readonly／w1c／field／gen／measure／fault…） 、選用的 sensor 定義 | `.devmap`、`[device]`、暫存器名稱 `.equ` |
| Sensor 定義 | 類型、名稱、輸出單位、預設位址、識別暫存器、欄位（暫存器、格式、倍率、偏移、單位、預設產生器）、虛擬模組的其他預設鍵 | 選用它的裝置：`[device]` 的鍵與 `.equ 裝置_欄位` |
| 服務 | 名稱、id、資料位元組數、線上位元組序 | `.service … , len=, big/little` |
| 模擬器環境 | `[sim]` `[timing]` `[latency]` `[inject]`…（一行一個 `key = value`） | 環境檔對應區段 |
| 組譯器行 | 設計器不認得的行（例如 `.include`） | 原封不動寫進定義檔 |

重點行為：

- **即時驗證**：每次修改都檢查並列在問題清單（雙擊一筆會跳到該元件）。訊息用白話說明（例如「address 0x302 is already taken by csr PERI_CTRL」「the service id must be 1..15」）。
- **安全網**：模型沒有檢查的規則，設計器會把產生的檔案真的交給組譯器與模擬器跑一次，它們拒絕的內容也會列出來。所以不會產生工具自己不接受的檔案。
- **不用存檔就生效**：修改會立刻把新的定義放進工作區（當作未存檔的緩衝區），下一次建置與除錯就用新的；存檔（Ctrl+Shift+S）才寫入磁碟。
- 關閉頁籤時有未存檔變更會詢問；選「放棄」會把描述與兩個產生檔都還原成磁碟上的內容。
- 產生檔第一行註明由哪份描述產生、請勿手改。**要改請改描述。**

## 目標 profile（Target profile）

設計器樹最下面的「Target profile」編輯專案 `profile =` 指定的檔案（沒有的話有按鈕可以建立）。重點：

- 表單由「每個鍵的說明表」產生（`asmcore/profile_info.h`），每個群組一個頁籤：描述子表深度、PC 寬度、SRAM 配置、映像佈局與對齊、描述子位元組序、DeviceMap 排列、ALU 子運算碼、softret、重置狀態、事件、延遲數字。範圍由程式碼決定，不會填出載入器拒絕的值。
- **只改那一行**：保留檔案的註解、順序與縮排；重複的鍵改最後一個（載入器採用的那個）；沒有的鍵附加在檔尾。修改立即成為工作區的未存檔緩衝區，下一次建置／除錯就用新值。
- **缺口清單**：規格沒有給、也沒有人確認過的數值（ALU 編號、描述子位元組序、SRAM 配置、DeviceMap 排列、映像佈局、PC 寬度、事件、延遲、兩項選用硬體功能）是「規劃值」。工具照樣能用它們，但頁面頂端明講「結果只能當規劃參考」。硬體負責人確認某群組後，勾選該頁籤的確認框，profile 多一行 `confirmed = alu, placement`。
- **就緒等級**：缺口決定建置結果可以相信到什麼程度。編碼／擺放類的八組（`pc_width`、`same_region`、`placement`、`eeprom`、`layout`、`descriptor_endian`、`device_map`、`alu`）全部確認是 L1（可燒錄）；`latency`、`events` 屬於 L2（時序）。IDE 狀態列顯示目前等級，`asmc --readiness` 列出還缺什麼。說明見 `docs/PROJECT_STATUS.md` 2.15。
- 命令列：`asmc --profile-gaps` 列出缺口、原因與涵蓋的鍵；`asmc --artifacts` 的 `manifest.json` 記錄 `unconfirmed`。
- 可確認的群組：`pc_width`、`same_region`、`placement`、`layout`、`descriptor_endian`、`device_map`、`alu`、`events`、`latency`。

## `.achw` 檔案格式

與環境檔同風格（`[區段 名稱]` 加 `key = value`，`;` 註解）。**設計器寫檔時不保留註解**；用 `description =` 欄位寫說明（會帶進產生檔的註解）。

```
[hardware]
name = IMU board
description = ...
include_file = defs.inc          ; 產生的定義檔名稱（相對於描述檔）。省略 = NAME.gen.inc
env_file = imu_env.cfg           ; 產生的環境檔名稱。省略 = NAME.gen.env.cfg

[equ PERI_DONE]
value = 0x01

[const K_A]
width = 2                        ; 1 = db，2 = dw
values = 300, 25

[csr PERI_CTRL]
addr = 0x302
kind = action                    ; ram | value | action | status | const
bit0 = done_set                  ; action：寫 1 時模擬器做的動作；status：運算式
bit3 = timer_start
role3 = timer_start              ; 組譯器角色（.csrbit）：timer_start timer_clear poll_arm poll_clear
; ram：reset = 5    value：bind = timer_period 與 bytes = 2    const：const = 0x44
; simulated = false              ; 只是組譯器用的名稱（例如 2 位元組 CSR 的第二個位元組），環境檔不產生它

[device imu]
addr = 0x68
index = 0                        ; DeviceMap 項目 0..7（省略 = 不在 DeviceMap）
symbol = DEV_IMU                 ; EXEC_XFER dev=DEV_IMU 用的名稱
reg 0x3a = 0x00, 0x00, 0x01      ; 其餘鍵同環境檔（docs/SIM.md 第 4 節）
block 0x43 = 0x00 0x0A 0x00 0x14
; simulated = false              ; 只有 DeviceMap 項目，環境檔不產生（模擬器回 NACK）

[device env]                     ; 虛擬 I2C 模組：kind = virtual，鍵見 docs/SIM.md 第 4b 節
addr = 0x44
index = 1
kind = virtual
field temp = 0x00 s16be scale=0.01 unit=C
gen temp = ramp from=20 to=30 time=2700000 + noise amp=0.05

[device gyro]                    ; 用 sensor 定義：sensor = 定義名稱
addr = 0x69
index = 2
kind = virtual
sensor = MPU6050
gen gyro_z = fixed value=3       ; 裝置自己的鍵優先於定義

[sensor MPU6050]                 ; sensor 定義（見下方「Sensor 定義」）
type = 陀螺儀
unit = dps
addr = 0x68
id = 0x75:0x68
field gyro_x = 0x43 s16be scale=0.00763
gen gyro_x = sine amp=100 period=270000 + noise amp=1
measure = continuous period=27000 ready=0x3a:0

[service SID_IMU_GYRO_RAW]
id = 1
len = 6
wire = big                       ; big = 高位元組先；little = 低位元組先

[sim]                            ; [sim] [timing] [latency] [bus] [signal] [condition] [inject] 原樣傳到環境檔
tie_order = main peri

[raw_inc]                        ; 設計器不認得的組譯器行
line = .include "other.inc"
```

## Sensor 定義（`[sensor 名稱]`）

使用者自己定義的 sensor（`docs/EDGE_SENSORS.md` 10.2.2；**沒有內建清單**，`lib/sensors/` 只是範例）。一份定義可以給好幾個裝置用。

| 鍵 | 意思 |
|---|---|
| `type` | 類型（自由文字：陀螺儀、溫度、濕度…；設計器有常用清單）。必填 |
| `unit` | 輸出單位；欄位沒寫 `unit=` 時用它。不可有空白 |
| `addr` | 預設 7-bit 位址：設計器裡裝置選了這份定義時帶入 |
| `id = 暫存器:值` | 識別暫存器（WHO_AM_I）與讀到的值 |
| `field 名稱 = 暫存器 格式 [scale=] [offset=] [unit=]` | 數值在哪、怎麼編碼（同 `docs/SIM.md` 第 4b 節）。名稱用小寫 |
| `gen 名稱 = ...` | 虛擬 I2C 模組的預設產生器（第 4b 節） |
| `measure`、`init A`、`readonly A`、`w1c A`、`default`、`autoinc`、`seed` | 虛擬 I2C 模組的其他預設值 |
| `description` | 說明 |

裝置用 `sensor = 名稱` 選定義：

- **`kind = virtual`**：產生環境檔時，把定義的識別暫存器（成為 `init`）、其他鍵、欄位、產生器放進 `[device]`；裝置自己寫的同名鍵優先（`init 0x75` 與 `init 117` 算同一個）。模擬器看到的是展開後的鍵，不知道有 sensor 定義。
- **其他種類**（`scripted`）：不展開，定義只用於暫存器名稱與之後的數值換算（`docs/EDGE_SENSORS.md` W-9h）。
- **暫存器名稱**：每個選了定義的裝置，在產生的定義檔得到 `.equ 裝置_欄位 = 暫存器`、`.equ 裝置_ID = 識別暫存器`（大寫），例如 `IMU_GYRO_X`。這些名稱和 CSR、服務、常數共用名稱空間。

匯出／匯入：設計器的 sensor 定義頁可以「匯出到 lib/sensors」，寫出 `<名稱>.achw`（只有這份定義）與 `<名稱>.inc`（`名稱_ADDR`、`名稱_欄位`、`名稱_ID`）；「新增 → 從檔案匯入 Sensor 定義」讀回來，同名的定義先問再取代。預設資料夾是程式旁邊的 `lib/sensors`（開發時往上找到原始碼目錄的 `lib/sensors`）。

## 裝置資料來源（`[connection 名稱]`、`[datasource]`）

讓 IDE 模擬時某個裝置改由**真實 sensor** 回答（`docs/EDGE_SENSORS.md` 10.3、10.6、W-9b／W-9g），或由**錄製檔**回答（`docs/SIM.md` 4e、W-9a）。這兩個區段不會寫進產生的定義檔與環境檔。即時轉送只在 IDE 有效：`asmsim` 與 `sample/check_samples.py` 沒有即時連線（R-7），由裝置原本的模型（虛擬 I2C 模組或 scripted）回答。重播則三處都有效：`check_samples.py` 會讀 `replay` 這一行並傳給 `asmsim --replay`。

```ini
[connection bench]          ; 一塊轉接器（PC 與真實 I2C bus 之間）
type = ch341                ; 連線類型：ch341 ch347 ftdi ft4222 cp2112 mcp2221 ft260（Windows；見下方表格）
speed = 400                 ; I2C kHz，須是該類型的速度之一
description = CH341A 模組，I2C 模式，3.3 V

[datasource]                ; 每行：裝置 = live 連線 [addr=實體位址] [on_mismatch=stop|virtual|live]
mpu6050 = live bench        ; 實體位址預設等於裝置的位址
tmp102 = live bench addr=0x49
hdc1080 = replay rec/hdc_bench.rec on_mismatch=virtual   ; 裝置 = replay 檔案 [on_mismatch=stop|virtual]；檔名有空白時加 "…"
```

- `replay`：依序由錄製檔回答，檔案相對於 `.achw` 所在的資料夾（格式見 `docs/SIM.md` 4e）。檔案讀不到或沒有這個裝置的交易時，IDE 不會開始除錯，並說明原因。
- `on_mismatch`：程式送出的交易和錄製的下一筆不同時怎麼做。這裡的「錄製」對重播是錄製檔；對即時轉送是這次除錯已經錄下的交易，倒轉或重新開始後由它回答。
  - `stop`（預設）：停止並報錯。
  - `virtual`：改用裝置原本的模型，從它的初始狀態開始。
  - `live`：只能用在即時轉送；丟掉錄製剩下的部分，改由真實 sensor 回答。
- `asmhw check`：`replay` 要有檔案；`on_mismatch` 的值不對時報錯（重播不能用 `live`）。

- 連線類型（核心的 `hwConnectionTypes()`；除了 `ch341` 都經 AutoDetectDevice 函式庫，`docs/EDGE_SENSORS.md` 10.17）：

  | `type` | 轉接器 | `speed`（kHz） | 看得到 NACK | 本機 index |
  |---|---|---|---|---|
  | `ch341` | CH341 | 20、100、400、750 | 否（R-13） | 0～3 |
  | `ch347` | CH347 | 100、400 | 是 | 0～7 |
  | `ftdi` | FT2232H／FT4232H（MPSSE） | 100、400、1000 | 是 | 0～7 |
  | `ft4222` | FT4222 | 100、400、1000 | 是 | 0～7 |
  | `cp2112` | CP2112 | 100、400 | 是 | 0～7 |
  | `mcp2221` | MCP2221 | 100、400 | 是 | 0～7 |
  | `ft260` | FT260 | 100、400、1000 | 是 | 0～7 |

  `asmhw check` 在任何平台都接受這些類型（檔案可攜）；實際連線只有 Windows 版 IDE 做得到，其他平台開啟時說明原因。
- 沒有列在 `[datasource]` 的裝置照舊由模擬器的模型回答。
- **用哪一顆轉接器**是本機設定：有序號的轉接器綁序號（`live.serial.<專案檔>.<連線>`，在哪個插孔都找同一台），沒有序號的用 index（`live.index.<專案檔>.<連線>`）；設計器第 2 欄「轉接器（本機）」選擇（`docs/EDGE_SENSORS.md` 10.18）。不寫進專案；換電腦只要在設計器重選轉接器。
- 設計器：元件樹的「**裝置資料來源**」頁有兩個表：連線（名稱、類型、本機 index、速度、說明；[新增連線]、[移除連線]、[測試連線]）與裝置（每個模擬中的裝置一列：選「模擬器」、「live」或「重播」；live 選連線、填實體位址；重播填錄製檔或按「...」選檔；「對不上時」選處理方式）。表下方的「錄製」勾選決定即時轉送時要不要把 sensor 的回答寫成 `.rec` 檔（本機設定 `live.record`，預設開；檔案在輸出資料夾，每次模擬停下時寫入）。[掃描匯流排] 逐一試選定連線上的位址 0x08～0x77，列出有回應的位址、讀到的值、識別碼相符的 sensor，每列可以「指定給」一個模擬中的裝置（來源改成 live、這條連線，位址不同時寫 `addr=`）；CH341 收不到 NACK，用讀到的內容判斷，結果不一定準（`docs/EDGE_SENSORS.md` 10.4.1）。[測試連線] 開啟轉接器，讀這條連線第一個裝置的識別暫存器（sensor 定義的 `id`，沒有時讀 0x00），顯示讀到的值與是否符合。
- 刪除裝置時它的資料來源一起刪除；裝置改名時跟著改；刪除連線時用它的資料來源一起刪除（那些裝置回到模擬器）。
- **插上轉接器時自動加入**（`docs/EDGE_SENSORS.md` 10.19）：插上一台專案的連線都沒用到的轉接器時，IDE 編輯器上方出現提示列，按 [Scan and add devices] 才掃描它的 bus（專案沒有 `.achw` 時是 [Create and add devices]：先建立 `<專案名>.achw`）。識別暫存器對上 sensor 定義（專案的，或 `lib/sensors/` 函式庫的）的位址，經確認視窗（每個裝置可取消勾選）後加入：一個 `[connection]`（名稱＝類型＋序號或 index，綁這台轉接器）、每個 sensor 一個新的 `[device]`（`kind = virtual`、DeviceMap 第一個空的 index、名稱＝sensor 名稱小寫）與 `[datasource]` 一行 `live`；定義來自函式庫時連同 `[sensor]` 加入。一律新增，不改已有的裝置；模擬位址被占用時改用下一個空的位址並寫 `addr=<實體位址>`。識別碼不明的位址只列出、不加入。存檔後重新產生 `.inc` 與環境檔，使用者的程式不改。除錯中不提示，除錯結束後才提示。設定 `live.autodetect`（`ask`／`auto`／`off`）。

## 命令列：`asmhw`

```
asmhw gen    board.achw [-o PREFIX]     產生定義檔與環境檔（檔名依 include_file／env_file，否則 board.gen.inc / board.gen.env.cfg）
asmhw check  board.achw                 驗證；並用真的組譯器與模擬器檢查產生的檔案
asmhw import --inc defs.inc [--env env.cfg] -o board.achw     由既有檔案建立描述（不遺失任何內容）
```
輸出檔的資料夾不存在時會自動建立；仍寫不出時在 stderr 指出檔案與原因（`asmhw: cannot write FILE: 原因`）。
結束碼：0 正常、1 描述有錯誤、2 用法／讀寫錯誤。可放進建置腳本；`sample/check_samples.py` 就用它確認「專案裡的產生檔就是現在描述會產生的」。

## 驗證規則（白話）

| 範圍 | 規則 |
|---|---|
| 名稱 | CSR、服務、常數、`.equ`、DeviceMap 名稱共用組譯器的**同一個**名稱空間；必須是識別字且不重複 |
| CSR | 位址 0x000..0xFFF 且不重複（`value` 種類佔 `bytes` 個位址）；種類正確；`value` 要有 `bind`、bytes 1..4；`const` 與重置值要能放進一個位元組；動作名稱存在；角色是四種之一；角色與模擬動作不一致會警告 |
| 裝置 | I2C 位址 7 位元且不重複；DeviceMap 項目 0..7 且不重複；種類存在；暫存器位址與值是數字、值 0..255；`nack` 等只能 true／false；沒有 DeviceMap 項目會警告。`kind = virtual`：由模擬器同一個解析程式檢查所有鍵（欄位、產生器、量測、錯誤注入），產生器可能超出欄位格式時警告（數值會被截斷） |
| Sensor 定義 | 名稱是識別字且不重複；類型不可空白；單位沒有空白；位址 7 位元；識別值 0..255；欄位名稱小寫且不重複、暫存器 0x0000..0xFFFF；欄位、產生器、其他鍵要能組成一個虛擬 I2C 模組（同一個解析程式）。警告：沒有欄位、暫存器大於 0x3FF（寫不到，`docs/EDGE_SENSORS.md` NO-2）、兩個欄位或識別暫存器共用同一個 byte、產生器超出欄位格式。裝置引用不存在的定義是錯誤 |
| 服務 | id 1..15 且不重複；長度 1..32；沒宣告長度或多位元組卻沒宣告位元組序會警告（組譯器就無法檢查 W517／W514） |
| 常數 | 至少一個值；值放得進寬度；總量不超過 256 位元組 |
| 連線、資料來源 | 連線名稱是識別字且不重複；類型是 `ch341`；速度 20／100／400／750 kHz；ch341 一律警告「不回報 NACK」（R-13）。資料來源的裝置要存在且 `simulated`、每個裝置最多一行、來源是 `live`、連線存在、位址 7 位元；**同一條連線上的實體位址不可重複**（M-4） |

## 限制

- 描述只涵蓋「板子」的事實；程式裡用到的事件向量（`.vector`）屬於程式，不在描述裡。
- 環境檔的 `[signal]`、`[condition]`、`[inject]` 等以原文區段保存，設計器用文字方塊編輯，沒有逐欄表單。
- profile 的說明與缺口文字目前只有英文（來自核心）；介面其餘部分有繁體中文。
- 設計器不會改你的 `.asm`：接手既有專案時，產生檔寫回原檔名，原始碼完全不變。
