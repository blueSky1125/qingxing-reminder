#pragma once

#include <QString>
#include <memory>

struct sqlite3;

namespace reminder {

// 数据库管理器：负责打开 exe 同目录的 data.db、初始化 schema、执行迁移。
// 单例（应用生命周期内一个进程对应一个数据库连接）。
// 线程模型：所有方法必须在主线程调用；任务 3 起的 DAO 在内部加锁。
class Database {
public:
    static Database& instance();

    // 打开数据库，文件路径为 exe 同目录 data.db。
    // 首次启动会自动跑迁移脚本创建表结构。
    // 失败抛 std::runtime_error。
    void open();

    // 关闭连接。析构时自动调用。
    void close();

    // 当前已打开的数据库句柄（供 DAO 使用，任务 3 起使用）。
    sqlite3* handle() const { return db_; }

    // 当前 schema 版本号。
    int schemaVersion() const { return schemaVersion_; }

private:
    Database() = default;
    ~Database();
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    void runMigrations();

    sqlite3* db_ = nullptr;
    int schemaVersion_ = 0;
};

} // namespace reminder
