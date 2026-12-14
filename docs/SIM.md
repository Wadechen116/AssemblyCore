# 模擬器（asmsim / `asmcore/sim.h`）

Main 與 Peri 兩個 sequencer 的行為模型，加上可設定的外部環境（CSR、I2C 裝置（`scripted`、虛擬 I2C 模組 `virtual`）、影像時序）。核心只用標準 C++17。
它吃組譯器的輸出（`asmcore::Result`：映像檔加除錯資訊），所以組譯與模擬在同一個程序內完成，不必先存檔再讀回。

**Decoder 從 EEPROM 取指令**（預設 `fetch.source = eeprom`）：模擬器把組譯結果排成一份 EEPROM 映像（或直接用 `--eeprom` 給的燒錄檔），兩個 Decoder 經由六個區域位址暫存器從 EEPROM 讀 opcode、描述子、常數再執行——執行的是燒錄的 byte，不是原始碼。`--decoded` 列出 Decoder 解出的程式並和原始碼比對。詳見 [EEPROM.md](EEPROM.md)。

```
asmsim [--env FILE] [--scenario FILE | --cycles N --until EXPR] [--trace F] [--events F] [--vcd F] [--dump] [--decoded]
       [--record F.rec] [--replay DEV=F.rec ...] [--replay-mismatch stop|virtual]
       [--call-model inline|softret] [--profile FILE] [-I DIR] [--eeprom PREFIX.eeprom.bin]  file.asm ...
asmsim --eeprom PREFIX.eeprom.bin [options]          (only the burned binary, no source)
asmsim examples/imu_gyro.asm --env examples/imu_env.cfg --scenario examples/imu_gyro.scn --vcd run.vcd
```

`--trace`、`--events`、`--vcd`、`--record` 的檔案所在資料夾不存在時會自動建立；仍寫不出時在 stderr 指出檔案與原因（`asmsim: cannot write FILE: 原因`），最後印 `asmsim: could not write an output file`，結束碼 2。

## 1. 時間模型

- 全域週期計數器（`Cycle`）。每個 domain 有「下一條指令何時可發出」；排程器永遠挑最早的動作執行。
- 同一時刻的順序：**計時事件先於兩個 domain**，其次 Main 再 Peri（`[sim] tie_order = peri main` 可對調）。
- 延遲取自 `asmcore::Latency`（組譯器算 WCET 用的同一份，規格 14.6 要求兩者一致）。硬體參數（`latency.*`、`clock.*_hz`）蓋在 profile 之上；`asmsim --params`／`--param` 與 IDE 的建置都會把同一組值交給組譯器，所以 WCET 與執行用的是同樣的數字（環境檔的 `[latency]` 只影響模擬器）。取指時間也可以算進 WCET：`sim::fetchTimes()` 給出每道指令在沒有別人占用匯流排時的取指週期（解碼器的同一份計算），`sim::assembleWithFetch()` 以它重新組譯；IDE 的建置，以及 `asmc --params`／`--param`／`--fetch-time`，都是這樣做的。預設是規格 14.3／14.4 的**規劃數值**：
  MOV = 1+len、消耗結果槽 = 2+len、EXEC_PUB = 2+len、單位元組 EXEC_CSR = 1+2、ALU = 1（MUL = 2）、BR = 1；
  `EXEC_XFER` = 發出成本 2 + I2C 位元組階段數 × 9 個 SCL 脈衝所需的 ISA 週期（27 MHz／400 kHz：67.5 週期／脈衝，
  與規格表的 1,823／2,430／5,468 週期一致）。
  真實的延遲表由 RTL 決定：以 profile 檔（`--profile`）或環境檔的 `[latency]` 區段覆寫。
- 指令效果在**發出時**生效；例外：`EXEC_XFER` 在匯流排時間結束時才與裝置對話並填 `PERI_RX_BUF`；
  `MOV` 讀結果槽時，`valid` 在 MOV **完成**時才清除（期間 `consume_busy`）。
- 一條 `BR.COND ALWAYS` 跳到自己 = 程式結束（該 domain `halted`）。兩個 domain 都停止時 `run()` 回報 Idle。

## 1b. 硬體參數（可調、可用 FPGA 實測值校正）

所有影響時間或兩個 sequencer 如何交會的數字，都收在**一份參數目錄**（`asmcore/sim_params.h`；完整清單、單位、範圍、在 FPGA 上怎麼量：`docs/SIM_PARAMS.md`，或 `asmsim --list-params`）。
**沒有設定的參數用初始值（規劃值）**，行為與沒有這個功能之前完全相同；有最佳值就設，沒有就先用初始值，啟動後再調。
- 環境檔 `[params]` 區段：`latency.alu = 2`、`main.fetch_cycles = 1`、`clock.timer_hz = 13500000`…；`key.status = measured`、`key.note = 說明` 記錄出處。
- 命令列：`asmsim --params FILE`、`asmsim --param main.fetch_cycles=1`（可重複，比環境檔優先）；`asmsim --list-params`。
- 優先順序：初始值 → 環境檔各區段（`[latency]` `[timing]` `[bus i2c]` `[sim]`）→ `[params]` → 命令列／`SimConfig::params`。
- 兩個 decoder 各自的取指令週期（`main.fetch_cycles`／`peri.fetch_cycles`）、兩側的 CSR 存取延遲、Timer 的時脈（兩個 Timer 共用 `clock.timer_hz`，預設 13.5 MHz = ISA 27 MHz 除 2）、除頻器模型（`timer.prescaler`：`free_running` 固定 tick 格點／`restart` 啟動時重來）、週期計數（`timer.count`：`n`／`n_plus_1`）、格點相位（`timer.phase`）與各自的啟動／完成延遲、i2ch／I2C 的額外延遲、事件派送與返回的額外週期、重置到第一條指令、Frame Timing WCET（`frame.wcet_*`）都是參數。
- 圖上畫了但模擬器還沒建模的（CSR Arbiter 裁決、Data Xfer 共用、結果槽的複製與 valid 延遲、Status Flag 取樣延遲）也在目錄裡，標成「尚未被模擬器使用」：先存著，之後建模時直接生效。

## 2. 環境檔

區段式文字檔，`;` 起頭為註解。`[種類 名稱]` 後接 `key = value`（key 可含空白，可重複）。

| 區段 | 內容 |
|---|---|
| `[sim]` | `tie_order = main peri`；`unmapped_csr = ram`（預設）或 `fault`；`fault_stops = domain`（預設）或 `all` |
| `[timing]` | `frame_cycles`、`vblank_start`、`vblank_len`、`line_cycles`、`hblank_start`、`hblank_len`（皆為 ISA 週期）。`vblank_open`、`remaining_vblank_cycles` 等由時間算出；`frame_end_evt` 在每個幀邊界被鎖存 |
| `[latency]` | 覆寫延遲，鍵名同 profile：`mov_byte = 2` … |
| `[bus i2c]` | `bus_hz`、`cpu_hz` |
| `[signal NAME]` | `init = 0`：宣告新的儲存型訊號（給自訂條件、CSR 動作使用） |
| `[csr NAME]` | 一個 CSR 的行為，見第 3 節。`addr` 省略時取程式中的 `.csr NAME` |
| `[device NAME]` | 一個 I2C 裝置，見第 4 節 |
| `[condition main\|peri N]` | 覆寫或新增分支條件 N（0..15）：`expr = ...`、`name = ...` |
| `[inject]` | `at 5000 = nack dev=0 count=1`：在指定週期套用一個注入命令（第 6 節） |

### 訊號（可用於條件、`run until`、`expect`、中斷點）

| 名稱 | 說明 |
|---|---|
| `poll.ready` `poll.not_ready` `poll.timeout` `poll.arm` `poll_mask` | Poll Unit（規格 11.3） |
| `timer.done` `timer_period` `timer.gen`；`main_timer.*` | Peri／Main 計時器 |
| `peri.done` `peri.error` | Peri 服務的完成與錯誤 latch（規格 11.5） |
| `slot.valid` `slot.busy` `slot.overrun` `slot.service_id` | 結果槽（規格 12） |
| `alu.cmp_true` `alu.zero` `alu.negative` `alu.carry_u` `alu.borrow_u` `alu.overflow_s` `alu.ov16` | `ALU_STATUS`（規格 6.8） |
| `vblank_open` `hblank_open` `remaining_vblank_cycles` `remaining_hblank_cycles` | 影像視窗（由時間算出） |
| `frame_end_evt` `pgl_pending` `ae_pending` `line_pending` `wcet_pgl` `wcet_ae` `wcet_line` | 時序條件的輸入 |

另有可索引的資料：`scratch[i]` `scratch[a..b]` `csrbuf[..]` `rx[..]` `slot[..]` `meta[..]` `const[..]` `csr[addr]`
（`a..b` 為這些位元組的小端值），以及 `opa` `opb` `out` `now` `main.pc` `peri.pc` `main.halted` `main.faulted` `main.instrs`（Peri 同）。

運算式語法：C 風格運算子 `! ~ - * / % + - << >> < <= > >= == != & ^ | && ||`，數字可寫 `0x1F`、`1Fh`、`0b101`。

### 預設的分支條件
Main 的 0x0..0xD 與 Peri 的 0..7 就是規格 7.3／11.2 的表，每一項都是一條運算式，例如
`PGL_COMMIT_ELIGIBLE = pgl_pending && vblank_open && remaining_vblank_cycles >= wcet_pgl`。
Main 的 0xE（`PROFILE_COND0`）預設**未定義**（使用會 fault，規格說未定義時為非法），可用 `[condition main 0xE]` 定義；0xF 保留。

## 3. CSR

| `kind` | 行為 |
|---|---|
| `ram`（預設） | 8 位元暫存器，`reset = n` |
| `value` | 讀寫對應一個訊號：`bind = timer_period`、`bytes = 2` 表示它涵蓋該訊號的兩個位元組（小端） |
| `action` | 寫 1 的位元觸發動作：`bit0 = poll_clear`、`bit1 = poll_arm`、`bit2 = timer_start:200`（冒號後是參數）。`SET8` 的遮罩視同寫入；`CLR8` 無作用；讀回 0 |
| `status` | 唯讀，`bitN = <運算式>`：該位元為運算式的真假 |
| `const` | 唯讀常數，`const = 0x44` |

沒有列出的位址視為 RAM（`unmapped_csr = fault` 則是 fault）。規格只命名 CSR（`POLL_MASK`、`POLL_CTRL`…）而沒給位址與位元定義，
所以位元對應完全由這個檔案決定。

內建動作：`poll_clear` `poll_arm` `poll_timeout_set` `done_set` `done_clear` `error_set` `error_clear` `service_reset`
（清 poll、error、done）`timer_start[:週期]` `timer_clear` `main_timer_start[:週期]` `main_timer_clear` `frame_end_clear` `overrun_clear`，
以及通用的 `set:訊號名`、`clr:訊號名`（不寫程式就能驅動任何訊號）。計時器用「世代」守衛：重啟或清除會讓先前排定的到期事件失效。

## 4. I2C 裝置

內建 `scripted` 裝置（`kind = scripted` 可省略）：

```
[device imu]
addr = 0x68
reg 0x3A = 0x00, 0x00, 0x01        ; 依序回傳這些值，之後停在最後一個（模擬 ready 位元）
regseq 0x3B = 1, 2, 3              ; 循環
block 0x43 = 0x0A 0x00 0x14 0x00   ; 連續暫存器的常數
default = 0x00                     ; 沒列出的暫存器
nack = true                        ; 不回 ACK（write_nack：只有寫入不回）
extra_cycles = 100                 ; 裝置端延遲
```
每次交易讀到某個暫存器，該暫存器的計數器加一（多位元組讀取時每個位址各加一）。位址上沒有裝置、或注入了 NACK，交易以 NACK 結束：
設 `peri.error`，`PERI_RX_BUF` 不變，指令照常結束。

## 4b. 虛擬 I2C 模組（`kind = virtual`）

完全模擬的假資料，但行為像一顆真的 sensor（設計見 `docs/EDGE_SENSORS.md` 10.2.1）。和 `scripted` 不同：**寫入有效果**、有暫存器指標、
數值由產生器隨模擬時間產生、可以模擬量測時間與 ready bit、可以注入錯誤。`scripted` 完全不變，兩者可以混用。

```
[device imu]
kind = virtual
addr = 0x68
default = 0x00                       ; 沒有描述的暫存器
init 0x75 = 0x68                     ; 暫存器初值（多個 byte = 連續的暫存器）
readonly 0x75 = 0xFF                 ; 寫入不會改變的位元（遮罩）
w1c 0x3A = 0x01                      ; 寫 1 清除的位元（遮罩）
autoinc = true                       ; 每讀寫一個 byte，暫存器指標加一（預設 true）
field gyro_x = 0x43 s16be scale=0.00763 offset=0 unit=dps
gen gyro_x = sine center=0 amp=500 period=270000 + noise amp=5
gen temp = ramp from=20 to=30 time=2700000 hold
gen hum = random min=40 max=60 every=read
gen press = table 0:1000, 27000:1002, 54000:1001
seed = 1
measure = continuous period=27000 ready=0x3A:0
; measure = on_write 0x2C delay=405000 ready=0x00:7
fault nack_every = 0
fault stuck = gyro_x after=1000000
fault jump = temp at=500000 value=85 for=27000
extra_cycles = 0
```

每一行都是 `key = value`（環境檔的規則），key 會轉成小寫，所以**欄位名稱一律小寫**。

| key | 意思 |
|---|---|
| `init A = b0 b1 ...` | 暫存器 A 起的初值 |
| `default = v` | 其他暫存器的值（預設 0） |
| `readonly A = mask` | 這些位元寫入無效 |
| `w1c A = mask` | 這些位元寫 1 清除、寫 0 不變；同一個暫存器的其他位元照常寫入（要唯讀請另加 `readonly`） |
| `autoinc = true｜false` | 多 byte 讀取依序讀後面的暫存器，或全部讀同一個 |
| `field 名稱 = A 格式 [scale=] [offset=] [unit=]` | 數值所在的暫存器與編碼。格式：`u8 s8 u16be s16be u16le s16le u24be s24be u24le s24le u32be s32be u32le s32le`。暫存器原始值 ＝ round((數值 − offset) ÷ scale)，超出格式範圍時截斷 |
| `gen 名稱 = 項目 [+ 項目 ...]` | 欄位的產生器，多個項目相加（用 ` + ` 分隔，前後要有空白） |
| `seed = n` | 雜訊與亂數的種子（預設 1）；同一個種子每次結果相同 |
| `measure = continuous [period=N] [ready=A:位元]` | 每 N 個週期取一次樣（預設每個週期）；`ready` 的位元在有新樣本時為 1，讀一次後清為 0 |
| `measure = on_write A [delay=N] [ready=A:位元]` | 寫到暫存器 A（沒有暫存器位址的寫入則是寫入的那個 byte）就開始量測，N 週期後才有新值、ready 才為 1；新命令會把 ready 清為 0，在新值出來之前仍讀到上一次的值；第一次命令完成之前，欄位讀到的是暫存器本來的內容 |
| `fault nack_every = N` | 每第 N 筆交易不回 ACK（0 = 不注入） |
| `fault stuck = 欄位 after=T` | 週期 T 之後，數值停在週期 T 的值 |
| `fault jump = 欄位 at=T value=V [for=D]` | 從週期 T 起（D 個週期，省略 = 一直）數值變成 V |
| `extra_cycles = n` | 每筆交易的裝置端延遲 |

產生器（時間一律是**模擬週期**，不是電腦時間）：

| 產生器 | 參數 | 值 |
|---|---|---|
| `fixed` | `value=` | 固定值 |
| `ramp` | `from= to= time=` ＋ `hold`（預設）或 `repeat` | 線性變化，到終點後停住或重來 |
| `sine` | `amp= period=` ［`center=` `phase=`］ | center + amp × sin(2π (t + phase) ÷ period) |
| `noise` | `amp=` ［`dist=uniform｜normal`］ | 每個樣本一個擾動：均勻 ±amp，或常態（標準差 amp） |
| `random` | `min= max=` ［`every=sample｜read｜N`］ | min..max 之間的亂數，不依附其他項目；`sample`（預設）每個樣本換一次、`read` 每讀一次換、`N` 每 N 週期換 |
| `table` | `t:v, t:v, ...` ［最後加 `step`］ | 依週期內插（或 `step` 保持到下一點）；第一點之前用第一個值，最後一點之後用最後一個值 |

- **可重現、可倒轉**：斜坡、正弦、表格只看取樣時間；雜訊、亂數由「種子＋樣本編號（或讀取次數）」算出；暫存器內容、指標、計數都在模擬器的裝置狀態裡（快照的一部分），所以倒轉後再跑結果相同。
- **讀到的產生值**：每次讀取欄位時，產生值（換成暫存器 byte 之前的數值）也存在裝置狀態裡。ISA Top 的裝置卡片顯示的是「現在這一刻」的產生值（第 4c 節）。
- **沒有暫存器位址的寫入**（`addrlen = 0`）把那個 byte 當成暫存器指標；之後沒有位址的讀取從指標接著讀。
- **從 CSV 檔讀數值**還沒做：核心不讀檔，現在請用 `table` 把數值寫在設定裡；讀檔留到 `docs/EDGE_SENSORS.md` 的 W-9a 由 IDE 與命令列處理。
- 硬體描述（`.achw`）的 `kind = virtual` 裝置由同一個解析程式檢查（`asmhw check`、硬體設計器的問題清單）；產生器可能超出欄位格式時給警告。

## 4c. 裝置狀態（`Simulator::deviceStatus()`）

給 IDE 的 ISA Top 裝置卡片用（`docs/EDGE_SENSORS.md` 10.13）。每個 `[device]` 一筆 `DeviceStatus`：

| 欄位 | 內容 |
|---|---|
| `name`、`kind`、`addr` | 區段名稱、`kind`（預設 `scripted`）、7-bit 位址 |
| `source` | 數值的來源：`sim`（模擬器自己的模型）；IDE 即時轉送的裝置是轉接器名稱（例如 `CH341 #0`），連線失敗後改用虛擬模組時是 `virtual (CH341 #0 failed)`（`docs/EDGE_SENSORS.md` W-9g），倒轉後離開錄製改用模型時是 `virtual (CH341 #0: left the recording)`；重播的裝置是 `replay 檔名`，離開錄製後是 `virtual (replay 檔名 left)`（4e）。來自裝置的 `I2cDevice::sourceNow(state)`（預設等於 `source()`） |
| `reportsNack` | 來源能不能看到 NACK；CH341 不能（R-13），此時 `nacks` 沒有意義。來自 `I2cDevice::reportsNack()` |
| `xfers`、`nacks` | `EXEC_XFER` 打到這個位址的交易次數、其中 NACK 的次數（含 `nack` 注入與 `fault nack_every`） |
| `last` | 最近一筆交易：讀或寫、是否 ACK、暫存器位址（`addrLen` 個 byte；0 = 沒送位址）、長度、資料（讀：回傳的 byte，NACK 時沒有；寫：寫入的 byte）、完成的週期；`start` = 實際的起始暫存器（`addrLen = 0` 的讀取是裝置當時的暫存器指標）；`touched` = 這筆交易碰到的欄位（只有 `kind = virtual`：讀到 byte 的欄位，`autoinc = false` 時只算起始暫存器；寫入只算沒有產生器的欄位；沒送位址的寫入只設指標，不算；NACK 時沒有），依交易**之前**的裝置狀態算出 |
| `fields` | 來自裝置的 `I2cDevice::fieldsNow()`；內建的虛擬模組如下，即時轉送的裝置是**最近一次從真實 sensor 讀到的 byte** 依欄位格式換算（`generator = live`，沒讀過的欄位 `valid = false`）。`kind = virtual`：每個欄位的名稱、單位、產生器種類（例如 `sine + noise`；沒有產生器時是 `registers`），以及**程式如果在這個週期讀它會得到的值**（換成暫存器 byte 之前）。`measure = on_write` 在第一次量測完成前 `valid = false`。沒有產生器的欄位依格式、`scale`、`offset` 換算暫存器內容 |

- 統計與最近交易存在模擬器狀態裡，所以快照、`rewindTo` 都會帶著；倒轉後看到的是那個時間點的值（即時轉送裝置的欄位值是最近讀到的 byte，不跟著倒轉）。
- `touched` 由 `I2cDevice::touchedBy()` 算出；外掛裝置可以覆寫 `source`／`reportsNack`／`fieldsNow`／`touchedBy`，預設是內建虛擬模組的算法（其他裝置沒有欄位）。

### 4d. 裝置改用別的種類、連線失敗（IDE 的即時轉送）

- `SimConfig::deviceKinds`：裝置名稱 → 改用的種類。模擬器建立該 `[device]` 時改用這個種類的工廠，並把環境檔原本的種類放在鍵 `base_kind`；環境檔不必改。IDE 用它把 `[datasource]` 列出的裝置建成 `live`（`AssemblyCoreIDE/services/live_relay.*`）。
- `I2cReply::linkError` 不是空字串：裝置**根本沒辦法回答**（轉接器拔掉、USB 錯誤）。這筆交易以 NACK 結束（設 `peri.error`），`run()` 在這條指令後以 `StopReason::DeviceLink` 停止，`detail` 是「裝置: 原因」。
- `asmsim` 不用這些（沒有即時連線）。
- 呼叫不改變任何狀態，模擬結果不受影響。

## 4e. 錄製與重播（`.rec`，W-9a／W-9f）

錄製檔記錄 I2C 裝置**依序回答過的交易**。重播時，裝置不再用自己的模型，而是用錄製檔裡**下一筆**交易回答（`docs/EDGE_SENSORS.md` 10.16）。

### 錄製檔格式

```text
# AssemblyCore recording (docs/SIM.md 4e): ...       ; # 開頭是註解
#! version = 1                                        ; #! key = value：資訊（版本、產生者、程式、裝置……），讀的時候保留
#! device = mpu6050 addr=0x68 kind=virtual
39514 mpu6050 W 0x6B/1 1 ack 00 src=sim               ; <週期> <裝置> R|W <暫存器>/<位址長度> <長度> ack|nack [資料 ...] [src=來源]
469291 mpu6050 R 0x43/1 6 ack 02 0D FF 7E 00 41 src=CH341_#0
```

- 一行一筆交易；週期是交易完成的時間；資料是十六進位 byte。讀取在 ACK 時要有「長度」個 byte，NACK 時沒有；寫入固定一個 byte（寫入的值）。
- `src=` 只是資訊（哪裡回答的），空白改成 `_`；重播不看它，也不看週期。
- `parseRecording` 讀不懂時回報「line N: 原因」。

### 重播（`SimConfig::replays`）

- `SimConfig::replays`：裝置名稱 → `ReplaySource`（該裝置的交易、檔名、對不上時的處理）。模擬器照環境檔建好裝置後，把它包成 `kind = replay`（`base_kind` 是原本的種類），原本的模型留在旁邊。
- 每筆交易必須和錄製的下一筆**相同**：讀或寫、暫存器、位址長度、讀取長度、寫入的值。相同時回答錄製的 ACK／NACK 與資料，往下一筆。
- **對不上**（不同，或錄製已用完）時，依 `onMismatch`：
  - `Stop`（預設）：這筆交易以 NACK 結束，`run()` 以 `StopReason::ReplayMismatch` 停止；`detail` 是「裝置: 錄製的第 N 筆是 …（週期 …）；程式送出 …」。`Simulator::replayMismatch()` 記第一次的內容。
  - `Virtual`：從這筆起改由原本的模型回答（從它的**初始狀態**開始），並發一個 note 事件說明；卡片的來源變成 `virtual (replay 檔名 left)`。
- 讀到第幾筆、是否已離開錄製，都存在**模擬器狀態**裡，所以快照、`rewindTo`、重新開始都會回到那個時間點，再從錄製接著回答。
- 卡片的欄位值由錄製到目前為止的 byte 依欄位格式換算。
- `SimConfig::record = true`：`Simulator::recorded()` 依序收集每一筆**裝置回答過**的交易（注入的 NACK、EEPROM、沒有裝置的位址不算）。倒轉不會收回已收集的交易，這是給 `asmsim` 這種只跑一次的工具用的。

### asmsim

| 參數 | 作用 |
|---|---|
| `--record F.rec` | 結束時寫出所有 I2C 裝置回答過的交易（模擬的裝置也可以，例如用虛擬模組產生測試資料） |
| `--replay DEV=F.rec` | 裝置 `DEV` 用 `F.rec` 裡屬於它的交易回答；可以給多個。環境檔沒有這個裝置時結束碼 2 |
| `--replay-mismatch stop\|virtual` | 對不上時停止（預設），或改用裝置的模型；改用時印一行 `replay: …` |

結束碼 3：有重播的裝置收到錄製檔裡沒有的交易（`stop` 時）。`sample/check_samples.py` 讀專案硬體描述的 `[datasource] 裝置 = replay 檔案`，自動加上 `--replay`（範例 25）。

### IDE

- `.achw` 的 `[datasource]`：`裝置 = replay 檔案 [on_mismatch=stop|virtual]`（`docs/HARDWARE.md`），檔案相對於 `.achw`。
- 即時轉送（`live`）的裝置：真實 sensor 回答過的交易存在這次除錯的錄製裡；倒轉、重新開始時，已發生過的交易由錄製回答，不再送給 sensor，跑過錄製最後一筆才再讀寫 sensor（W-9f）。對不上時依 `on_mismatch=stop|virtual|live`，`live` 表示丟掉錄製剩下的部分，改由 sensor 回答。
- 錄製每次模擬停下時寫到 `<輸出資料夾>/<專案名>_<yyyymmdd_hhmmss>.rec`；本機設定 `live.record`（預設開，硬體設計器「裝置資料來源」頁的勾選）。

## 5. 除錯功能（C++ 介面，`Simulator`）

| 功能 | 介面 |
|---|---|
| 執行 | `run(RunLimits)`（週期、指令數、`untilExpr`）、`step(domain)`、`stepOver(domain)`（以**來源行**為單位）、`runToPc` |
| 停止原因 | `CycleLimit InstrLimit Breakpoint Watchpoint Fault Idle Condition`（另有 `Cancelled`、`TimeLimit`，以及即時轉送連線失敗的 `DeviceLink`，4d） |
| 中斷點 | `addBreakpoint(domain, pc, 條件運算式)`；在指令**執行前**停止，再繼續時會越過同一處 |
| 監看 | `addWatch("scratch[8..9]" \| "csr 0x120" \| "signal slot.valid" \| 任一運算式, 條件)`，值改變時停止 |
| call stack | `callStack(domain)`：inline 模型由展開資訊還原；softret 模型由影子堆疊（轉移點推入、抵達返回點彈出）。每個 frame 有程序名與呼叫點的檔案／行號 |
| 狀態 | `readRegion` `writeRegion` `signal` `setSignal` `csr` `eval(運算式)`、`dumpState()`、`diffDumps(a, b)` |
| 回溯 | `snapshot()`/`restore()`；`enableHistory(間隔, 保留數)` 後 `rewindTo(週期)`：還原最近的快照再往前重播（模型是確定性的，注入事件也屬於狀態） |
| 事件 | `addSink(EventSink)`：`Issue RegionWrite CsrAccess Signal Bus Publish Consume Overrun Fault Inject Note`。內建文字 trace、CSV、`VcdSink`（GTKWave） |

fault（規格 15.1）：記下出事的 pc、**pc 不前進**、該 domain 停止（另一個照常執行）。已實作：描述子保留位元非零、
descriptor 索引超出表、MOV 前置檢查失敗（不會部分寫入）、cascade 巢狀／步數不符／END 無 BEGIN、分支目標超出程式、
Peri 的 MultiByte CSR 與 `READ8`、MultiByte WRITE、DeviceMap 項目缺失或 bus_type 保留、pc 超出程式範圍。

每個錯誤碼有類別（`faultClass(code)`，見 DISASM.md「A 與 B」）：**A** byte 不是合法編碼、**B** 合法編碼但違反規格（這兩類在 byte 裡，
解碼時就看得出來）、**C** 執行當下的狀態（例如 `fault_slot_not_valid`、`fault_bad_eret_context`）。保留的 MOV 區域代碼（9～15）報 `fault_desc_reserved`（A）。

`setPc(domain, pc)`（設定下一條指令）讓該 sequencer 從 pc 繼續、清掉它的錯誤；交叉比對測試用它單獨執行每一條指令。
`step(domain)` 是該 sequencer **真正執行**一條指令：它若在等共用資源（Status Flag 單元等），會等到輪到它、執行完才停，
那次等待不算一步，也不算命中次數。

## 5b. 給互動工具用的介面

`RunLimits::cancel` 與 `maxMillis`（失控保護）、`Simulator::setCancelHook`（讓另一個執行緒中斷 run／stepOver／stepOut）、`stepOut`、`regionSize`、`injectNow`
（立即套用注入命令）。IDE 的 `SimSession` 以這些建構（`AssemblyCoreIDE/docs/DEBUGGING.md`）。

## 6. 注入命令（`[inject]`、`Simulator::inject`、情境腳本的 `inject`）

| 命令 | 效果 |
|---|---|
| `nack dev=N count=K`（或 `addr=0x68`） | 該位址接下來 K 次交易回 NACK |
| `signal NAME=value ...` | 設定訊號（例如 `pgl_pending=1`、`slot.overrun=0`） |
| `slot_busy cycles=N` | 結果槽忙碌 N 個週期（`consume_busy`） |
| `fault_clear main\|peri` | 清除 fault 並讓該 domain 從原 pc 重新嘗試 |
| `csr 0x120=5` | 直接寫一個 CSR |
| `event main\|peri id=N` | 該 domain 的事件 N 變成 pending（見第 6b 節） |
| `note 文字` | 在事件串流中留一筆備註 |

## 6b. 硬體事件（規格 v31 §16）

每個 domain 有自己的事件控制器：`pending`（位元遮罩）、`handler_active`、完整寬度的 `resume_pc`。

- **派送**：只在「`event_safe=1` 的一般 BR 退休」時發生，且須：有 pending 事件、該 ID 有 `.vector`、`handler_active=0`、Main 不在 Cascade 內。派送把 BR 解析後的下一個 PC（taken＝目標、not-taken＝pc+1）存為 resume PC，pc 跳到 vector，並多花 `event_dispatch` 個週期。同時有多個 pending 時取編號最小者（優先序屬於 profile，這是模擬器的選擇）。
- **`BR.ERET`**：`handler_active=1` 才合法，跳回 `resume_pc`（`event_eret` 個週期）；否則 fault `fault_bad_eret_context`。ERET 同一次退休不會再派送新事件，沒有巢狀：handler 執行中到達的事件維持 pending，等 ERET 後下一個前景 safe BR。
- 沒有 vector 的事件只是 pending，永遠不會派送；沒有 safe 分支時也不會派送（這正是組譯器 W513 的情形）。
- **自己跳到自己**的 `BR.COND ALWAYS`（halt 判定）若帶 `safe`，不視為停機：它在等事件。
- 訊號：`main.in_handler` `peri.in_handler`（`handler_active`）、`main.events_pending` `peri.events_pending`（位元遮罩）。事件流有 `HwEvent`（`what` 為 `raise`／`dispatch`／`eret`）。
- 介面：`Simulator::eventLog()` 回傳每個事件的 `EventRecord`（`raisedAt`、`dispatchedAt`、`returnedAt`、`resumePc`、`vectorPc`；`waited()`＝pending→派送，`handled()`＝派送→ERET）、`inHandler(d)`、`pendingEvents(d)`。
- 尚未模擬：critical commit 區段（Main 的 commit 臨界區不派送）、「尚未退休的副作用」guard、事件偵測到 pending 的硬體延遲。

## 7. 情境腳本（`--scenario`、`runScenario`）

```
run 5000                          前進 5000 週期
run until EXPR [max N]            直到運算式為真
run idle [max N]                  直到兩個 domain 都停止
step main|peri [n]   stepover main|peri
break main:label [if EXPR]        中斷點（label 可加 main:/peri: 前綴，或寫數字）;  delete ID
watch scratch[8..9] [if EXPR]
inject at 5000 nack dev=0         inject in 100 signal pgl_pending=1
poke scratch[0] = 0x12 0x34       set slot.overrun = 0
expect EXPR [:: 說明]             檢查；expect_stop 原因 / expect_fault main|peri [代碼] / expect_pc main 標籤
                                  （原因：none cycle_limit instr_limit breakpoint watchpoint fault idle condition cancelled time_limit device_link replay_mismatch，也是 "stop:" 那一行印的名稱）
dump | log 文字 | history 1000 50 | rewind 4000 | trace on
```
註解用 `;`。呼叫端可用 `runScenario(sim, script, &extra)` 加入自己的指令。

## 7b. `csr_buf_valid`（選用，規格 v31 4.3）

profile 設 `csr_buf_valid = true` 時，模擬器為 `MAIN_CSR_DATA_BUF` 的每個位元組記錄「讀回是否完成」：`EXEC_CSR READ8`／`READ_BUF` 一開始就讓目標範圍失效，**整筆成功完成**才變有效；從無效位元組做 `MOV` 會 fault（`fault_csrbuf_invalid`）。預設關閉，因為規格說這是 v31 的選用提案，不可假設硬體有。

## 8. 規格沒寫、模擬器自行選擇的地方

| # | 選擇 | 規格狀況 |
|---|---|---|
| 1 | 效果時點如第 1 節 | 規格未規定 |
| 2 | 同一時刻計時事件 > Main > Peri | 未規定 |
| 3 | Peri 的 `EXEC_PUB` 遇到「Main 在同一週期才清除」的槽：**延後 1 週期**（不算 overrun） | 12.6 只說最早 T+1 |
| 4 | `MOV` 讀 `valid = 0` 的結果槽：fault `fault_slot_not_valid` | 只說前置檢查失敗不清 `valid` |
| 5 | `ALU_STATUS` 的位元組佈局：bit0 cmp_true、1 zero、2 negative、3 carry_u、4 borrow_u、5 overflow_s、6 ov16 | 只列旗標 |
| 6 | 非 CMP 的 ALU 運算重新計算全部旗標；CMP 只改 `cmp_true`（它持續到下一個 CMP）；LOGIC 的 negative = bit 15 | 6.8 |
| 7 | 沒定義的 CSR 當 RAM | 未規定 |
| 8 | NACK 時指令照常結束、`PERI_RX_BUF` 不變、pc 前進 | 只說會設 error latch |
| 9 | poll 評估：「已 arm」且「寫入 `PERI_RX_BUF[0]` 的成功 READ」那一次；`ready`／`not_ready` 互斥；評估後解除 arm | 11.3, 11.4 |
| 10 | `INC`／`DEC` 作用在 `ALU_OPA`（沿用 ADD／SUB 的延伸規則） | 6.4 |
| 11 | I2C 交易時間不含 START／STOP 額外成本 | 14.4 自己也只算位元組階段 |
| 12 | `poll.timeout` 不會自動設定；由 CSR 動作 `poll_timeout_set` 或腳本設定 | 規格未說誰設 |
| 13 | CSR 不檢查是 Main 還是 Peri 在存取 | 規格說後端共用仲裁器 |

## 9. 尚未做

SPI、`MultiByte WRITE`、FIFO 結果槽（皆為規格的未來擴充）；虛擬 I2C 模組從 CSV 檔讀數值（W-9a）；CSR 仲裁競爭（兩個 domain 同時存取）；
指令層的資料流檢查；與 RTL 的逐週期比對；GUI。
