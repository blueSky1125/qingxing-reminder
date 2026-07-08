#include "core/Database.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <stdexcept>

#include "sqlite3.h"

namespace reminder {

namespace {

// 数据库文件名：固定 data.db，放在 exe 同目录。
QString dbFilePath() {
    const QString exeDir = QCoreApplication::applicationDirPath();
    return QDir(exeDir).filePath(QStringLiteral("data.db"));
}

// 用 PRAGMA user_version 读/写当前 schema 版本。
// 0 表示尚未初始化。
int readUserVersion(sqlite3* db) {
    int version = 0;
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db, "PRAGMA user_version;", -1, &stmt, nullptr) != SQLITE_OK) {
        return 0;
    }
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        version = sqlite3_column_int(stmt, 0);
    }
    sqlite3_finalize(stmt);
    return version;
}

// 当前 schema 版本号。修改此值时需要同步追加迁移分支到 runMigrations()。
constexpr int kCurrentSchemaVersion = 1;

void writeUserVersion(sqlite3* db, int version) {
    // PRAGMA 不支持参数绑定，必须用字符串拼接。
    // 防御：拒绝非正值或超过已知最大版本号的值，避免 data.db 被外部篡改后构造恶意 SQL。
    if (version < 1 || version > kCurrentSchemaVersion) {
        throw std::runtime_error(
            QStringLiteral("refusing to write user_version=%1 (valid range [1, %2])")
                .arg(version).arg(kCurrentSchemaVersion).toStdString());
    }
    const QString sql = QStringLiteral("PRAGMA user_version = %1;").arg(version);
    sqlite3_exec(db, sql.toUtf8().constData(), nullptr, nullptr, nullptr);
}

const char* const kSchemaV1 = R"SQL(
CREATE TABLE IF NOT EXISTS reminders (
    id            INTEGER PRIMARY KEY AUTOINCREMENT,
    content       TEXT    NOT NULL CHECK (length(content) > 0),
    scheduled_at  INTEGER NOT NULL,
    created_at    INTEGER NOT NULL,
    created_via   TEXT    NOT NULL CHECK (created_via IN ('manual', 'api')),
    status        TEXT    NOT NULL DEFAULT 'pending'
                          CHECK (status IN ('pending', 'done')),
    snooze_count  INTEGER NOT NULL DEFAULT 0,
    completed_at  INTEGER
);

CREATE INDEX IF NOT EXISTS idx_reminders_status_scheduled
    ON reminders(status, scheduled_at);

-- pending 任务按时序查询的覆盖索引
CREATE INDEX IF NOT EXISTS idx_reminders_pending
    ON reminders(scheduled_at)
    WHERE status = 'pending';
)SQL";

void execSql(sqlite3* db, const char* sql) {
    char* errMsg = nullptr;
    if (sqlite3_exec(db, sql, nullptr, nullptr, &errMsg) != SQLITE_OK) {
        const QString msg = QString::fromUtf8(errMsg ? errMsg : "unknown error");
        sqlite3_free(errMsg);
        throw std::runtime_error(QStringLiteral("SQL exec failed: %1").arg(msg).toStdString());
    }
}

} // namespace

Database& Database::instance() {
    static Database inst;
    return inst;
}

Database::~Database() {
    close();
}

void Database::open() {
    if (db_) {
        return; // 已打开
    }

    const QString path = dbFilePath();
    if (sqlite3_open(path.toUtf8().constData(), &db_) != SQLITE_OK) {
        const QString msg = QString::fromUtf8(sqlite3_errmsg(db_));
        sqlite3_close(db_);
        db_ = nullptr;
        throw std::runtime_error(QStringLiteral("open db failed: %1 (path=%2)").arg(msg, path).toStdString());
    }

    // 外键 + WAL 模式：提升并发写性能，崩溃恢复友好
    execSql(db_, "PRAGMA foreign_keys = ON;");
    execSql(db_, "PRAGMA journal_mode = WAL;");
    execSql(db_, "PRAGMA synchronous = NORMAL;");

    runMigrations();
}

void Database::close() {
    if (db_) {
        sqlite3_close(db_);
        db_ = nullptr;
    }
}

void Database::runMigrations() {
    schemaVersion_ = readUserVersion(db_);

    if (schemaVersion_ < 1) {
        execSql(db_, kSchemaV1);
        writeUserVersion(db_, 1);
        schemaVersion_ = 1;
    }

    // 后续版本按 v2 / v3 ... 累加
    // if (schemaVersion_ < 2) { ... writeUserVersion(db_, 2); schemaVersion_ = 2; }

    if (schemaVersion_ != kCurrentSchemaVersion) {
        throw std::runtime_error(
            QStringLiteral("schema version mismatch: db=%1, expected=%2")
                .arg(schemaVersion_).arg(kCurrentSchemaVersion)
                .toStdString());
    }
}

} // namespace reminder
