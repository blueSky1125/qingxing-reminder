#include "platform/Win32TrayIcon.h"

#include "platform/AppIcon.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>

#include <QCoreApplication>

namespace reminder::platform {

namespace {

constexpr UINT kTrayMsg = WM_USER + 1;
constexpr UINT kTrayId  = 1001;

// 简单的隐藏 message-only window 类
class MessageWindow {
public:
    static HWND create(HINSTANCE hInst) {
        static bool registered = false;
        if (!registered) {
            WNDCLASSEXW wc = {};
            wc.cbSize = sizeof(wc);
            wc.lpfnWndProc = wndProc;
            wc.hInstance = hInst;
            wc.lpszClassName = L"ReminderAppTrayMsgWnd";
            RegisterClassExW(&wc);
            registered = true;
        }
        return CreateWindowExW(0, L"ReminderAppTrayMsgWnd", L"", 0, 0, 0, 0, 0,
                               HWND_MESSAGE, nullptr, hInst, nullptr);
    }

private:
    static LRESULT CALLBACK wndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
        if (msg == kTrayMsg) {
            switch (LOWORD(lp)) {
            case WM_LBUTTONUP: {
                auto* tray = reinterpret_cast<Win32TrayIcon*>(GetWindowLongPtrW(h, GWLP_USERDATA));
                if (tray) emit tray->activated();
                return 0;
            }
            case WM_RBUTTONUP: {
                auto* tray = reinterpret_cast<Win32TrayIcon*>(GetWindowLongPtrW(h, GWLP_USERDATA));
                if (tray) emit tray->contextMenuRequested();
                return 0;
            }
            }
        }
        return DefWindowProcW(h, msg, wp, lp);
    }
};

}  // namespace

Win32TrayIcon::Win32TrayIcon(QObject* parent)
    : QObject(parent)
{
    HINSTANCE hInst = (HINSTANCE)GetModuleHandleW(nullptr);
    messageWindow_ = MessageWindow::create(hInst);
    if (messageWindow_) {
        SetWindowLongPtrW(messageWindow_, GWLP_USERDATA, (LONG_PTR)this);
    }
}

Win32TrayIcon::~Win32TrayIcon() {
    hide();
    if (messageWindow_) {
        DestroyWindow(messageWindow_);
        messageWindow_ = nullptr;
    }
}

bool Win32TrayIcon::setIcon(HICON hIcon) {
    if (!messageWindow_) return false;
    NOTIFYICONDATAW nid = {};
    nid.cbSize = sizeof(nid);
    nid.hWnd = messageWindow_;
    nid.uID = kTrayId;
    nid.uFlags = NIF_ICON;
    nid.hIcon = hIcon;
    return Shell_NotifyIconW(NIM_MODIFY, &nid) != 0;
}

bool Win32TrayIcon::setToolTip(const wchar_t* tip) {
    if (!messageWindow_) return false;
    NOTIFYICONDATAW nid = {};
    nid.cbSize = sizeof(nid);
    nid.hWnd = messageWindow_;
    nid.uID = kTrayId;
    nid.uFlags = NIF_TIP | NIF_SHOWTIP;
    wcsncpy_s(nid.szTip, tip, _TRUNCATE);
    return Shell_NotifyIconW(NIM_MODIFY, &nid) != 0;
}

bool Win32TrayIcon::show() {
    if (!messageWindow_ || added_) return added_;
    // 用应用自绘的黄色铃铛 logo
    HICON hIcon = makeAppHIcon(64);
    if (!hIcon) hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    NOTIFYICONDATAW nid = {};
    nid.cbSize = sizeof(nid);
    nid.hWnd = messageWindow_;
    nid.uID = kTrayId;
    nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_SHOWTIP;
    nid.uCallbackMessage = kTrayMsg;
    nid.hIcon = hIcon;
    wcsncpy_s(nid.szTip, L"\x8F7B\x9192", _TRUNCATE);  // 轻醒
    nid.uVersion = NOTIFYICON_VERSION_4;
    added_ = Shell_NotifyIconW(NIM_ADD, &nid) != 0;
    if (added_) {
        Shell_NotifyIconW(NIM_SETVERSION, &nid);
    }
    if (hIcon) DestroyIcon(hIcon);
    return added_;
}

bool Win32TrayIcon::hide() {
    if (!messageWindow_ || !added_) return true;
    NOTIFYICONDATAW nid = {};
    nid.cbSize = sizeof(nid);
    nid.hWnd = messageWindow_;
    nid.uID = kTrayId;
    added_ = !(Shell_NotifyIconW(NIM_DELETE, &nid) != 0);
    return !added_;
}

bool Win32TrayIcon::showNotification(const wchar_t* title, const wchar_t* body) {
    if (!messageWindow_ || !added_) return false;
    // 关键：nid.hIcon 必须设，否则 Windows 用系统默认（应用 16x16 小图标），
    // 即使有 NIIF_LARGE_ICON flag 也无效。
    // 256x256 是 Windows 通知气泡"大图标"模式的标准尺寸。
    static HICON bigIcon = makeAppHIcon(256);
    NOTIFYICONDATAW nid = {};
    nid.cbSize = sizeof(nid);
    nid.hWnd = messageWindow_;
    nid.uID = kTrayId;
    nid.uFlags = NIF_INFO | NIF_ICON;  // 同时更新 info 和 icon
    nid.hIcon = bigIcon;
    nid.dwInfoFlags = NIIF_INFO | NIIF_LARGE_ICON | NIIF_NOSOUND;
    wcsncpy_s(nid.szInfoTitle, title, _TRUNCATE);
    wcsncpy_s(nid.szInfo, body, _TRUNCATE);
    return Shell_NotifyIconW(NIM_MODIFY, &nid) != 0;
}

}  // namespace reminder::platform
