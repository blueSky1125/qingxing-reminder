#pragma once

#include <QPixmap>

typedef struct HICON__* HICON;

namespace reminder::platform {

// 应用 logo：黄色铃铛（不同尺寸一处生成）。
// 用途：
//   - 主窗口顶部 logo
//   - 应用窗口图标 (setWindowIcon)
//   - 托盘图标 (Win32 HICON)
QPixmap makeAppIcon(int size);

// 生成 HICON（用于 Win32 Shell_NotifyIcon）
HICON makeAppHIcon(int size);

}  // namespace reminder::platform
