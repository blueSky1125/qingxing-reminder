#include "platform/WindowsTopmost.h"

#include <windows.h>   // 始终包含；本文件只会在 Windows 编译

namespace reminder::platform {

void forceTopMost(void* hwnd) {
    if (!hwnd) return;
    // HWND_TOPMOST 把窗口置顶到 Z 序最前，并在新窗口出现时仍然保持
    // SWP_NOMOVE | SWP_NOSIZE 不改变位置/大小
    // SWP_NOACTIVATE 不抢焦点（避免弹窗打断用户当前操作）
    ::SetWindowPos(static_cast<HWND>(hwnd),
                   HWND_TOPMOST,
                   0, 0, 0, 0,
                   SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

} // namespace reminder::platform
