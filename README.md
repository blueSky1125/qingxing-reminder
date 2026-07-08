# 轻醒 (Qingxing Reminder)

> 一个 Windows 11 上的轻量级、强制置顶、永远在线的桌面提醒工具。

轻醒解决一个具体的问题：**重要的提醒不会被错过**。

到了设定时间，应用会弹出一个 **全局置顶**（HWND_TOPMOST）的弹窗——穿透任何前台应用、全屏程序、专注模式、F11。弹窗上只有三个按钮：`10 分钟后提醒我` / `半小时后提醒我` / `我知道了`。

![主窗口](docs/screenshots/main-window.png)

![弹窗](docs/screenshots/popup.png)

## 核心特性

- 🪟 **强制置顶弹窗**：突破任何前台应用、全屏程序、锁屏后的专注模式
- ⏰ **1 秒精度调度**：内置 1 秒粒度的调度器，到点即弹（典型延迟 < 100 ms）
- 📋 **本地优先**：所有数据存本地 SQLite，**不联网、不上云**；卸载 = 删文件夹
- 🔌 **本地 HTTP API**：监听 `127.0.0.1:8732`，供 AI 助手（Claude Code 等）通过自然语言创建提醒
- 🎯 **托盘常驻**：仿微信逻辑，关主窗口 = 最小化到托盘；退出只能从托盘菜单
- 🚀 **开机自启动**：托盘右键菜单可一键开关（写 `HKCU\...\Run`）
- 🌙 **跨夜稳定**：7×24 后台运行，跨夜 / 待机唤醒 / 锁屏后任务仍能准时弹
- 💾 **零运行时依赖**：单 exe + 必要的 Qt DLL；不需要管理员权限

## 快速开始

### 方式一：使用预编译版本（推荐普通用户）

1. 下载最新 release：https://github.com/blueSky1125/qingxing-reminder/releases
2. 解压到任意目录（建议 `D:\轻醒\`）
3. 双击 `ReminderApp.exe`
4. 右下角托盘出现红色铃铛图标 → 完成

**卸载**：直接删除解压目录即可，无注册表残留。

### 方式二：从源码构建（开发者）

#### 依赖

- Windows 11 64-bit
- Visual Studio 2022（带 C++ 桌面开发组件）
- Qt 6.6+（MSVC 2022 64-bit，需勾选 `Qt Network` 和 `Qt Sql`）
- CMake 3.21+

#### 构建

```bash
# 配置
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 ^
      -DCMAKE_PREFIX_PATH="<你的 Qt 路径>/6.6.x/msvc2019_64"

# 编译
cmake --build build --config Release

# 产物
build/bin/Release/ReminderApp.exe
```

或者直接用脚本（已封装好）：

```powershell
.\build.ps1           # 配置 + 编译
.\release.ps1         # 编译 + 部署 Qt DLL + 打包到 release/
```

## 通过 HTTP API 创建提醒

应用启动后会在 `127.0.0.1:8732` 暴露 HTTP REST 接口（**仅本机** loopback，无认证）。典型场景：让 Claude Code 等 AI 助手用自然语言创建提醒。

### 最小示例

```bash
curl -X POST http://127.0.0.1:8732/tasks \
  -H "Content-Type: application/json; charset=utf-8" \
  -d '{"content":"喝水","scheduled_at":"2026-07-08T15:30:00+08:00"}'
```

### 接口

| 方法 | 路径 | 说明 |
| --- | --- | --- |
| GET | `/health` | 健康检查 |
| GET | `/tasks?status=pending\|done&limit=N` | 列表 |
| GET | `/tasks/{id}` | 单条 |
| POST | `/tasks` | 创建 |
| PUT | `/tasks/{id}` | 更新 |
| DELETE | `/tasks/{id}` | 删除单条 |
| DELETE | `/tasks?ids=1,2,3` | 批量删除 |

> **注意**：API 不做自然语言解析。调用方负责把"明天下午 4 点开会"解析成 `scheduled_at` 字段——这样应用本身保持极简、可预测。

完整接口与字段定义见 [`docs/api.md`](docs/api.md)。

### 时间格式

所有时间字段采用 ISO 8601 + 时区：`yyyy-MM-ddTHH:mm:sszzz`

例：`2026-07-08T15:30:00+08:00`（北京时间）

## 项目结构

```
src/
  main.cpp              # 入口
  app/                  # 应用主类、初始化顺序
  core/                 # 数据模型 / Repository / Scheduler / Database
  ui/                   # 主窗口 / 弹窗 / 列表项 / 添加对话框 / 托盘
  api/                  # HTTP REST 服务
  platform/             # Windows 原生封装：HWND_TOPMOST、Shell_NotifyIcon、托盘图标
third_party/
  sqlite3/              # SQLite amalgamation（静态链接进 exe）
resources/
  icons/                # 应用图标
  styles/               # QSS 样式
docs/
  api.md                # HTTP API 完整文档
  screenshots/          # README 截图
build.bat / build.ps1   # 构建脚本
release.bat / release.ps1# 打包脚本（拷 Qt DLL 到 release/）
CMakeLists.txt
```

## 架构亮点

### 1. 强制置顶弹窗

不走 Qt 的 QWidget::raise()（会被全屏程序盖住），直接调 Win32：

- `HWND_TOPMOST` + `SetWindowPos(..., SWP_NOACTIVATE | SWP_SHOWWINDOW)`
- 在弹窗自己的消息循环里定时重设 TOPMOST（防止某些游戏 / 演示软件把它压下）
- 弹窗独立窗口类（`ReminderPopup`），不挂在主窗口下 → 主窗口最小化也不影响弹窗

### 2. 调度器

- 1 秒精度的 `QTimer`，扫描所有 `pending` 任务
- 触发后立即 markDone / snooze（避免重弹）
- 进程启动时扫描过期任务 → 立即补弹（应对跨夜 / 关机 / 崩溃）

### 3. 托盘

- 不用 `QSystemTrayIcon`——Qt 6 在 Win11 上有 bug，托盘图标不显示
- 直接调 Win32 `Shell_NotifyIcon`，100% 可靠

### 4. SQLite 自管理

不通过 Qt 的 `QSQLite` 驱动，而是把 `sqlite3.c` 编译成静态库后直接调 C API。好处：

- 不依赖 Qt 的 SQL 框架
- 不被 Qt 的 moc 机制影响
- 体积更小、链接更干净

### 5. 本地 HTTP API

- 用 `Qt6::Network`（`QHttpServer`）做路由
- 仅 bind `127.0.0.1`，**绝不监听 0.0.0.0**
- 无认证（loopback 本来就安全）+ 无 CORS

## 已知限制

- 仅 Windows 11 64-bit（用了 `HWND_TOPMOST`、`Shell_NotifyIcon` 等 Win32 API）
- 应用必须保持运行才能弹窗
- 关机跨夜 = 错过；下次开机后如果 `scheduled_at` 已过，1 秒内会补弹
- 多用户：不支持；一个 Windows 用户一个轻醒实例

## 路线图

- [ ] 多语言（先做英文）
- [ ] 重复提醒（每天 / 每周 / cron）
- [ ] 提醒分类 + 颜色标签
- [ ] 简易任务依赖（A 完成后自动建 B）
- [ ] 桌面挂件模式（不弹窗，仅显示倒计时）

## 贡献

欢迎 PR。代码风格以现有文件为准（C++20 + Qt 习惯）。

提交前：

```bash
# 确认能编译
cmake --build build --config Release

# 跑起来基本功能
.\build\bin\Release\ReminderApp.exe
```

## 许可证

[MIT](LICENSE)

## 致谢

- Qt 6 (LGPL v3)
- SQLite (Public Domain)
- 需求规格见 [`Windows智能强制提醒软件需求规格说明书.md`](Windows智能强制提醒软件需求规格说明书.md)