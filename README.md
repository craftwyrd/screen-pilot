# Screen Pilot

<p align="center">
  <img src="resources/screen-pilot.webp" alt="Screen Pilot 图标" width="192">
</p>

<p align="center">一款轻量、原生的 Windows 多显示器桌面管理工具。</p>

Screen Pilot 根据鼠标指针所在的显示器，切换该显示器上的普通应用窗口。它常驻系统托盘，不需要管理员权限，并为每台显示器独立保存窗口恢复状态。

## 功能特性

- 使用 `Win+Shift+D` 切换鼠标所在显示器上的桌面窗口。
- 再次按下快捷键时，准确恢复上一次由 Screen Pilot 最小化的窗口。
- 为每台已连接的显示器分别维护最小化和恢复批次。
- 跨显示器窗口归属到其窗口区域占比最大的显示器。
- 已经处于最小化状态的窗口不会被修改。
- 用户手动恢复的窗口会从待恢复批次中移除。
- 常驻系统托盘，支持按当前用户设置随 Windows 启动。
- 托盘菜单“Pin Window...”进入图钉模式：光标变成图钉，点击任意窗口即可置顶；已置顶窗口左上角显示图钉标识，点击标识或再次用图钉点击该窗口即可取消置顶。
- 托盘菜单“Pinned Windows”列出所有已置顶的窗口，点击某一项即可取消该窗口的置顶，“Unpin All”一次全部取消。
- 应用自己撤销置顶时（例如企业微信会定期重置窗口层级）自动重新置顶。
- 托盘菜单“Open File Location”在资源管理器中打开并选中程序所在位置，便于移动或删除。
- 单个无控制台可执行文件，不依赖额外运行时。

## 快速开始

1. 从 [最新 Release](https://github.com/craftwyrd/screen-pilot/releases/latest) 下载 `screen-pilot.exe`，或下载 Windows x64 ZIP 包并解压。
2. 运行程序。Screen Pilot 会启动到系统托盘，不会打开主窗口。
3. 将鼠标移动到需要操作的显示器。
4. 按下 `Win+Shift+D`，最小化该显示器上的符合条件的应用窗口。
5. 在同一台显示器上再次按下 `Win+Shift+D`，恢复之前记录的窗口批次。

右键点击系统托盘图标，可以置顶窗口、查看和取消已置顶的窗口、启用或禁用“随 Windows 启动”、打开程序所在文件夹，或退出程序。

选择“Pin Window...”后光标会变成图钉：左键点击目标窗口将其置顶，右键或按 `Esc` 取消。被置顶的窗口左上角会出现一个跟随窗口移动的小图钉，窗口最小化时自动隐藏；点击小图钉即可取消置顶。点到标题栏浮层这类附属窗口时，会置顶它所属的主窗口。

右键托盘图标，在“Pinned Windows”子菜单里可以看到所有已置顶的窗口（显示窗口标题，没有标题时显示程序名），点击某一项取消该窗口的置顶，“Unpin All”取消全部。

置顶期间如果应用自己撤销了置顶，Screen Pilot 会立即重新置顶，所以要取消置顶请使用小图钉、托盘列表或图钉模式，而不是应用自带的置顶开关。新置顶的窗口若 2 秒内始终未能置顶，会放弃并发出提示音。退出 Screen Pilot 时会取消由它置顶的窗口。以管理员权限运行的窗口无法被置顶，此时会发出提示音。

### 工作行为

每次收到快捷键时，Screen Pilot 会先检查目标显示器当前是否存在可见的应用窗口。如果存在，这些窗口会被最小化并成为新的恢复批次；如果显示器已经没有可见的应用窗口，则恢复该显示器的待恢复批次。

恢复批次只保存在内存中，退出程序后会清空。由于 Windows 完整性级别限制，部分以管理员权限运行的窗口可能无法由非管理员权限的 Screen Pilot 控制。

## 从源码构建

### 环境要求

- Windows
- MinGW-w64 GCC
- GNU `windres`
- 将 GCC 和 `windres` 加入系统 `PATH`

在仓库根目录执行：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Release
```

脚本会先编译并运行平台无关的逻辑测试，然后生成：

```text
dist\screen-pilot.exe
```

只运行逻辑测试：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -TestOnly
```

`tests/desktop_smoke.c` 是独立的 Windows 桌面集成测试，需要在 Screen Pilot 正在运行、且有合适多显示器环境时执行。

## 自动构建与发布

GitHub Actions 会在推送到 `main`、向 `main` 提交 Pull Request 或手动触发时，在 Windows x64 环境运行逻辑测试、构建程序并上传构建产物。可在 [Actions](https://github.com/craftwyrd/screen-pilot/actions) 中下载保留 14 天的构建产物。

推送 `vMAJOR.MINOR.PATCH` 格式的标签（例如 `v0.1.0`）后，同一流水线会在测试和构建成功后自动创建 GitHub Release，附带：

- `screen-pilot.exe`：可直接运行的 Windows x64 程序。
- `screen-pilot-v0.1.0-windows-x64.zip`：包含程序和 README 的便携包，文件名随版本变化。
- `SHA256SUMS.txt`：程序和 ZIP 包的 SHA-256 校验值。

带有后缀的版本标签（例如 `v0.2.0-rc.1`）会发布为预发布版本。桌面集成测试仍需在合适的多显示器环境中手动执行。

本地打包已有 Release 构建：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\package.ps1 -Version v0.1.0
```

## 工作原理

程序通过隐藏的 Win32 消息窗口运行，负责注册全局快捷键、接收显示器变化通知、管理系统托盘图标以及处理窗口恢复通知。收到快捷键后，程序会：

1. 读取当前鼠标指针的位置。
2. 找到指针所在的显示器。
3. 枚举符合条件的顶层应用窗口。
4. 根据窗口与显示器的几何重叠关系，将每个窗口分配给一台显示器。
5. 最小化或恢复目标显示器对应的窗口批次。

显示器状态使用 Windows 显示设备名称作为键，因此显示器配置变化导致句柄变化时，待恢复批次仍有机会保留。

## 项目结构

| 路径 | 用途 |
| --- | --- |
| `src/` | Win32 应用代码和平台无关的业务逻辑 |
| `include/` | 应用模块和测试共用的公共头文件 |
| `resources/` | 应用清单、图标和 Windows 资源脚本 |
| `scripts/build.ps1` | 测试和 Release 构建入口 |
| `tests/` | 逻辑测试和桌面集成测试 |
| `docs/superpowers/` | 设计说明和实现计划 |

## 参与贡献

请保持改动聚焦，并兼容现有的 C17/MinGW-w64 构建环境。提交 Pull Request 前运行：

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -TestOnly
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build.ps1 -Release
```

涉及窗口枚举、快捷键或显示器行为的改动，还应在 Windows 多显示器环境中运行桌面集成测试进行检查。

## 许可证

当前仓库尚未包含许可证文件。在明确许可证条款前，请勿分发 Screen Pilot 或接受外部贡献。
