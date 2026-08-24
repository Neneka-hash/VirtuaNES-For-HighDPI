# VirtuaNES 2026 for Win11 (Ultimate)

基于 [ChillMagic/VirtuaNES](https://github.com/ChillMagic/VirtuaNES) (Norix VirtuaNES 0.97 的 VS2019/x64 移植) 的 **Win11 极致化** 版本。
专为 **Windows 11** 设计，追求 Win32 API 下的视觉天花板。

> 模拟器核心未改动 (CPU/PPU/APU/Mapper 100% 上游)，仅重构 UI/窗口/DPI 栈。

## Win11 极致 UI

| 特性 | 实现 |
|---|---|
| **Mica 云母材质** | `DWMWA_SYSTEMBACKDROP_TYPE=DWMSBT_MAINWINDOW`，主窗口随壁纸微变色 |
| **圆角** | `DWMWA_WINDOW_CORNER_PREFERENCE=ROUND / ROUNDSMALL` |
| **完美深色模式** | 标题栏(Mica深色) + HMENU下拉菜单 **深灰底(#2B2B2B)白字** 无割裂，跟随系统 `AppsUseLightTheme` 自动切换 (`uxtheme #133/#135`) |
| **PerMonitorV2** | `manifest: PerMonitorV2 + gdiScaling=true` + `WM_DPICHANGED` 动态重布局，多屏拖动不糊 |
| **现代字体** | 对话框运行时注入 `Segoe UI Variable 9pt` / `Microsoft YaHei UI 9pt`，矢量缩放 |
| **高分屏图标** | `VirtuaNES.ico` 重建为 256 PNG ICO + `Cheat/LauncherImageList.bmp` 转 32bpp，清单 `gdiScaling` |

## 致谢

- VirtuaNES 原版: **Norix** — http://virtuanes.s1.xrea.com/vnes_dl.php
- VS2019/x64 移植: **ChillMagic**
- Win11 Mica/PerMonitorV2/深色: 本仓库

## 许可

- 本项目 **GPL v3** (见 `LICENSE`)
- 原版 **GPL v2** (见 `Doc/Copying.txt`)

## 下载

请从 **GitHub Releases** 下载 `VirtuaNES-2026-Win11-x64.zip` / `x86.zip`，解压即玩。
`.vlp` 必须与 `exe` 同目录。中文 Windows 自动选中简体中文。

> 不再将 `Bin/` 提交到仓库 (见 `.gitignore`)，避免仓库膨胀。本地 `Bin/` 仅用于自测。

## 编译 (Win11 + VS2022/2026)

工具集 `v145` (`_WIN32_WINNT=0x0A00`)，已链接 `dwmapi.lib`/`uxtheme.lib`。

```
用 VS2022/2026 打开 VirtuaNES.vcxproj
  -> Release | x64 或 Win32
```

重建全部 7 语言 x 2 位数插件：

```powershell
powershell -ExecutionPolicy Bypass -File tools\build_language_plugins.ps1
# 可选：升级高分屏素材
powershell -ExecutionPolicy Bypass -File tools\UpgradeWin11Assets.ps1
```

首次启动按主屏工作区高度自动选 ×1~×4 缩放 (1080p→×2, 4K→×4)，已存 `VirtuaNES.ini` 不受影响。

## 与上游差异

见 [改动说明书.md](改动说明书.md) 完整清单。

## 截图

> 亮色 Mica + 圆角 / 深色菜单白字 (Win11 22H2+)
