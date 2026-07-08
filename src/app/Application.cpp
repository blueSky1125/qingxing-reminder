#include "app/Application.h"

#include <QApplication>
#include <QDateTime>
#include <QStringList>
#include <QTextStream>

#include "api/HttpServer.h"
#include "core/Database.h"
#include "core/ReminderRepository.h"
#include "core/ReminderTask.h"
#include "core/Scheduler.h"
#include "ui/MainWindow.h"
#include "ui/ReminderPopup.h"
#include "ui/TrayIcon.h"

namespace reminder {

namespace {

// 任务 3 验证：跑一遍基础 CRUD，把结果回显到状态栏或日志。
// 任务 6/7 之后这个 smoke test 不再每启动跑——它只是开发期验证。
// 为保持可观察性，保留在源代码但仅当环境变量 REMINDERAPP_SMOKE_TEST=1 时执行。
QString runRepositorySmokeTest() {
    QString log;
    QTextStream out(&log);

    ReminderRepository repo(Database::instance().handle());
    ReminderTask t;
    t.content = QStringLiteral("脚手架测试任务");
    t.scheduledAt = QDateTime::currentDateTime().addSecs(3600);
    t.createdAt = QDateTime::currentDateTime();
    t.createdVia = ReminderTask::CreatedVia::Manual;
    const int newId = repo.create(t);
    out << "[1] create -> id=" << newId << "\n";

    const auto pending = repo.listByStatus(ReminderTask::Status::Pending);
    out << "[2] listByStatus(pending) -> " << pending.size() << " rows\n";

    const bool done = repo.markDone(newId);
    out << "[3] markDone(" << newId << ") -> " << (done ? "ok" : "fail") << "\n";

    if (auto found = repo.findById(newId)) {
        out << "[4] findById(" << newId << ") -> status="
            << ReminderTask::toString(found->status) << "\n";
    }

    const bool removed = repo.remove(newId);
    out << "[5] remove(" << newId << ") -> " << (removed ? "ok" : "fail") << "\n";
    return log;
}

} // namespace

struct Application::Impl {
    QApplication* qtApp = nullptr;
    ReminderRepository* repo = nullptr;
    ReminderPopup* popup = nullptr;
    Scheduler* scheduler = nullptr;
    MainWindow* mainWindow = nullptr;
    TrayIcon* tray = nullptr;
    HttpServer* http = nullptr;
};

Application::Application(QObject* parent)
    : QObject(parent)
    , d_(new Impl)
{
}

Application::~Application()
{
    delete d_;
}

int Application::run(int argc, char* argv[])
{
    d_->qtApp = new QApplication(argc, argv);
    d_->qtApp->setApplicationName(QStringLiteral("ReminderApp"));
    d_->qtApp->setOrganizationName(QStringLiteral("ReminderApp"));
    d_->qtApp->setQuitOnLastWindowClosed(false);  // 关键：托盘化后主窗口关闭不退出

    if (qEnvironmentVariableIsSet("REMINDERAPP_SMOKE_TEST")) {
        try {
            Database::instance().open();
            const QString log = runRepositorySmokeTest();
            qInfo().noquote() << "Repository smoke test:\n" << log;
        } catch (const std::exception& e) {
            qFatal("Smoke test failed: %s", e.what());
            return 1;
        }
    }

    try {
        Database::instance().open();
        d_->repo = new ReminderRepository(Database::instance().handle());
        d_->popup = new ReminderPopup();
        d_->scheduler = new Scheduler(d_->repo, d_->popup);
        d_->tray = new TrayIcon(/*mainWindow=*/nullptr, d_->repo, this);
        d_->mainWindow = new MainWindow(d_->repo, d_->scheduler, d_->popup, d_->tray);
        d_->tray->bindMainWindow(d_->mainWindow);
        d_->http = new HttpServer(d_->repo, d_->scheduler, d_->tray, this);
        d_->http->start();
        qInfo().noquote() << "HTTP API listening on" << d_->http->endpoint();
    } catch (const std::exception& e) {
        qFatal("Init failed: %s", e.what());
        return 1;
    }

    // 真退出信号：托盘"退出程序"或主窗口将来加"退出"按钮 → 退出事件循环
    connect(d_->tray, &TrayIcon::quitRequested,
            d_->qtApp, &QApplication::quit);
    connect(d_->mainWindow, &MainWindow::quitRequested,
            d_->qtApp, &QApplication::quit);

    // 不再弹"已隐藏到托盘"通知 —— 用户明确要求关主窗口时不弹气泡

    // 启动调度器
    d_->scheduler->start();

    // 首次显示主窗口
    d_->mainWindow->show();

    return d_->qtApp->exec();
}

} // namespace reminder
