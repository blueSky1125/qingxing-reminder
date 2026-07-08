#include "ui/TrayIcon.h"

#include "core/ReminderRepository.h"
#include "core/ReminderTask.h"
#include "platform/Win32TrayIcon.h"
#include "ui/AddReminderDialog.h"
#include "ui/MainWindow.h"

#include <QAction>
#include <QApplication>
#include <QCoreApplication>
#include <QCursor>
#include <QDateTime>
#include <QDir>
#include <QIcon>
#include <QMenu>
#include <QPainter>
#include <QPixmap>
#include <QPoint>
#include <QSettings>

namespace reminder {

namespace {

// 程序内自绘托盘图标（红色铃铛）—— 不依赖外部 .ico
HICON makeHIcon(int size) {
    QPixmap pix(size, size);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(QColor(255, 90, 90, 220));
    p.setPen(QPen(QColor(160, 30, 30), 1));
    p.drawRoundedRect(QRectF(2, 4, size - 4, size - 6), 4, 4);
    p.setBrush(QColor(220, 50, 50));
    p.drawEllipse(QRectF(size / 2 - 2, 2, 4, 4));
    return QIcon(pix).pixmap(size, size).toImage().toHICON();
}

}  // namespace

TrayIcon::TrayIcon(MainWindow* mainWindow, ReminderRepository* repo, QObject* parent)
    : QObject(parent)
    , mainWindow_(mainWindow)
    , repo_(repo)
{
    tray_ = new platform::Win32TrayIcon(this);
    tray_->show();
    tray_->setToolTip(L"\x5F3A\x63D0\x9192");  // 强提醒

    menu_ = new QMenu();
    actShow_ = menu_->addAction(QStringLiteral("📖 打开主界面"));
    actAdd_  = menu_->addAction(QStringLiteral("➕ 新增提醒"));
    menu_->addSeparator();

    // 开机自启动（不用 QAction::setCheckable，避免 Qt 给该项加独占的复选框列导致
    // 跟其他普通菜单项文字不对齐。改为文字前缀 "✓" / 空格 表达状态）
    actAutoStart_ = menu_->addAction(QString());
    refreshAutoStartAction();
    connect(actAutoStart_, &QAction::triggered, this, [this]() {
        const bool next = !isAutoStartEnabled();
        setAutoStartEnabled(next);
        refreshAutoStartAction();
    });

    menu_->addSeparator();
    actQuit_ = menu_->addAction(QStringLiteral("❌ 退出程序"));

    connect(actShow_, &QAction::triggered, this, &TrayIcon::onShowTriggered);
    connect(actAdd_,  &QAction::triggered, this, &TrayIcon::onAddTriggered);
    connect(actQuit_, &QAction::triggered, this, &TrayIcon::onQuitTriggered);
    connect(tray_, &platform::Win32TrayIcon::activated, this, &TrayIcon::onActivated);
    connect(tray_, &platform::Win32TrayIcon::contextMenuRequested, this, &TrayIcon::onContextMenuRequested);

    // 启动时不弹通知（用户明确要求）
}

TrayIcon::~TrayIcon() {
    if (tray_) tray_->hide();
}

void TrayIcon::onActivated() {
    onShowTriggered();
}

void TrayIcon::onContextMenuRequested() {
    if (menu_) {
        // 在托盘图标位置弹菜单
        QPoint p = QCursor::pos();
        menu_->popup(p);
    }
}

void TrayIcon::onShowTriggered() {
    if (!mainWindow_) return;
    mainWindow_->show();
    mainWindow_->raise();
    mainWindow_->activateWindow();
}

void TrayIcon::onAddTriggered() {
    showAddDialog();
}

void TrayIcon::onQuitTriggered() {
    emit quitRequested();
}

void TrayIcon::showAddDialog() {
    if (!mainWindow_) return;
    if (!addDialog_) addDialog_ = new AddReminderDialog(mainWindow_);
    if (addDialog_->exec() == QDialog::Accepted) {
        ReminderTask t;
        t.content = addDialog_->content();
        t.scheduledAt = addDialog_->scheduledAt();
        t.createdAt = QDateTime::currentDateTime();
        t.createdVia = ReminderTask::CreatedVia::Manual;
        t.status = ReminderTask::Status::Pending;
        const int id = repo_->create(t);
        Q_UNUSED(id);
        if (mainWindow_) mainWindow_->reload();
        showNotification(QStringLiteral("已新增"), t.content, 2500);
    }
}

void TrayIcon::showNotification(const QString& title, const QString& body, int msec) {
    if (!tray_) return;
    Q_UNUSED(msec);  // Win32 toast 自己控制时长
    // QString → wchar_t*
    const std::wstring wt = title.toStdWString();
    const std::wstring wb = body.toStdWString();
    tray_->showNotification(wt.c_str(), wb.c_str());
}

// 读 HKCU\Software\Microsoft\Windows\CurrentVersion\Run\ReminderApp
bool TrayIcon::isAutoStartEnabled() {
    QSettings reg(QStringLiteral(R"(HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Run)"),
                  QSettings::NativeFormat);
    return reg.contains(QStringLiteral("ReminderApp"));
}

// 写/删 Run 项。value 用引号包起来（路径含空格时 Windows 会正确解析）
void TrayIcon::setAutoStartEnabled(bool enable) {
    QSettings reg(QStringLiteral(R"(HKEY_CURRENT_USER\Software\Microsoft\Windows\CurrentVersion\Run)"),
                  QSettings::NativeFormat);
    if (enable) {
        // QDir::toNativeSeparators 把 / 转 \\；加引号处理空格
        const QString exePath = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
        const QString cmd = QStringLiteral("\"%1\"").arg(exePath);
        reg.setValue(QStringLiteral("ReminderApp"), cmd);
    } else {
        reg.remove(QStringLiteral("ReminderApp"));
    }
    reg.sync();
}

// 根据当前状态刷新菜单项文字（"✓ 开机自启动" / "   开机自启动"）
void TrayIcon::refreshAutoStartAction() {
    if (!actAutoStart_) return;
    actAutoStart_->setText(isAutoStartEnabled()
                               ? QStringLiteral("✓ 开机自启动")
                               : QStringLiteral("    开机自启动"));
}

} // namespace reminder
