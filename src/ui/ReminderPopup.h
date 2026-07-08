#pragma once

#include "core/ReminderTask.h"

#include <QWidget>

class QLabel;
class QPushButton;

namespace reminder {

// 全局强制弹窗。
// - Qt::WindowStaysOnTopHint + Windows SetWindowPos(HWND_TOPMOST) 双重置顶
// - 固定三按钮：10 分钟后 / 30 分钟后 / 我知道了
// - 关闭只能通过三个按钮（不可被普通窗口遮挡；无最小化按钮）
// - 故意不加超时兜底：弹窗弹出后必须由用户主动点按钮关闭，避免错过提醒
class ReminderPopup : public QWidget {
    Q_OBJECT
public:
    explicit ReminderPopup(QWidget* parent = nullptr);
    ~ReminderPopup() override;

    // 显示某个任务的弹窗。重复调用会替换当前内容。
    void showTask(const ReminderTask& task);

signals:
    // 用户点击"10 分钟后"或"30 分钟后"
    void snoozeRequested(int taskId, int minutes);

    // 用户点击"我知道了"
    void acknowledged(int taskId);

    // 弹窗已关闭（任何原因都发；用于调度器推进队列）
    void popupClosed(int taskId);

protected:
    void closeEvent(QCloseEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;

private:
    void setupUi();
    void applyTopMost();

    QLabel* subtitleLabel_ = nullptr;
    QLabel* contentLabel_ = nullptr;
    QLabel* timeLabel_ = nullptr;
    QPushButton* btnSnooze10_ = nullptr;
    QPushButton* btnSnooze30_ = nullptr;
    QPushButton* btnAck_ = nullptr;

    int currentTaskId_ = -1;
    bool programmaticClose_ = false;  // 区分用户主动关闭 vs 按按钮关闭
};

} // namespace reminder
