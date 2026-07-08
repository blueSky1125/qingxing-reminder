#pragma once

#include <QDateTime>
#include <QString>
#include <optional>

namespace reminder {

// 任务数据模型（值类型，可拷贝）。
// 与 SQLite schema_v1 中的 reminders 表一一对应。
// 后续任务（DAO / API / UI）都通过这个结构体传递数据，避免到处传 QSqlQuery。
struct ReminderTask {
    enum class CreatedVia {
        Manual,
        Api,
    };

    enum class Status {
        Pending,
        Done,
    };

    std::optional<int> id;                  // 新建时为 null；DAO 写入后回填
    QString content;                        // 提醒内容
    QDateTime scheduledAt;                  // 预设提醒时间
    QDateTime createdAt;                    // 创建时间
    CreatedVia createdVia = CreatedVia::Manual;
    Status status = Status::Pending;
    int snoozeCount = 0;                    // 累计延后次数
    std::optional<QDateTime> completedAt;   // 完结时间；Pending 时为 null

    // 便利转换
    static QString toString(CreatedVia v) {
        return v == CreatedVia::Manual ? QStringLiteral("manual") : QStringLiteral("api");
    }
    static QString toString(Status s) {
        return s == Status::Pending ? QStringLiteral("pending") : QStringLiteral("done");
    }
    static std::optional<CreatedVia> createdViaFromString(const QString& s) {
        if (s == QLatin1String("manual")) return CreatedVia::Manual;
        if (s == QLatin1String("api"))    return CreatedVia::Api;
        return std::nullopt;
    }
    static std::optional<Status> statusFromString(const QString& s) {
        if (s == QLatin1String("pending")) return Status::Pending;
        if (s == QLatin1String("done"))    return Status::Done;
        return std::nullopt;
    }
};

} // namespace reminder
