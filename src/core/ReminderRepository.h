#pragma once

#include "core/ReminderTask.h"

#include <QDateTime>
#include <QMutex>
#include <QObject>
#include <QString>

#include <optional>
#include <vector>

struct sqlite3;
struct sqlite3_stmt;

namespace reminder {

// 任务数据访问层。所有公开方法都是线程安全的（内部用 QMutex 串行化）。
// 读操作不加额外锁，但 SQLite WAL 模式下读不阻塞写。
// 任何写操作成功后都会 emit dataChanged()，UI 订阅即可自动刷新。
class ReminderRepository : public QObject {
    Q_OBJECT
public:
    explicit ReminderRepository(sqlite3* db, QObject* parent = nullptr);
    ~ReminderRepository() override;

    ReminderRepository(const ReminderRepository&) = delete;
    ReminderRepository& operator=(const ReminderRepository&) = delete;

    // 创建一个任务。返回新行的 id。
    int create(ReminderTask task);

    // 按 id 完整更新（content / scheduled_at / status / snooze_count / completed_at）。
    // id 必须存在，否则返回 false。
    bool update(const ReminderTask& task);

    // 按 id 删除。返回是否成功。
    bool remove(int id);

    // 批量删除（按 ids）。返回实际删除条数。
    int removeBatch(const std::vector<int>& ids);

    // 按状态查询，按 scheduled_at 升序。limit 默认 1000 防爆。
    std::vector<ReminderTask> listByStatus(ReminderTask::Status status, int limit = 1000);

    // 按 id 查询单个。找不到返回 std::nullopt。
    std::optional<ReminderTask> findById(int id);

    // 标记为完成（完结/点击"我知道了"时调用）。
    // 自动写入 completed_at = 当前时间。
    bool markDone(int id);

    // 全部清空（仅供测试；UI 上不会有这个按钮）。返回受影响行数。
    int clearAll();

signals:
    // 任何写操作完成后触发。订阅后调用 listByStatus 等重新拉数据即可。
    void dataChanged();

private:
    ReminderTask rowToTask(sqlite3_stmt* stmt) const;
    int lastInsertId();

    sqlite3* db_;
    mutable QMutex mutex_;
};

} // namespace reminder
