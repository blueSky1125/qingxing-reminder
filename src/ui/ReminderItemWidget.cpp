#include "ui/ReminderItemWidget.h"

#include "core/ReminderTask.h"

#include <QChar>
#include <QCheckBox>
#include <QDateTime>
#include <QFont>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QString>
#include <QStringList>
#include <QToolButton>
#include <QVBoxLayout>

namespace reminder {

namespace {

int hashString(const QString& s, int mod) {
    int h = 0;
    for (QChar c : s) {
        h = (h * 31 + c.unicode()) & 0x7fffffff;
    }
    return h % mod;
}

struct IconSpec {
    QString emoji;
    QString bg;
    QString fg;
};

// 候选图标库：内容 hash 决定选哪个
static const IconSpec kPendingIcons[] = {
    {QString::fromUtf8("\xF0\x9F\x93\x9D"), QStringLiteral("#dbeafe"), QStringLiteral("#1d4ed8")},  // 📝 蓝
    {QString::fromUtf8("\xF0\x9F\x92\xBC"), QStringLiteral("#fce7f3"), QStringLiteral("#be185d")},  // 💼 粉
    {QString::fromUtf8("\xF0\x9F\x93\x9E"), QStringLiteral("#fef3c7"), QStringLiteral("#b45309")},  // 📞 橙
    {QString::fromUtf8("\xF0\x9F\x8F\x83"), QStringLiteral("#d1fae5"), QStringLiteral("#047857")},  // 🏃 绿
    {QString::fromUtf8("\xF0\x9F\x8D\xB5"), QStringLiteral("#ede9fe"), QStringLiteral("#6d28d9")},  // 🍵 紫
    {QString::fromUtf8("\xF0\x9F\x92\x8A"), QStringLiteral("#fee2e2"), QStringLiteral("#b91c1c")},  // 💊 红
    {QString::fromUtf8("\xF0\x9F\x9B\x92"), QStringLiteral("#cffafe"), QStringLiteral("#0e7490")},  // 🛒 青
    {QString::fromUtf8("\xF0\x9F\x93\x9A"), QStringLiteral("#e0e7ff"), QStringLiteral("#4338ca")},  // 📚 靛
    {QString::fromUtf8("\xE2\xAD\x90"),     QStringLiteral("#fef9c3"), QStringLiteral("#854d0e")},  // ⭐ 黄
    {QString::fromUtf8("\xF0\x9F\x93\x8C"), QStringLiteral("#f3f4f6"), QStringLiteral("#374151")},  // 📌 灰
};

static const IconSpec kDoneIcon = {
    QStringLiteral("✓"),
    QStringLiteral("#d1fae5"),
    QStringLiteral("#047857"),
};

IconSpec pickPendingIcon(const QString& content) {
    const int n = sizeof(kPendingIcons) / sizeof(kPendingIcons[0]);
    const int idx = hashString(content, n);
    return kPendingIcons[idx];
}

QString formatScheduledAt(const ReminderTask& t) {
    return t.scheduledAt.toString(QStringLiteral("yyyy-MM-dd HH:mm"));
}

// 返回 "还剩 X" / "X 分钟后" / "已过期 X" 等
QString formatDeadline(const ReminderTask& t) {
    const QDateTime now = QDateTime::currentDateTime();
    const qint64 secs = now.secsTo(t.scheduledAt);
    if (secs <= 0) {
        const QDateTime dt = t.scheduledAt;
        const qint64 days = now.daysTo(dt) * -1;
        if (days >= 1)            return QString::number(days) + QStringLiteral(" 天前");
        const qint64 hours = -(now.secsTo(dt)) / 3600;
        if (hours >= 1)            return QString::number(hours) + QStringLiteral(" 小时前");
        return QStringLiteral("刚刚过期");
    }
    if (secs < 60)    return QString::number(secs) + QStringLiteral(" 秒后");
    if (secs < 3600)  return QString::number(secs / 60) + QStringLiteral(" 分钟后");
    if (secs < 86400) {
        return QString::number(secs / 3600) + QStringLiteral(" 小时 ")
             + QString::number((secs % 3600) / 60) + QStringLiteral(" 分后");
    }
    return QString::number(secs / 86400) + QStringLiteral(" 天后");
}

QString formatDoneAt(const ReminderTask& t) {
    const QDateTime done = t.completedAt.value_or(t.scheduledAt);
    return QStringLiteral("✓ 完成于 ") + done.toString(QStringLiteral("MM-dd HH:mm"));
}

QString statusBadgeText(const ReminderTask& t) {
    const QDateTime now = QDateTime::currentDateTime();
    const qint64 secs = now.secsTo(t.scheduledAt);
    if (secs <= 0) return QStringLiteral("立即处理");
    if (secs < 30 * 60)    return QStringLiteral("还剩 ") + QString::number((secs + 59) / 60) + QStringLiteral(" 分钟");
    if (secs < 60 * 60)    return QStringLiteral("还剩 ") + QString::number(secs / 60) + QStringLiteral(" 分钟");
    if (secs < 24 * 3600) {
        return QStringLiteral("还剩 ") + QString::number(secs / 3600) + QStringLiteral(" 小时 ")
             + QString::number((secs % 3600) / 60) + QStringLiteral(" 分");
    }
    return QString::number(secs / 86400) + QStringLiteral(" 天后");
}

QString badgeStyle(const ReminderTask& t, bool done) {
    if (done) {
        return QStringLiteral("background: #d1fae5; color: #047857; border: 1px solid #10b981; border-radius: 10px; padding: 2px 10px;");
    }
    const QDateTime now = QDateTime::currentDateTime();
    const qint64 secs = now.secsTo(t.scheduledAt);
    QString bg, fg, bd;
    if (secs <= 0)         { bg = QStringLiteral("#fee2e2"); fg = QStringLiteral("#b91c1c"); bd = QStringLiteral("#b91c1c"); }
    else if (secs < 30 * 60)    { bg = QStringLiteral("#fff7ed"); fg = QStringLiteral("#c2410c"); bd = QStringLiteral("#c2410c"); }
    else if (secs < 60 * 60)    { bg = QStringLiteral("#fef3c7"); fg = QStringLiteral("#854d0e"); bd = QStringLiteral("#a16207"); }
    else if (secs < 24 * 3600) { bg = QStringLiteral("#dbeafe"); fg = QStringLiteral("#1e3a8a"); bd = QStringLiteral("#1d4ed8"); }
    else                     { bg = QStringLiteral("#f3f4f6"); fg = QStringLiteral("#374151"); bd = QStringLiteral("#6b7280"); }
    return QStringLiteral("background: ") + bg + QStringLiteral("; color: ") + fg
         + QStringLiteral("; border: 1px solid ") + bd
         + QStringLiteral("; border-radius: 10px; padding: 2px 10px;");
}

QString pendingMeta(const ReminderTask& t) {
    return QStringLiteral("⏱  预设 ") + formatScheduledAt(t)
         + QStringLiteral("  ·  ") + formatDeadline(t);
}

QString doneMeta(const ReminderTask& t) {
    return QStringLiteral("⏱  预设 ") + formatScheduledAt(t)
         + QStringLiteral("  ·  ") + formatDoneAt(t);
}

QString iconStyle(const QString& bg, const QString& fg) {
    return QStringLiteral("background: ") + bg + QStringLiteral("; color: ") + fg
         + QStringLiteral("; border-radius: 24px; font-size: 24px;");
}

QString itemContainerStyle() {
    return QStringLiteral(
        "ReminderItemWidget { background: white; border: 1px solid #e5e7eb; border-radius: 10px; }"
        "ReminderItemWidget:hover { border: 1px solid #cbd5e1; }");
}

QString smallToolButton(const QString& hex, const QString& text) {
    return QStringLiteral(
        "QToolButton { background: white; border: 1px solid #d1d5db; border-radius: 16px;"
        " min-width: 32px; max-width: 32px; min-height: 32px; max-height: 32px;"
        " color: ") + hex + QStringLiteral("; font-size: 14px; }"
        "QToolButton:hover { background: #f3f4f6; border-color: ") + hex + QStringLiteral("; }");
}

}  // namespace

ReminderItemWidget::ReminderItemWidget(const ReminderTask& task, Mode mode, QWidget* parent)
    : QWidget(parent)
    , taskId_(task.id.value_or(-1))
    , mode_(mode)
{
    setMinimumHeight(72);
    setStyleSheet(itemContainerStyle());

    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(14, 10, 14, 10);
    root->setSpacing(12);
    // 卡片宽度撑满，不出现横向滚动条
    root->setSizeConstraint(QLayout::SetNoConstraint);

    // 圆形图标（按内容 hash 选）
    iconLabel_ = new QLabel(this);
    iconLabel_->setFixedSize(48, 48);
    iconLabel_->setAlignment(Qt::AlignCenter);
    if (mode == Mode::Pending) {
        const IconSpec ic = pickPendingIcon(task.content);
        iconLabel_->setText(ic.emoji);
        iconLabel_->setStyleSheet(iconStyle(ic.bg, ic.fg));
    } else {
        iconLabel_->setText(kDoneIcon.emoji);
        iconLabel_->setStyleSheet(iconStyle(kDoneIcon.bg, kDoneIcon.fg));
    }
    root->addWidget(iconLabel_, 0, Qt::AlignVCenter);

    // 中间内容（标题 + 元信息 + 状态徽章）
    auto* middle = new QVBoxLayout;
    middle->setSpacing(2);
    middle->setContentsMargins(0, 0, 0, 0);

    titleLabel_ = new QLabel(this);
    QFont tf = titleLabel_->font();
    tf.setPointSize(tf.pointSize() + 1);
    tf.setBold(true);
    titleLabel_->setFont(tf);
    titleLabel_->setStyleSheet(QStringLiteral("color: #111827; background: transparent;"));
    // 多行 + 省略：超过 2 行用 ...，鼠标 hover 看完整
    titleLabel_->setWordWrap(true);
    titleLabel_->setMaximumHeight(48);  // 大约 2 行
    titleLabel_->setTextFormat(Qt::PlainText);
    QString elidedText = task.content;
    // 用字体度量截断到约 50 字符 + "..."，避免 Qt 省略号算法过长
    QFontMetrics fm(tf);
    elidedText = fm.elidedText(task.content, Qt::ElideRight, 320);
    titleLabel_->setText(elidedText);
    titleLabel_->setToolTip(task.content);  // hover 看完整
    titleLabel_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    middle->addWidget(titleLabel_);

    auto* metaRow = new QHBoxLayout;
    metaRow->setSpacing(8);
    metaLabel_ = new QLabel(this);
    metaLabel_->setStyleSheet(QStringLiteral("color: #6b7280; background: transparent; font-size: 12px;"));
    if (mode == Mode::Pending) {
        metaLabel_->setText(pendingMeta(task));
    } else {
        metaLabel_->setText(doneMeta(task));
    }
    metaRow->addWidget(metaLabel_, 1);
    // statusBadge 已移除（与 metaLabel 重复，按用户要求）
    middle->addLayout(metaRow);

    root->addLayout(middle, 1);

    // 右侧操作按钮（按用户要求：纯文字不用 emoji，更简洁清晰）
    btnComplete_ = new QPushButton(QStringLiteral("完成"), this);
    btnComplete_->setToolTip(QStringLiteral("标记为已完成"));
    btnComplete_->setCursor(Qt::PointingHandCursor);
    btnComplete_->setStyleSheet(R"QSS(
        QPushButton {
            background: #047857; color: white; border: none;
            border-radius: 6px; padding: 8px 14px; font-size: 13px; font-weight: bold;
        }
        QPushButton:hover { background: #065f46; }
        QPushButton:pressed { background: #064e3b; }
    )QSS");
    connect(btnComplete_, &QPushButton::clicked, this, [this]() {
        emit completedClicked(taskId_);
    });
    root->addWidget(btnComplete_, 0, Qt::AlignVCenter);

    btnEdit_ = new QPushButton(QStringLiteral("编辑"), this);
    btnEdit_->setToolTip(QStringLiteral("修改时间和内容"));
    btnEdit_->setCursor(Qt::PointingHandCursor);
    btnEdit_->setStyleSheet(R"QSS(
        QPushButton { background: white; color: #2563eb; border: 1px solid #2563eb; border-radius: 6px; padding: 8px 14px; font-size: 13px; font-weight: bold; }
        QPushButton:hover { background: #eff6ff; }
        QPushButton:pressed { background: #dbeafe; }
    )QSS");
    connect(btnEdit_, &QPushButton::clicked, this, [this]() {
        emit editClicked(taskId_);
    });
    root->addWidget(btnEdit_, 0, Qt::AlignVCenter);

    btnDelete_ = new QPushButton(QStringLiteral("删除"), this);
    btnDelete_->setToolTip(QStringLiteral("删除此条提醒"));
    btnDelete_->setCursor(Qt::PointingHandCursor);
    btnDelete_->setStyleSheet(R"QSS(
        QPushButton { background: white; color: #b91c1c; border: 1px solid #fca5a5; border-radius: 6px; padding: 8px 14px; font-size: 13px; font-weight: bold; }
        QPushButton:hover { background: #fef2f2; border-color: #b91c1c; }
    )QSS");
    connect(btnDelete_, &QPushButton::clicked, this, [this]() { emit deleteClicked(taskId_); });
    root->addWidget(btnDelete_, 0, Qt::AlignVCenter);

    // done 模式：隐藏编辑 + 完结按钮（删除按钮已彻底移除）
    if (mode == Mode::Done) {
        btnComplete_->setVisible(false);
        btnEdit_->setVisible(false);
    }
}




}  // namespace reminder
