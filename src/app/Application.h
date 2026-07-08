#pragma once

#include <QObject>

namespace reminder {

// 应用主类：负责启动 Qt 应用、初始化各子系统、进入事件循环。
// 后续阶段会在这里依次挂上：数据库初始化、调度器、托盘、HTTP API、弹窗。
class Application : public QObject {
    Q_OBJECT
public:
    explicit Application(QObject* parent = nullptr);
    ~Application() override;

    int run(int argc, char* argv[]);

private:
    struct Impl;
    Impl* d_;
};

} // namespace reminder
