# VirtuaNES 2026 (For VS2026)

基于 [ChillMagic/VirtuaNES](https://github.com/ChillMagic/VirtuaNES) 的 VS2026 现代化版本，提供 **Win32 与 x64 双版本**。原项目本身是 **VirtuaNES 0.97**（Norix 原版）的 VS2019 兼容性升级版。

## 致谢 / Credits

- **VirtuaNES 原版**作者：**Norix**（官网：http://virtuanes.s1.xrea.com/vnes_dl.php）
- **VS2019 兼容性升级 + x64 支持**：**ChillMagic**（https://github.com/ChillMagic/VirtuaNES）
- **VS2026 迁移 + Win11 扁平化 UI + 高 DPI 修复 + x64 语言插件重建**：本仓库作者

本仓库未改动任何模拟器核心逻辑，游戏兼容性与上游一致。

## 许可协议 / License

- 本项目：**GNU GPL v3**（见 [LICENSE](LICENSE)）
- 原版 VirtuaNES 0.97：**GNU GPL v2**（见 [Doc/Copying.txt](Doc/Copying.txt)）

## 主要改动

在 ChillMagic-VirtuaNES 源码基础上修改了工程配置、资源、语言插件与主窗口初始尺寸，并重建了两种位数的语言插件。详细改动见 **[改动说明书.md](改动说明书.md)**。

## 成品 / Prebuilt binaries

| 目录 | 内容 |
|---|---|
| `Bin\x86\` | 32 位 VirtuaNES.exe + English.vlp + Sim_Chinese.vlp |
| `Bin\x64\` | 64 位 VirtuaNES.exe + English.vlp + Sim_Chinese.vlp |

解压后直接运行；`.vlp` 必须与 exe 同目录。中文 Windows 会自动选中简体中文，其它系统默认英文，也可在 *Option → Language* 手动切换。首次启动窗口尺寸按屏幕分辨率自动选择（1080p → ×2，4K → ×4）。

## 编译

用 VS2026 打开 `VirtuaNES.vcxproj`，选 **Release | Win32** 或 **Release | x64** 生成。重建语言插件（全部 7 种语言 × 两种位数）运行：

```powershell
powershell -ExecutionPolicy Bypass -File tools\build_language_plugins.ps1
```