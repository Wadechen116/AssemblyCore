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
