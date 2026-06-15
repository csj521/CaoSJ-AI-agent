# Caosj AI AGENT

<p align="center">
  <img src="resources/icons/app-icon.png" width="128" alt="Caosj AI AGENT">
</p>

<p align="center">
  <strong>Claude Code 桌面终端 — 基于 Qt 6.8 的 Windows 桌面 GUI 应用</strong>
</p>

<p align="center">
  一键下载配置 Claude Code | 三套 iOS 简约主题 | 多标签会话 | 鼠标点击选项
</p>

---

## 功能特性

| 功能 | 说明 |
|------|------|
| 🖥️ **桌面终端** | Qt 6.8 GUI，非 TUI/Console，完整窗口框架 |
| 📥 **一键安装** | 支持 npm / WinGet / 原生脚本 三种方式安装 Claude Code |
| ⚙️ **图形配置** | 环境变量、API 密钥、Base URL、模型选择可视化编辑 |
| 🎨 **三套主题** | ☀️ 暖白 iOS / ☁️ 极简白 iOS / 🌙 暗黑 iOS |
| 📑 **多标签会话** | 支持多个 Claude Code 会话并行运行 |
| 🖱️ **鼠标交互** | 点击选项、悬停高亮提示 |
| 📂 **工作区选择** | 一键选择文件夹作为 Claude 工作目录 |

## 截图

*（运行截图待补充）*

## 系统要求

- Windows 10 1809+ (Build 17763+)
- 或 Windows 11

首次运行需安装 Claude Code（应用内提供一键安装）。

## 下载安装

### 方式一：下载 Release（推荐）

前往 [Releases](https://github.com/csj521/CaoSJ-AI-agent/releases) 下载最新版本 `CaosjAI.zip`，解压后双击 `CaosjAI.exe` 即可运行。

### 方式二：从源码构建

**环境要求：**
- Visual Studio 2022 (MSVC)
- CMake 3.28+
- Qt 6.8.3 (MSVC 2022 64-bit)

**构建步骤：**
```powershell
# 激活 MSVC 环境
& "E:\c#\VC\Auxiliary\Build\vcvarsall.bat" x64

# 配置
cmake -B build -G "Visual Studio 17 2022" -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/msvc2022_64

# 编译
cmake --build build --config Release

# 部署 Qt DLL
C:/Qt/6.8.3/msvc2022_64/bin/windeployqt.exe build/bin/Release/CaosjAI.exe
```

## 项目结构

```
CaosjAI/
├── CMakeLists.txt              # 顶层 CMake
├── resources/
│   ├── icons/                  # SF Symbols 风格 SVG 图标
│   └── themes/                 # 三套 iOS QSS 主题
│       ├── warm-white.qss      # 暖白 iOS
│       ├── minimal-white.qss   # 极简白 iOS
│       └── dark-ios.qss        # 暗黑 iOS
└── src/
    ├── main.cpp                # 入口
    ├── app/Application         # 应用初始化 & 主题加载
    ├── ui/
    │   ├── MainWindow          # 主窗口：工具栏、标签页、菜单
    │   ├── TerminalWidget      # 终端显示 + 底部输入栏
    │   ├── SessionTabWidget    # 多标签管理
    │   ├── InputLineEdit       # 命令历史输入框
    │   ├── SettingsDialog      # 配置对话框（含主题选择器）
    │   └── InstallerDialog     # 一键安装对话框
    ├── core/
    │   ├── TerminalProcess     # 进程管理 (ConPTY + QProcess)
    │   ├── AnsiParser          # ANSI/VT100 转义码状态机
    │   ├── SessionManager      # 多会话生命周期
    │   ├── SettingsManager     # ~/.claude/settings.json 读写
    │   ├── InstallManager      # Claude Code 安装管理
    │   ├── ThemeManager        # 主题切换单例
    │   └── PlatformUtils       # Windows 平台工具函数
    └── models/
        └── SettingsModel       # 数据结构定义
```

## 快捷键

| 快捷键 | 功能 |
|--------|------|
| `Ctrl+T` | 新建会话 |
| `Ctrl+W` | 关闭当前标签 |
| `Ctrl+L` | 清屏 |
| `Ctrl+,` | 打开设置 |
| `↑↓` | 命令历史 |

## 技术栈

- **语言**: C++20
- **UI 框架**: Qt 6.8.3 (Widgets)
- **终端**: Windows ConPTY (Pseudo Console) + QProcess fallback
- **构建**: CMake 4.3 + MSVC 2022
- **序列化**: QJsonDocument

## License

MIT License

## 作者

**Caosj** — [GitHub](https://github.com/csj521)

---

<p align="center">Made with ❤️ using Qt 6 & C++20</p>
