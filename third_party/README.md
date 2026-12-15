# third_party

## AutoDetectDevice (not in this repository)

AssemblyCoreIDE reaches CH341, CH347, FT2232H/FT4232H, FT4222, CP2112, MCP2221 and FT260 USB-to-I2C adapters through the AutoDetectDevice
library (`AssemblyCoreIDE/services/adapters/adm/`, `AssemblyCoreIDE/cmake/AutoDetectDevice.cmake`). The library is proprietary and
private, and this repository is public: **it is never committed here** (`.gitignore` excludes `third_party/AutoDetectDevice-*/`). It is
used as released and never modified.

To build with it (Windows, 64-bit MSVC, Release or RelWithDebInfo), give CMake a copy of its 0.3.1 release package:

* either copy these parts of the package, unchanged, to `third_party/AutoDetectDevice-0.3.1/` (the default `ACIDE_ADM_ROOT`):
  `include/`, `LICENSE`, `MANIFEST.txt`, `README.md`, `lib/Release/x64/AutoDetectDeviceLib.lib`, `lib/Release/x64/CyAPI.lib`, and the
  vendor DLLs of `bin/Release/x64/` listed below;
* or configure with `-DACIDE_ADM_ROOT=<the release package folder>`.

CMake checks every file of the copy against the SHA256 list of its `MANIFEST.txt` and leaves the library out when one differs (the
configure output says which). Without the package everything still builds and every test runs; the adapter types the library serves
then say that they need it, and the CH341 goes through WCH's own SDK. Where the headers are present (any platform) the link code and its
contract tests are built too.

To update: use a newer release package the same way, run the services tests (the adapter-layer contract tests), adjust the folder name.
A fix to the library belongs in its own project and a new release, never in a copy.

### The vendor DLLs (shipped next to the IDE in the Windows release folder)

| File | Vendor | For | Loaded by |
|---|---|---|---|
| `CH341DLLA64.DLL` | WCH (Nanjing Qinheng) | CH341 | the library (LoadLibrary) |
| `CH347DLLA64.DLL` | WCH | CH347 | the library |
| `libmpsse.dll` | FTDI | FT2232H / FT4232H (MPSSE I2C) | the library |
| `ftd2xx.dll` (and the identical `FTD2XX64.dll`) | FTDI | D2XX driver interface | `libmpsse.dll`, `LibFT4222-64.dll`, the library |
| `LibFT4222-64.dll` | FTDI | FT4222 | the library |
| `LibFT260.dll` | FTDI | FT260 | the library |
| `SLABHIDtoSMBus.dll`, `SLABHIDDevice.dll` | Silicon Labs | CP2112 | the library; the second by the first |
| `mcp2221_dll_um_x64.dll` | Microchip | MCP2221 | the library |

They are the vendors' redistributable runtime DLLs, shipped unchanged in the Windows release folder (approved by the project owner on
2026-12-14); each remains under its vendor's license terms. They are not in this repository either.
