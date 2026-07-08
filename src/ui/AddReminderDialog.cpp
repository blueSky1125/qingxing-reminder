#include "ui/AddReminderDialog.h"

#include <QDateTime>
#include <QDateTimeEdit>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

namespace reminder {

AddReminderDialog::AddReminderDialog(QWidget* parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("新增提醒"));
    setModal(true);
    setMinimumSize(520, 280);
    resize(560, 320);

    setStyleSheet(R"QSS(
        * { color: #202020; }
        QDialog, QWidget { background: #fafafa; color: #202020; }
        QLabel { color: #202020; background: transparent; }
        QLineEdit, QDateTimeEdit {
            color: #202020; background: white;
            border: 1px solid #c0c0c0; border-radius: 4px;
            padding: 8px; font-size: 14px; min-height: 24px;
        }
        QPushButton {
            color: #202020; background: white;
            border: 1px solid #c0c0c0; border-radius: 4px;
            padding: 8px 24px; font-size: 14px; min-height: 32px;
        }
        QPushButton:hover { background: #f0f0f0; }
        QPushButton:pressed { background: #e0e0e0; }
        QPushButton:default {
            background: #0078d4; color: white; border: 1px solid #0078d4;
        }
        QPushButton:default:hover { background: #198ae6; }
    )QSS");

    contentEdit_ = new QLineEdit(this);
    contentEdit_->setPlaceholderText(QStringLiteral("例如：开蒙牛周会"));
    contentEdit_->setMaxLength(200);

    timeEdit_ = new QDateTimeEdit(QDateTime::currentDateTime().addSecs(3600), this);
    // 关键：不用 calendarPopup（弹日历只能选日期，时分不便编辑）
    // 用 spinbox 模式，可以直接点击时分字段上下调
    timeEdit_->setCalendarPopup(false);
    timeEdit_->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    timeEdit_->setMinimumDateTime(QDateTime::currentDateTime().addSecs(-86400));
    timeEdit_->setMinimumDate(QDate::currentDate().addYears(-1));
    timeEdit_->setMaximumDate(QDate::currentDate().addYears(5));

    errorLabel_ = new QLabel(this);
    errorLabel_->setStyleSheet(QStringLiteral("color: #c42b1c; background: transparent;"));
    errorLabel_->setVisible(false);

    buttons_ = new QDialogButtonBox(this);
    auto* okBtn = buttons_->addButton(QStringLiteral("确定"), QDialogButtonBox::AcceptRole);
    okBtn->setDefault(true);
    auto* cancelBtn = buttons_->addButton(QStringLiteral("取消"), QDialogButtonBox::RejectRole);
    connect(buttons_, &QDialogButtonBox::accepted, this, [this]() {
        const QString c = contentEdit_->text().trimmed();
        if (c.isEmpty()) {
            errorLabel_->setText(QStringLiteral("提醒内容不能为空"));
            errorLabel_->setVisible(true);
            return;
        }
        accept();
    });
    connect(buttons_, &QDialogButtonBox::rejected, this, &QDialog::reject);

    auto* form = new QFormLayout;
    form->setSpacing(16);
    form->setContentsMargins(8, 8, 8, 8);
    auto* contentLabel = new QLabel(QStringLiteral("提醒内容："), this);
    QFont clf = contentLabel->font();
    clf.setBold(true);
    contentLabel->setFont(clf);
    form->addRow(contentLabel, contentEdit_);

    auto* timeLabel = new QLabel(QStringLiteral("提醒时间："), this);
    QFont tlf = timeLabel->font();
    tlf.setBold(true);
    timeLabel->setFont(tlf);
    form->addRow(timeLabel, timeEdit_);

    // "快速选择"快捷按钮
    auto* quickBox = new QHBoxLayout;
    quickBox->setSpacing(8);
    auto makeQuick = [&](const QString& text, int minutes) -> QPushButton* {
        QPushButton* b = new QPushButton(text, this);
        b->setCursor(Qt::PointingHandCursor);
        connect(b, &QPushButton::clicked, this, [this, minutes]() {
            timeEdit_->setDateTime(QDateTime::currentDateTime().addSecs(minutes * 60));
        });
        return b;
    };
    quickBox->addWidget(new QLabel(QStringLiteral("快速："), this));
    quickBox->addWidget(makeQuick(QStringLiteral("5 分钟后"), 5));
    quickBox->addWidget(makeQuick(QStringLiteral("10 分钟后"), 10));
    quickBox->addWidget(makeQuick(QStringLiteral("30 分钟后"), 30));
    quickBox->addWidget(makeQuick(QStringLiteral("1 小时后"), 60));
    quickBox->addStretch(1);

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(24, 20, 24, 20);
    root->setSpacing(16);
    root->addLayout(form);
    root->addLayout(quickBox);
    root->addWidget(errorLabel_);
    root->addWidget(buttons_, 0, Qt::AlignRight);

    contentEdit_->setFocus();
}

void AddReminderDialog::setEditMode(const ReminderTask& task) {
    setWindowTitle(QStringLiteral("编辑提醒"));
    contentEdit_->setText(task.content);
    timeEdit_->setDateTime(task.scheduledAt);
    auto* okBtn = buttons_->button(QDialogButtonBox::StandardButton::Ok);
    if (okBtn) okBtn->setText(QStringLiteral("保存"));
}

QString AddReminderDialog::content() const {
    return contentEdit_->text().trimmed();
}

QDateTime AddReminderDialog::scheduledAt() const {
    return timeEdit_->dateTime();
}

void AddReminderDialog::reset() {
    // 清空字段（修 Bug：复用 dialog 时不重置导致显示旧数据）
    contentEdit_->clear();
    timeEdit_->setDateTime(QDateTime::currentDateTime().addSecs(3600));
    errorLabel_->setVisible(false);
    setWindowTitle(QStringLiteral("新增提醒"));
    auto* okBtn = buttons_->button(QDialogButtonBox::StandardButton::Ok);
    if (okBtn) okBtn->setText(QStringLiteral("确定"));
}

} // namespace reminder
