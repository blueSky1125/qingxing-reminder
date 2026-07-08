#pragma once

#include "core/ReminderTask.h"

#include <QDateTime>
#include <QDialog>
#include <QString>

class QLineEdit;
class QDateTimeEdit;
class QDialogButtonBox;
class QLabel;

namespace reminder {

// 手动新增/编辑待办的对话框。
// 输入：内容 + 时间（默认 now+1h）。校验非空内容。
class AddReminderDialog : public QDialog {
    Q_OBJECT
public:
    explicit AddReminderDialog(QWidget* parent = nullptr);

    QString content() const;
    QDateTime scheduledAt() const;

    // 编辑模式：标题"编辑提醒" + 预填字段 + 默认按钮"保存"
    void setEditMode(const ReminderTask& task);

    // 重置回"新增"状态：清空字段、改标题、新增按钮文字。
    // 修 Bug：复用 dialog 时不调用此函数会显示上次的数据。
    void reset();

private:
    QLineEdit* contentEdit_ = nullptr;
    QDateTimeEdit* timeEdit_ = nullptr;
    QDialogButtonBox* buttons_ = nullptr;
    QLabel* errorLabel_ = nullptr;
};

} // namespace reminder
