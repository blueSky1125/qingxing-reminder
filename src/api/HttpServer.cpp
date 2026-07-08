#include "api/HttpServer.h"

#include "core/ReminderRepository.h"
#include "core/ReminderTask.h"
#include "core/Scheduler.h"
#include "ui/TrayIcon.h"

#include <QDateTime>
#include <QHostAddress>
#include <QHttpServer>
#include <QHttpServerRequest>
#include <QHttpServerResponse>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QString>
#include <QStringList>
#include <QTcpServer>

#include <stdexcept>

namespace reminder {

namespace {

// ---------- JSON 转换辅助 ----------

QString toIsoString(const QDateTime& dt) {
    // 形如 "2026-07-03T10:30:00+08:00"
    return dt.toString(Qt::ISODateWithMs);
}

QDateTime fromIsoString(const QString& s) {
    // 兼容带毫秒 / 不带毫秒 / 带 Z / 带时区偏移
    QDateTime dt = QDateTime::fromString(s, Qt::ISODateWithMs);
    if (!dt.isValid()) dt = QDateTime::fromString(s, Qt::ISODate);
    return dt;
}

QJsonObject taskToJson(const ReminderTask& t) {
    QJsonObject o;
    if (t.id) o[QStringLiteral("id")] = *t.id;
    o[QStringLiteral("content")] = t.content;
    o[QStringLiteral("scheduled_at")] = toIsoString(t.scheduledAt);
    o[QStringLiteral("created_at")] = toIsoString(t.createdAt);
    o[QStringLiteral("created_via")] = ReminderTask::toString(t.createdVia);
    o[QStringLiteral("status")] = ReminderTask::toString(t.status);
    o[QStringLiteral("snooze_count")] = t.snoozeCount;
    if (t.completedAt) {
        o[QStringLiteral("completed_at")] = toIsoString(*t.completedAt);
    } else {
        o[QStringLiteral("completed_at")] = QJsonValue::Null;
    }
    return o;
}

// 错误响应构造
QHttpServerResponse errorResponse(QHttpServerResponse::StatusCode code,
                                  const QString& errCode,
                                  const QString& message) {
    QJsonObject o;
    o[QStringLiteral("error")] = errCode;
    o[QStringLiteral("message")] = message;
    const QByteArray body = QJsonDocument(o).toJson(QJsonDocument::Compact);
    const QByteArray mime = QByteArrayLiteral("application/json; charset=utf-8");
    return QHttpServerResponse(mime, body, code);
}

QHttpServerResponse jsonResponse(const QJsonValue& v,
                                  QHttpServerResponse::StatusCode code =
                                      QHttpServerResponse::StatusCode::Ok) {
    QJsonDocument doc;
    if (v.isArray()) doc.setArray(v.toArray());
    else if (v.isObject()) doc.setObject(v.toObject());
    const QByteArray body = doc.toJson(QJsonDocument::Compact);
    const QByteArray mime = QByteArrayLiteral("application/json; charset=utf-8");
    return QHttpServerResponse(mime, body, code);
}

// ---------- 解析辅助 ----------

std::optional<ReminderTask> parseTaskBody(const QJsonObject& body,
                                          bool requireAll) {
    ReminderTask t;
    t.createdAt = QDateTime::currentDateTime();
    t.createdVia = ReminderTask::CreatedVia::Api;
    t.status = ReminderTask::Status::Pending;

    if (!body.contains(QStringLiteral("content")) && requireAll) {
        return std::nullopt;
    }
    t.content = body.value(QStringLiteral("content")).toString(QString());

    if (requireAll && !body.contains(QStringLiteral("scheduled_at"))) {
        return std::nullopt;
    }
    if (body.contains(QStringLiteral("scheduled_at"))) {
        t.scheduledAt = fromIsoString(body.value(QStringLiteral("scheduled_at")).toString());
    }

    if (body.contains(QStringLiteral("snooze_count"))) {
        t.snoozeCount = body.value(QStringLiteral("snooze_count")).toInt(0);
    }
    if (body.contains(QStringLiteral("status"))) {
        const auto s = ReminderTask::statusFromString(
            body.value(QStringLiteral("status")).toString());
        if (s) t.status = *s;
    }
    if (body.contains(QStringLiteral("completed_at")) && !body.value(QStringLiteral("completed_at")).isNull()) {
        t.completedAt = fromIsoString(body.value(QStringLiteral("completed_at")).toString());
    }
    return t;
}

std::vector<int> parseIdsParam(const QString& csv) {
    std::vector<int> out;
    const auto parts = csv.split(QLatin1Char(','), Qt::SkipEmptyParts);
    for (const auto& p : parts) {
        bool ok = false;
        const int v = p.toInt(&ok);
        if (ok) out.push_back(v);
    }
    return out;
}

} // namespace

HttpServer::HttpServer(ReminderRepository* repo, Scheduler* scheduler, TrayIcon* tray, QObject* parent)
    : QObject(parent)
    , repo_(repo)
    , scheduler_(scheduler)
    , tray_(tray)
{
}

HttpServer::~HttpServer() {
    stop();
}

QString HttpServer::endpoint() const {
    return QStringLiteral("http://127.0.0.1:%1").arg(port_);
}

void HttpServer::start() {
    if (server_) return;  // 已启动

    server_ = new QHttpServer(this);

    // ---- 健康检查 ----
    server_->route(QStringLiteral("/health"), QHttpServerRequest::Method::Get,
        [](const QHttpServerRequest&) -> QHttpServerResponse {
            QJsonObject o;
            o[QStringLiteral("status")] = QStringLiteral("ok");
            return jsonResponse(o);
        });

    // ---- GET /tasks?status=pending|done&limit=N ----
    // 默认 status="all"：返所有（让 UI 端自己过滤）
    server_->route(QStringLiteral("/tasks"), QHttpServerRequest::Method::Get,
        [this](const QHttpServerRequest& req) -> QHttpServerResponse {
            const QUrlQuery query = req.query();
            int limit = 5000;
            if (query.hasQueryItem(QStringLiteral("limit"))) {
                bool ok = false;
                const int n = query.queryItemValue(QStringLiteral("limit")).toInt(&ok);
                if (ok && n > 0 && n <= 10000) limit = n;
            }
            std::optional<ReminderTask::Status> statusFilter;
            if (query.hasQueryItem(QStringLiteral("status"))) {
                const QString s = query.queryItemValue(QStringLiteral("status"));
                const auto parsed = ReminderTask::statusFromString(s);
                if (!parsed) return errorResponse(QHttpServerResponse::StatusCode::BadRequest,
                    QStringLiteral("bad_status"),
                    QStringLiteral("status must be 'pending', 'done', or omit for all"));
                statusFilter = *parsed;
            }
            QJsonArray arr;
            if (statusFilter.has_value()) {
                const auto tasks = repo_->listByStatus(*statusFilter, limit);
                for (const auto& t : tasks) arr.append(taskToJson(t));
            } else {
                // 全部：先 pending 再 done
                for (ReminderTask::Status s : {ReminderTask::Status::Pending, ReminderTask::Status::Done}) {
                    const auto tasks = repo_->listByStatus(s, limit);
                    for (const auto& t : tasks) arr.append(taskToJson(t));
                }
            }
            return jsonResponse(arr);
        });

    // ---- GET /tasks/{id} ----
    server_->route(QStringLiteral("/tasks/<arg>"), QHttpServerRequest::Method::Get,
        [this](const QString& idStr) -> QHttpServerResponse {
            bool ok = false;
            const int id = idStr.toInt(&ok);
            if (!ok) return errorResponse(QHttpServerResponse::StatusCode::BadRequest,
                QStringLiteral("bad_id"),
                QStringLiteral("id must be integer"));
            const auto t = repo_->findById(id);
            if (!t) return errorResponse(QHttpServerResponse::StatusCode::NotFound,
                QStringLiteral("not_found"),
                QStringLiteral("task not found"));
            return jsonResponse(taskToJson(*t));
        });

    // ---- POST /tasks  (body: { content, scheduled_at, snooze_count? }) ----
    server_->route(QStringLiteral("/tasks"), QHttpServerRequest::Method::Post,
        [this](const QHttpServerRequest& req) -> QHttpServerResponse {
            const auto doc = QJsonDocument::fromJson(req.body());
            if (!doc.isObject()) return errorResponse(
                QHttpServerResponse::StatusCode::BadRequest,
                QStringLiteral("bad_json"),
                QStringLiteral("body must be JSON object"));
            auto t = parseTaskBody(doc.object(), /*requireAll=*/true);
            if (!t) return errorResponse(QHttpServerResponse::StatusCode::BadRequest,
                QStringLiteral("bad_request"),
                QStringLiteral("content and scheduled_at are required"));
            if (t->content.isEmpty()) return errorResponse(
                QHttpServerResponse::StatusCode::BadRequest,
                QStringLiteral("invalid_content"),
                QStringLiteral("content must not be empty"));
            if (!t->scheduledAt.isValid()) return errorResponse(
                QHttpServerResponse::StatusCode::BadRequest,
                QStringLiteral("invalid_scheduled_at"),
                QStringLiteral("scheduled_at must be ISO 8601 with timezone, e.g. 2026-07-03T10:30:00+08:00"));

            const int newId = repo_->create(*t);
            if (scheduler_) scheduler_->refresh();
            const auto saved = repo_->findById(newId);
            // 弹 Win11 系统通知（与 UI "+ 新建提醒" 按钮保持一致）
            if (tray_ && saved) {
                tray_->showNotification(
                    QStringLiteral("已新增提醒"),
                    QStringLiteral("%1  ·  %2")
                        .arg(saved->content,
                             saved->scheduledAt.toString(QStringLiteral("MM-dd HH:mm"))));
            }
            return jsonResponse(saved ? taskToJson(*saved) : QJsonObject(),
                                QHttpServerResponse::StatusCode::Created);
        });

    // ---- PUT /tasks/{id}  (body: 任一字段) ----
    server_->route(QStringLiteral("/tasks/<arg>"), QHttpServerRequest::Method::Put,
        [this](const QString& idStr, const QHttpServerRequest& req) -> QHttpServerResponse {
            bool ok = false;
            const int id = idStr.toInt(&ok);
            if (!ok) return errorResponse(QHttpServerResponse::StatusCode::BadRequest,
                QStringLiteral("bad_id"),
                QStringLiteral("id must be integer"));
            auto existing = repo_->findById(id);
            if (!existing) return errorResponse(QHttpServerResponse::StatusCode::NotFound,
                QStringLiteral("not_found"),
                QStringLiteral("task not found"));

            const auto doc = QJsonDocument::fromJson(req.body());
            if (!doc.isObject()) return errorResponse(
                QHttpServerResponse::StatusCode::BadRequest,
                QStringLiteral("bad_json"),
                QStringLiteral("body must be JSON object"));
            auto patch = parseTaskBody(doc.object(), /*requireAll=*/false);
            if (!patch) return errorResponse(QHttpServerResponse::StatusCode::BadRequest,
                QStringLiteral("bad_request"),
                QStringLiteral("invalid body"));

            if (doc.object().contains(QStringLiteral("content"))) {
                if (patch->content.isEmpty()) return errorResponse(
                    QHttpServerResponse::StatusCode::BadRequest,
                    QStringLiteral("invalid_content"),
                    QStringLiteral("content must not be empty"));
                existing->content = patch->content;
            }
            if (doc.object().contains(QStringLiteral("scheduled_at"))) {
                if (!patch->scheduledAt.isValid()) return errorResponse(
                    QHttpServerResponse::StatusCode::BadRequest,
                    QStringLiteral("invalid_scheduled_at"),
                    QStringLiteral("scheduled_at must be ISO 8601"));
                existing->scheduledAt = patch->scheduledAt;
            }
            if (doc.object().contains(QStringLiteral("snooze_count"))) {
                existing->snoozeCount = patch->snoozeCount;
            }
            if (doc.object().contains(QStringLiteral("status"))) {
                existing->status = patch->status;
            }
            if (doc.object().contains(QStringLiteral("completed_at"))) {
                existing->completedAt = patch->completedAt;
            }

            const bool ok2 = repo_->update(*existing);
            if (!ok2) return errorResponse(QHttpServerResponse::StatusCode::InternalServerError,
                QStringLiteral("update_failed"),
                QStringLiteral("update failed"));
            if (scheduler_) scheduler_->refresh();
            const auto updated = repo_->findById(id);
            return jsonResponse(updated ? taskToJson(*updated) : QJsonObject());
        });

    // ---- DELETE /tasks/{id} ----
    server_->route(QStringLiteral("/tasks/<arg>"), QHttpServerRequest::Method::Delete,
        [this](const QString& idStr) -> QHttpServerResponse {
            bool ok = false;
            const int id = idStr.toInt(&ok);
            if (!ok) return errorResponse(QHttpServerResponse::StatusCode::BadRequest,
                QStringLiteral("bad_id"),
                QStringLiteral("id must be integer"));
            const bool removed = repo_->remove(id);
            if (!removed) return errorResponse(QHttpServerResponse::StatusCode::NotFound,
                QStringLiteral("not_found"),
                QStringLiteral("task not found"));
            if (scheduler_) scheduler_->refresh();
            QJsonObject o;
            o[QStringLiteral("ok")] = true;
            o[QStringLiteral("id")] = id;
            return jsonResponse(o);
        });

    // ---- DELETE /tasks?ids=1,2,3  (批量) ----
    server_->route(QStringLiteral("/tasks"), QHttpServerRequest::Method::Delete,
        [this](const QHttpServerRequest& req) -> QHttpServerResponse {
            const QUrlQuery query = req.query();
            if (!query.hasQueryItem(QStringLiteral("ids"))) {
                return errorResponse(QHttpServerResponse::StatusCode::BadRequest,
                    QStringLiteral("missing_ids"),
                    QStringLiteral("query string 'ids' required, e.g. ids=1,2,3"));
            }
            const auto ids = parseIdsParam(query.queryItemValue(QStringLiteral("ids")));
            if (ids.empty()) {
                return errorResponse(QHttpServerResponse::StatusCode::BadRequest,
                    QStringLiteral("empty_ids"),
                    QStringLiteral("ids must contain at least one integer"));
            }
            const int n = repo_->removeBatch(ids);
            if (scheduler_) scheduler_->refresh();
            QJsonObject o;
            o[QStringLiteral("ok")] = true;
            o[QStringLiteral("deleted")] = n;
            return jsonResponse(o);
        });

    // 监听 127.0.0.1:8732（冷门端口，降低冲突）
    constexpr quint16 kPort = 8732;
    tcpServer_ = new QTcpServer(this);
    if (!tcpServer_->listen(QHostAddress::LocalHost, kPort)) {
        const QString err = tcpServer_->errorString();
        delete server_;
        server_ = nullptr;
        delete tcpServer_;
        tcpServer_ = nullptr;
        throw std::runtime_error(
            QStringLiteral("HTTP server failed to listen on 127.0.0.1:%1: %2")
                .arg(kPort).arg(err).toStdString());
    }
    if (!server_->bind(tcpServer_)) {
        delete server_;
        server_ = nullptr;
        delete tcpServer_;
        tcpServer_ = nullptr;
        throw std::runtime_error(
            QStringLiteral("QHttpServer failed to bind to QTcpServer").toStdString());
    }
    port_ = kPort;
}

void HttpServer::stop() {
    if (server_) {
        server_->disconnect();
        delete server_;
        server_ = nullptr;
    }
    if (tcpServer_) {
        tcpServer_->close();
        delete tcpServer_;
        tcpServer_ = nullptr;
    }
    port_ = 0;
}

} // namespace reminder
