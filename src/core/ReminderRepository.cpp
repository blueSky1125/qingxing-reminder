#include "core/ReminderRepository.h"

#include <QMutexLocker>
#include <QString>
#include <QVariant>

#include <stdexcept>
#include <utility>

#include "sqlite3.h"

namespace reminder {

ReminderRepository::ReminderRepository(sqlite3* db, QObject* parent)
    : QObject(parent)
    , db_(db)
{
    if (!db_) {
        throw std::invalid_argument("ReminderRepository: db handle is null");
    }
}

ReminderRepository::~ReminderRepository() = default;

namespace {

// 时间 ↔ 毫秒整数（Unix epoch ms）转换
qint64 toMillis(const QDateTime& dt) {
    return dt.toMSecsSinceEpoch();
}

QDateTime fromMillis(qint64 ms) {
    return QDateTime::fromMSecsSinceEpoch(ms);
}

// 执行一个无返回结果的 prepared SQL，失败抛 runtime_error。
// 绑定参数用 sqlite3_bind_*。
class Stmt {
public:
    Stmt(sqlite3* db, const char* sql) {
        if (sqlite3_prepare_v2(db, sql, -1, &stmt_, nullptr) != SQLITE_OK) {
            const QString err = QString::fromUtf8(sqlite3_errmsg(db));
            throw std::runtime_error(QStringLiteral("prepare failed: %1 (sql=%2)")
                                         .arg(err, QString::fromUtf8(sql))
                                         .toStdString());
        }
    }
    ~Stmt() { if (stmt_) sqlite3_finalize(stmt_); }

    Stmt(const Stmt&) = delete;
    Stmt& operator=(const Stmt&) = delete;

    sqlite3_stmt* get() { return stmt_; }
    int step() {
        const int rc = sqlite3_step(stmt_);
        if (rc != SQLITE_DONE && rc != SQLITE_ROW) {
            const QString err = QString::fromUtf8(sqlite3_errmsg(sqlite3_db_handle(stmt_)));
            throw std::runtime_error(QStringLiteral("step failed: %1").arg(err).toStdString());
        }
        return rc;
    }

private:
    sqlite3_stmt* stmt_ = nullptr;
};

void bindText(sqlite3_stmt* s, int idx, const QString& v) {
    const QByteArray utf8 = v.toUtf8();
    sqlite3_bind_text(s, idx, utf8.constData(), utf8.size(), SQLITE_TRANSIENT);
}

void bindInt64(sqlite3_stmt* s, int idx, qint64 v) {
    sqlite3_bind_int64(s, idx, v);
}

void bindInt64OrNull(sqlite3_stmt* s, int idx, std::optional<qint64> v) {
    if (v.has_value()) {
        sqlite3_bind_int64(s, idx, *v);
    } else {
        sqlite3_bind_null(s, idx);
    }
}

} // namespace

ReminderTask ReminderRepository::rowToTask(sqlite3_stmt* stmt) const {
    ReminderTask t;
    t.id = sqlite3_column_int64(stmt, 0);

    const auto* content = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 1));
    t.content = QString::fromUtf8(content ? content : "");

    t.scheduledAt = fromMillis(sqlite3_column_int64(stmt, 2));
    t.createdAt   = fromMillis(sqlite3_column_int64(stmt, 3));

    const auto* viaUtf8 = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 4));
    t.createdVia = ReminderTask::createdViaFromString(QString::fromUtf8(viaUtf8 ? viaUtf8 : ""))
                       .value_or(ReminderTask::CreatedVia::Manual);

    const auto* statusUtf8 = reinterpret_cast<const char*>(sqlite3_column_text(stmt, 5));
    t.status = ReminderTask::statusFromString(QString::fromUtf8(statusUtf8 ? statusUtf8 : ""))
                   .value_or(ReminderTask::Status::Pending);

    t.snoozeCount = sqlite3_column_int(stmt, 6);

    if (sqlite3_column_type(stmt, 7) == SQLITE_NULL) {
        t.completedAt = std::nullopt;
    } else {
        t.completedAt = fromMillis(sqlite3_column_int64(stmt, 7));
    }
    return t;
}

int ReminderRepository::lastInsertId() {
    return static_cast<int>(sqlite3_last_insert_rowid(db_));
}

int ReminderRepository::create(ReminderTask task) {
    if (task.content.isEmpty()) {
        throw std::invalid_argument("ReminderRepository::create: content is empty");
    }
    if (!task.scheduledAt.isValid()) {
        throw std::invalid_argument("ReminderRepository::create: scheduledAt is invalid");
    }
    if (!task.createdAt.isValid()) {
        task.createdAt = QDateTime::currentDateTime();
    }

    constexpr const char* kSql = R"SQL(
        INSERT INTO reminders
            (content, scheduled_at, created_at, created_via, status, snooze_count, completed_at)
        VALUES (?, ?, ?, ?, ?, ?, ?)
    )SQL";

    int id = -1;
    {
        QMutexLocker lock(&mutex_);
        Stmt stmt(db_, kSql);
        bindText(stmt.get(), 1, task.content);
        bindInt64(stmt.get(), 2, toMillis(task.scheduledAt));
        bindInt64(stmt.get(), 3, toMillis(task.createdAt));
        bindText(stmt.get(), 4, ReminderTask::toString(task.createdVia));
        bindText(stmt.get(), 5, ReminderTask::toString(task.status));
        sqlite3_bind_int(stmt.get(), 6, task.snoozeCount);
        if (task.completedAt.has_value()) {
            bindInt64(stmt.get(), 7, toMillis(*task.completedAt));
        } else {
            sqlite3_bind_null(stmt.get(), 7);
        }
        stmt.step();
        id = lastInsertId();
    }  // 锁在这里释放
    // emit 必须在锁外：listByStatus 等读方法要再拿锁，QMutex 非递归，
    // 锁内同步 emit 会触发 reload → listByStatus → 二次 lock → 死锁
    emit dataChanged();
    return id;
}

bool ReminderRepository::update(const ReminderTask& task) {
    if (!task.id.has_value()) {
        throw std::invalid_argument("ReminderRepository::update: id is null");
    }

    constexpr const char* kSql = R"SQL(
        UPDATE reminders SET
            content      = ?,
            scheduled_at = ?,
            created_via  = ?,
            status       = ?,
            snooze_count = ?,
            completed_at = ?
        WHERE id = ?
    )SQL";

    bool ok = false;
    {
        QMutexLocker lock(&mutex_);
        Stmt stmt(db_, kSql);
        bindText(stmt.get(), 1, task.content);
        bindInt64(stmt.get(), 2, toMillis(task.scheduledAt));
        bindText(stmt.get(), 3, ReminderTask::toString(task.createdVia));
        bindText(stmt.get(), 4, ReminderTask::toString(task.status));
        sqlite3_bind_int(stmt.get(), 5, task.snoozeCount);
        if (task.completedAt.has_value()) {
            bindInt64(stmt.get(), 6, toMillis(*task.completedAt));
        } else {
            sqlite3_bind_null(stmt.get(), 6);
        }
        sqlite3_bind_int64(stmt.get(), 7, *task.id);
        stmt.step();
        ok = sqlite3_changes(db_) > 0;
    }
    if (ok) emit dataChanged();
    return ok;
}

bool ReminderRepository::remove(int id) {
    bool ok = false;
    {
        QMutexLocker lock(&mutex_);
        Stmt stmt(db_, "DELETE FROM reminders WHERE id = ?");
        sqlite3_bind_int64(stmt.get(), 1, id);
        stmt.step();
        ok = sqlite3_changes(db_) > 0;
    }
    if (ok) emit dataChanged();
    return ok;
}

int ReminderRepository::removeBatch(const std::vector<int>& ids) {
    if (ids.empty()) return 0;
    int n = 0;
    {
        QMutexLocker lock(&mutex_);

        // 拼 "?, ?, ?" 占位符
        QString placeholders;
        placeholders.reserve(ids.size() * 2);
        for (size_t i = 0; i < ids.size(); ++i) {
            if (i > 0) placeholders += QLatin1String(",");
            placeholders += QLatin1String("?");
        }
        const QString sql = QStringLiteral("DELETE FROM reminders WHERE id IN (%1)").arg(placeholders);

        Stmt stmt(db_, sql.toUtf8().constData());
        for (size_t i = 0; i < ids.size(); ++i) {
            sqlite3_bind_int64(stmt.get(), static_cast<int>(i + 1), ids[i]);
        }
        stmt.step();
        n = static_cast<int>(sqlite3_changes(db_));
    }
    if (n > 0) emit dataChanged();
    return n;
}

std::vector<ReminderTask> ReminderRepository::listByStatus(ReminderTask::Status status, int limit) {
    QMutexLocker lock(&mutex_);

    constexpr const char* kSql = R"SQL(
        SELECT id, content, scheduled_at, created_at, created_via, status, snooze_count, completed_at
        FROM reminders
        WHERE status = ?
        ORDER BY scheduled_at ASC
        LIMIT ?
    )SQL";

    Stmt stmt(db_, kSql);
    bindText(stmt.get(), 1, ReminderTask::toString(status));
    sqlite3_bind_int(stmt.get(), 2, limit);

    std::vector<ReminderTask> out;
    while (stmt.step() == SQLITE_ROW) {
        out.push_back(rowToTask(stmt.get()));
    }
    return out;
}

std::optional<ReminderTask> ReminderRepository::findById(int id) {
    QMutexLocker lock(&mutex_);

    constexpr const char* kSql = R"SQL(
        SELECT id, content, scheduled_at, created_at, created_via, status, snooze_count, completed_at
        FROM reminders
        WHERE id = ?
    )SQL";

    Stmt stmt(db_, kSql);
    sqlite3_bind_int64(stmt.get(), 1, id);

    if (stmt.step() == SQLITE_ROW) {
        return rowToTask(stmt.get());
    }
    return std::nullopt;
}

bool ReminderRepository::markDone(int id) {
    constexpr const char* kSql = R"SQL(
        UPDATE reminders SET
            status       = 'done',
            completed_at = ?
        WHERE id = ?
    )SQL";

    bool ok = false;
    {
        QMutexLocker lock(&mutex_);
        Stmt stmt(db_, kSql);
        bindInt64(stmt.get(), 1, toMillis(QDateTime::currentDateTime()));
        sqlite3_bind_int64(stmt.get(), 2, id);
        stmt.step();
        ok = sqlite3_changes(db_) > 0;
    }
    if (ok) emit dataChanged();
    return ok;
}

int ReminderRepository::clearAll() {
    int n = 0;
    {
        QMutexLocker lock(&mutex_);
        Stmt stmt(db_, "DELETE FROM reminders");
        stmt.step();
        n = static_cast<int>(sqlite3_changes(db_));
    }
    if (n > 0) emit dataChanged();
    return n;
}

} // namespace reminder
