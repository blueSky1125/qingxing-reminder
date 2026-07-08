#include "core/Scheduler.h"

#include "core/ReminderRepository.h"
#include "core/ReminderTask.h"
#include "ui/ReminderPopup.h"

#include <QDateTime>
#include <QTimer>

namespace reminder {

Scheduler::Scheduler(ReminderRepository* repo, ReminderPopup* popup, QObject* parent)
    : QObject(parent)
    , repo_(repo)
    , popup_(popup)
{
    timer_ = new QTimer(this);
    timer_->setInterval(1000);                     // 1 秒轮询粒度
    timer_->setTimerType(Qt::PreciseTimer);         // 优先精度，避免节流到 5% 误差
    connect(timer_, &QTimer::timeout, this, &Scheduler::onTick);

    connect(popup_, &ReminderPopup::popupClosed,
            this, &Scheduler::onPopupClosed);
    connect(popup_, &ReminderPopup::snoozeRequested,
            this, &Scheduler::onSnoozeRequested);
    connect(popup_, &ReminderPopup::acknowledged,
            this, &Scheduler::onAcknowledged);
}

Scheduler::~Scheduler() {
    stop();
}

void Scheduler::start() {
    // 启动时立即扫描一次（恢复进程重启后已到点的任务）
    scanDueTasks();
    pumpQueue();
    timer_->start();
}

void Scheduler::stop() {
    if (timer_) timer_->stop();
}

void Scheduler::refresh() {
    scanDueTasks();
    // 不主动 pumpQueue，避免打断当前弹窗；下一个 tick 会处理
}

void Scheduler::onTick() {
    scanDueTasks();
    if (activeTaskId_ < 0) {
        pumpQueue();
    }
}

void Scheduler::scanDueTasks() {
    const QDateTime now = QDateTime::currentDateTime();
    // 拉所有 pending 任务（数据量在百级，足够），过滤出已到点的
    const auto pending = repo_->listByStatus(ReminderTask::Status::Pending, 1000);
    for (const auto& t : pending) {
        if (!t.scheduledAt.isValid()) continue;
        if (t.scheduledAt > now) continue;
        if (!t.id.has_value()) continue;
        const int id = *t.id;

        // 防重：队列中已有 / 当前正在弹
        if (activeTaskId_ == id) continue;
        if (std::find(queue_.begin(), queue_.end(), id) != queue_.end()) continue;

        queue_.push_back(id);
    }
}

void Scheduler::pumpQueue() {
    if (activeTaskId_ >= 0) return;        // 已有弹窗在显示
    if (queue_.empty()) return;
    const int id = queue_.front();
    queue_.pop_front();
    showTask(id);
}

void Scheduler::showTask(int taskId) {
    auto t = repo_->findById(taskId);
    if (!t.has_value()) {
        // 任务被外部删除（sqlite3 工具/手动改库），跳过并继续弹下一个
        activeTaskId_ = -1;
        QTimer::singleShot(0, this, &Scheduler::pumpQueue);
        return;
    }
    if (t->status != ReminderTask::Status::Pending) {
        // 状态已变（并发 markDone 或外部改库），跳过并继续
        activeTaskId_ = -1;
        QTimer::singleShot(0, this, &Scheduler::pumpQueue);
        return;
    }
    if (!t->scheduledAt.isValid() || t->content.isEmpty()) {
        // 数据损坏（理论上不应该），直接丢弃这条，继续
        activeTaskId_ = -1;
        QTimer::singleShot(0, this, &Scheduler::pumpQueue);
        return;
    }
    activeTaskId_ = taskId;
    popup_->showTask(*t);
}

void Scheduler::onPopupClosed(int taskId) {
    if (activeTaskId_ == taskId) {
        activeTaskId_ = -1;
    }
    // 继续弹下一个
    QTimer::singleShot(0, this, &Scheduler::pumpQueue);
}

void Scheduler::onSnoozeRequested(int taskId, int minutes) {
    auto t = repo_->findById(taskId);
    if (!t.has_value()) return;

    // 关键：snooze 时把原任务 markDone（"已通过 snooze 处理过"），避免 onTick 反复扫到它重新弹窗。
    // 用户感知：原任务从"待提醒"消失（进入"已完成"），新任务按延后时间出现。
    repo_->markDone(taskId);

    // 创建一条新的延后任务
    ReminderTask nt;
    nt.content = t->content;
    nt.scheduledAt = QDateTime::currentDateTime().addSecs(minutes * 60);
    nt.createdAt = QDateTime::currentDateTime();
    nt.createdVia = t->createdVia;
    nt.status = ReminderTask::Status::Pending;
    nt.snoozeCount = t->snoozeCount + 1;

    const int newId = repo_->create(nt);
    Q_UNUSED(newId);
    refresh();
}

void Scheduler::onAcknowledged(int taskId) {
    repo_->markDone(taskId);
    refresh();
}

} // namespace reminder
