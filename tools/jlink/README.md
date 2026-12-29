# tools/jlink — 免安装 J-Link 最小集

本目录提供 SEGGER J-Link Commander 免安装运行环境，项目所有 SWD 烧写/探测命令统一
使用这里的 `JLink.exe`，无需在本机安装 J-Link 软件。

## 内容

| 文件 | 说明 |
|---|---|
| `JLink.exe` + `JLinkARM.dll` + `JLink_x64.dll` | J-Link Commander 核心（Windows 64 位必需 `JLink_x64.dll`） |
| `vcruntime140*.dll`、`msvcp140*.dll`、`concrt140.dll`、`vccorlib140.dll` | VC++ 运行库 |
| `USBDriver/` | J-Link USB 驱动安装器与驱动文件 |

## 使用

- Windows 10/11 通常会自动识别 J-Link 设备；若设备管理器未识别，可运行
  `USBDriver/InstDrivers.exe` 安装驱动。
- 烧写脚本 `tools/flash/flash_release.ps1` 会自动定位本目录的 `JLink.exe`。
- 常用命令与接线说明见 `docs/DEVELOPMENT.md`。

## 许可

SEGGER J-Link 软件允许随使用 SEGGER 硬件的开发项目打包分发，禁止单独转售软件本体。
