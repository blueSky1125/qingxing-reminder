#pragma once

#include <QObject>

class QHttpServer;
class QTcpServer;

namespace reminder {

class ReminderRepository;
class Scheduler;
class TrayIcon;

// 本地 HTTP REST API 服务（仅绑 127.0.0.1:8732，无认证）。
// 供 agent（如 Claude Code）通过 HTTP 调用，管理待办任务。
//
// 接口（详见 docs/api.md）：
//   GET    /tasks                  列表（可选 ?status=pending|done&limit=N）
//   GET    /tasks/{id}             单条
//   POST   /tasks                  创建
//   PUT    /tasks/{id}             更新
//   DELETE /tasks/{id}             删除单条
//   DELETE /tasks?ids=1,2,3        批量删除
//   GET    /health                 健康检查
class HttpServer : public QObject {
    Q_OBJECT
public:
    HttpServer(ReminderRepository* repo, Scheduler* scheduler, TrayIcon* tray = nullptr, QObject* parent = nullptr);
    ~HttpServer() override;

    // 启动监听，失败抛 runtime_error。
    void start();

    // 停止监听
    void stop();

    // 监听地址/端口（启动后有效）
    QString endpoint() const;

private:
    ReminderRepository* repo_;
    Scheduler* scheduler_;
    TrayIcon* tray_ = nullptr;
    QHttpServer* server_ = nullptr;
    QTcpServer* tcpServer_ = nullptr;
    quint16 port_ = 0;
};

} // namespace reminder
