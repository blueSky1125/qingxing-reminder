#pragma once

#include <QObject>
#include <deque>

class QTimer;

namespace reminder {

class ReminderRepository;
class ReminderPopup;

// 调度器：1 秒轮询，到点把待办任务塞入弹窗队列；
// 弹窗关闭后弹出下一个；支持进程重启后从数据库恢复。
class Scheduler : public QObject {
    Q_OBJECT
public:
    Scheduler(ReminderRepository* repo, ReminderPopup* popup, QObject* parent = nullptr);
    ~Scheduler() override;

    void start();
    void stop();

    // 主动触发一次重扫（创建/删除/延后新任务后调用，让新任务尽快进入队列）
    void refresh();

private slots:
    void onTick();
    void onPopupClosed(int taskId);
    void onSnoozeRequested(int taskId, int minutes);
    void onAcknowledged(int taskId);

private:
    void scanDueTasks();
    void pumpQueue();
    void showTask(int taskId);

    ReminderRepository* repo_;
    ReminderPopup* popup_;
    QTimer* timer_ = nullptr;

    std::deque<int> queue_;
    int activeTaskId_ = -1;
};

} // namespace reminder
