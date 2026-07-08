#pragma once

#include <QObject>

typedef struct HICON__* HICON;
typedef struct HWND__* HWND;

namespace reminder::platform {

// Win32 原生 Shell_NotifyIcon 托盘实现，绕开 Qt QSystemTrayIcon（Qt 6.11
// 在 Windows 11 上偶尔注册失败，导致通知区域看不到图标）。
class Win32TrayIcon : public QObject {
    Q_OBJECT
public:
    explicit Win32TrayIcon(QObject* parent = nullptr);
    ~Win32TrayIcon() override;

    // 设置托盘显示的图标
    bool setIcon(HICON hIcon);

    // 设置 hover 提示文字
    bool setToolTip(const wchar_t* tip);

    // 注册到系统托盘
    bool show();

    // 取消注册
    bool hide();

    // 弹气泡通知（Win10/11 通知中心）
    bool showNotification(const wchar_t* title, const wchar_t* body);

signals:
    // 鼠标左键单击托盘
    void activated();
    // 右键单击托盘
    void contextMenuRequested();

private:
    HWND messageWindow_ = nullptr;  // 收托盘消息的隐藏窗口
    bool added_ = false;
};

}  // namespace reminder::platform
