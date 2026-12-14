# Rocky Linux 8 套件（assemblycore-ide RPM）

給 **Rocky Linux 8.10（x86_64）** 用的單一 RPM：AssemblyCoreIDE、命令列工具（asmc、asmsim、asmdis、asmhw、asmblk）、範例專案與文件，並**內含 Qt 6.5.3 執行環境**，目標電腦不需要網路，也不需要另外安裝 Qt。

## 為什麼要在 Rocky 8 上編譯

在這台 Ubuntu 上編出來的程式需要 glibc 2.38，Rocky 8 只有 2.28，無法執行。所以在 WSL 的 `Rocky8Build` 環境（Rocky 8.10、gcc-toolset-12）裡從原始碼編譯，編出來的程式最高只需要 glibc 2.28。

## 內容與位置

| 位置 | 內容 |
|---|---|
| `/usr/lib64/assemblycore-ide/bin/` | `AssemblyCoreIDE` 與 5 個命令列工具（RPATH `$ORIGIN/../lib`） |
| `/usr/lib64/assemblycore-ide/lib/` | Qt 6.5.3（Core、Gui、Widgets、DBus、OpenGL、XcbQpa）、ICU 56、`libxcb-cursor`（EPEL 8）、xcb-util 系列與 `libxkbcommon-x11`（取自 Rocky 8 套件） |
| `/usr/lib64/assemblycore-ide/plugins/` | Qt 外掛：platforms（xcb、offscreen、minimal）、xcbglintegrations、imageformats、platforminputcontexts |
| `/usr/lib64/assemblycore-ide/sample/`、`docs/` | 範例專案與文件（IDE 的歡迎頁、新專案精靈、說明選單會在這裡找到） |
| `/usr/lib64/assemblycore-ide/guide/`、`Guide_Manual.md`、`Guide_Manual.pdf` | 操作手冊與手冊步驟用到的範例檔 |
| `/usr/lib64/assemblycore-ide/lib/sensors/` | 硬體設計器可匯入的 sensor 範例定義（TMP102、HDC1080、MPU6050） |
| `/usr/bin/assemblycore-ide`、`/usr/bin/asmc` … | 捷徑 |
| `/usr/share/applications/assemblycore-ide.desktop` | 應用程式選單項目 |
| `/usr/share/licenses/assemblycore-ide/NOTICE` | 第三方元件說明（**內容是占位，對外發佈前要依公司規定補齊**） |

套件的相依清單只列系統原本就有的函式庫（glibc、libstdc++、libX11、libxcb、libGL、fontconfig、freetype、glib2 等，Rocky 8 桌面都有）；自帶的 Qt、ICU、xcb 函式庫不列入，`dnf` 不會去找它們。

## 安裝與使用（目標電腦，由有 root 權限的人安裝）

```
sudo dnf install ./assemblycore-ide-2026.12.14-1.el8.x86_64.rpm      # 不需要網路
assemblycore-ide                                                       # 或從應用程式選單開「AssemblyCoreIDE」
asmc --help
sudo dnf remove assemblycore-ide
```

## 重新建置（在這台電腦上）

需要：`D:\WSL\qt6.5.3_gcc_64`（Qt 6.5.3 gcc_64，複製自 `~/Qt/6.5.3/gcc_64`）、`D:\WSL\acbuild_rocky8\third_party\xcb-util-cursor-0.1.3-9.el8.x86_64.rpm`（EPEL 8，用 `RPM-GPG-KEY-EPEL-8` 驗過簽章，金鑰 ID 2f86d6a1）。

```
wsl.exe -d Rocky8Build -u root -- bash -c 'cd /mnt/d/swork/AssemblyCore && packaging/rocky8/build_rpm.sh /mnt/d/WSL/qt6.5.3_gcc_64 /mnt/d/WSL/acbuild_rocky8/third_party/xcb-util-cursor-0.1.3-9.el8.x86_64.rpm'
```

輸出在 `dist/rocky8/`。建置時會跑一次測試（ctest，offscreen）；`--without check` 可略過。版本號在 `assemblycore-ide.spec` 的 `Version:`（目前用日期）。

## 已驗證／未驗證（2026-12-14）

* 已在 `Rocky8Build` 驗證：打包時 11 組測試通過（組譯器、模擬器、services、UI；Python 的檢查因 Rocky8Build 沒有 Python 未在此執行，改在 Ubuntu 用 RPM 內的工具跑範例檢查，0 個失敗）；關閉所有套件庫的離線安裝成功；安裝後所有程式、函式庫、外掛都找得到相依函式庫；IDE 以 offscreen 啟動正常；xcb 外掛能載入（沒有螢幕，所以停在「連不到螢幕」）；解除安裝乾淨。
* 未驗證：真正的 Rocky 8.10 桌面（實際開視窗、中文字型、輸入法）；`ldd /usr/bin/assemblycore-ide` 會誤報找不到 Qt（它把捷徑的資料夾當成 `$ORIGIN`），實際執行正常。
* Qt 失敗時印的「xcb-cursor0 or libxcb-cursor0 is needed」提示不代表真的缺：Qt 只在系統路徑找，不看套件自帶的資料夾。
