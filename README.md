# NetSpeedMonitor

Windows 桌面悬浮窗网速监控工具。实时显示网络上下行速度、CPU 和内存占用，支持悬浮窗拖拽、边缘吸附、鼠标穿透、开机自启等功能。 

## 截图
#### 悬浮窗展示（可拖拽）和鼠标移至托盘展示
![悬浮窗](netspeed1.png)
#### 托盘、悬浮右键展示
![设置与托盘](netspeed2.png)

## 功能

- **悬浮窗实时监控** — 透明悬浮窗显示上行/下行网速、CPU 和内存占用率
- **系统托盘图标** — 托盘区常驻图标，鼠标悬停查看详细统计（网卡、IP、开机至今总流量）
- **右键菜单**：
  - 显示/隐藏悬浮窗
  - 鼠标穿透模式（点击穿透）
  - 开机自启开关
  - 启动网络测速
  - 设置对话框
- **拖拽与吸附** — 悬浮窗可自由拖拽，靠近屏幕边缘自动吸附（类手机挖孔设计）
- **全屏置顶** — 悬浮窗始终保持最前，即使在全屏应用上方
- **设置对话框**：
  - 刷新间隔（1-10 秒）
  - 悬浮窗透明度（50%-100%）
  - 圆角半径
  - 排除指定网卡接口
- **网络测速工具** — 独立窗口 SpeedTest.exe，通过 NUAA 测速节点测试下载/上传速度

## 项目结构

```
NetSpeedMonitorCPP/
├── main.cpp                     # 主程序入口、托盘图标、右键菜单、设置对话框
├── FloatingWindow.h / .cpp      # 悬浮窗窗口（自绘 UI、拖拽、吸附、点击穿透）
├── NetworkMonitor.h / .cpp      # 网络流量监控（多网卡、MAC 去重、接口排除）
├── SystemMonitor.h / .cpp       # 系统资源监控（CPU 占用率、内存使用）
├── Settings.h / .cpp            # 配置管理（本地文件存储、开机自启注册表）
├── SpeedFormatter.h             # 速度/流量格式化工具
├── SpeedTest.cpp                # 独立网络测速工具（WinHTTP 下载/上传测试）
├── resource.h                   # 资源 ID 定义
├── NetSpeedMonitor.rc           # 资源文件（图标、对话框布局、清单）
├── app.ico                      # 应用程序图标
├── app.manifest                 # 应用程序清单
├── NetSpeedMonitor.sln          # Visual Studio 解决方案
├── NetSpeedMonitor.vcxproj      # 主项目配置
├── NetSpeedMonitor.vcxproj.filters  # 项目过滤器
├── SpeedTest.vcxproj            # 测速工具项目配置
├── SpeedTest.vcxproj.filters    # 测速工具过滤器
├── build.bat                    # 命令行构建脚本
└── README.md
```

## 构建

### 环境要求

- Windows 10 / 11
- Visual Studio 2022（或 MSVC 工具链）
- Windows SDK（10.0.26100.0 或兼容版本）

### 方式一：Visual Studio

直接打开 `NetSpeedMonitor.sln`，选择 **Release x64**，按 `F7` 构建。

### 方式二：命令行

以 **开发者命令提示符**（x64）运行：

```cmd
build.bat
```

输出文件：
- `NetSpeedMonitor.exe` — 主程序（约 60KB）
- `SpeedTest.exe` — 测速工具（约 30KB）

两个 exe 放在同一目录下，通过主程序右键菜单 > "网络测速" 启动。

## 使用

| 操作 | 说明 |
|---|---|
| 右键托盘图标 | 弹出菜单：显示/隐藏悬浮窗、鼠标穿透、开机自启、测速、设置、退出 |
| 双击托盘图标 | 切换悬浮窗显示 |
| 拖拽悬浮窗 | 移动位置，靠近边缘自动吸附 |
| 右键悬浮窗 | 弹出同上菜单 |
| 悬浮窗鼠标穿透 | 右键菜单开启后，点击可穿透到下层窗口 |

## 设置

设置保存在 `%LOCALAPPDATA%\NetSpeedMonitorCPP\settings.cfg`，包含：

| 设置项 | 默认值 | 范围 |
|---|---|---|
| 刷新间隔 | 2 秒 | 1-10 秒 |
| 透明度 | 60% | 50%-100% |
| 圆角半径 | 4 px | 0 或任意值 |
| 鼠标穿透 | 关 | 开/关 |
| 开机自启 | 关 | 开/关 |

## 技术栈

- **语言**: C++20
- **UI**: 纯 Win32 API（无 MFC / Qt 依赖）
- **网络监控**: `GetAdaptersAddresses` + `GetIfEntry2`（IP Helper API）
- **系统监控**: `GetSystemTimes`（CPU）+ `GlobalMemoryStatusEx`（内存）
- **测速**: `WinHTTP` 请求 NUAA 测速节点
- **配置**: `%LOCALAPPDATA%` 文本文件
- **自启**: 注册表 `HKCU\...\Run`
- **构建**: MSVC / Visual Studio 2022

## 免责声明

测速功能使用南京航空航天大学（NUAA）公开测速服务 `speed.nuaa.edu.cn`，仅用于个人网络性能测试，请勿滥用。
