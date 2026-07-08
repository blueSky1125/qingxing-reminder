#pragma once

#include <QObject>

class QAction;
class QMenu;
class QIcon;

namespace reminder {

class MainWindow;
class ReminderRepository;
class AddReminderDialog;

namespace platform { class Win32TrayIcon; }

// 系统托盘（仿微信逻辑），用 Win32 原生 Shell_NotifyIcon 实现
//（Qt 6.11 QSystemTrayIcon 在 Windows 11 上注册有 bug，托盘图标不可见）。
// - 左键单击：显示主窗口
// - 右键：弹菜单（打开主界面 / 新增提醒 / 退出程序）
// - 主窗口的关闭按钮只 hide() 到托盘
class TrayIcon : public QObject {
    Q_OBJECT
public:
    TrayIcon(MainWindow* mainWindow,
             ReminderRepository* repo,
             QObject* parent = nullptr);
    ~TrayIcon() override;

    void showAddDialog();
    void showNotification(const QString& title, const QString& body, int msec = 4000);
    // 主窗口构造顺序在 tray 之后时（避免循环依赖），调这个把窗口绑上
    void bindMainWindow(MainWindow* w) { mainWindow_ = w; }

signals:
    void quitRequested();

private slots:
    void onActivated();
    void onContextMenuRequested();
    void onShowTriggered();
    void onAddTriggered();
    void onQuitTriggered();

private:
    // 开机自启动：读 / 写 HKCU\Software\Microsoft\Windows\CurrentVersion\Run
    static bool isAutoStartEnabled();
    static void setAutoStartEnabled(bool enable);
    // 同步菜单项文字（"✓ 开机自启动" / "   开机自启动"）
    void refreshAutoStartAction();

    MainWindow* mainWindow_ = nullptr;
    ReminderRepository* repo_ = nullptr;
    AddReminderDialog* addDialog_ = nullptr;

    platform::Win32TrayIcon* tray_ = nullptr;
    QMenu* menu_ = nullptr;
    QAction* actShow_ = nullptr;
    QAction* actAdd_ = nullptr;
    QAction* actAutoStart_ = nullptr;
    QAction* actQuit_ = nullptr;
};

} // namespace reminder
