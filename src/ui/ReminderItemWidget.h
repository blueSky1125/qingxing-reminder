#pragma once

#include "core/ReminderTask.h"

#include <QWidget>

class QLabel;
class QToolButton;
class QPushButton;

namespace reminder {

// 待办/已完成列表里的单条卡片。
// - 圆形彩色图标（emoji 居中）+ 中间（标题/时间/状态徽章）+ 右侧操作按钮
// - pending 模式：编辑按钮
// - done 模式：无操作按钮
class ReminderItemWidget : public QWidget {
    Q_OBJECT
public:
    enum class Mode {
        Pending,
        Done,
    };

    explicit ReminderItemWidget(const ReminderTask& task, Mode mode, QWidget* parent = nullptr);

    int taskId() const { return taskId_; }

signals:
    void editClicked(int taskId);
    void deleteClicked(int taskId);
    void completedClicked(int taskId);

private:
    void setupUi();

    int taskId_;
    Mode mode_;
    QLabel* iconLabel_ = nullptr;
    QLabel* titleLabel_ = nullptr;
    QLabel* metaLabel_ = nullptr;
    QPushButton* btnComplete_ = nullptr;  // 仅 pending 模式
    QPushButton* btnEdit_ = nullptr;     // 仅 pending 模式
    QPushButton* btnDelete_ = nullptr;
};

} // namespace reminder
