#pragma once

namespace reminder::platform {

// Windows 原生 API 工具：把某个 QWidget 的原生窗口句柄置顶为 HWND_TOPMOST。
// 当前实现仅在 Windows 下有意义；本项目目标平台就是 Windows 11。
//
// 用法：forceTopMost(reinterpret_cast<void*>(widget->winId()));
//      其中 widget->winId() 返回 WId，在 Win 上等价于 HWND。
void forceTopMost(void* hwnd);

} // namespace reminder::platform
