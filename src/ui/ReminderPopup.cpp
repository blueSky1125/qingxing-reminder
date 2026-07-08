#include "ui/ReminderPopup.h"

#include "platform/WindowsTopmost.h"

#include <QApplication>
#include <QCloseEvent>
#include <QDateTime>
#include <QFont>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeyEvent>
#include <QLabel>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QScreen>
#include <QShowEvent>
#include <QVBoxLayout>

namespace reminder {

namespace {

// 用 QPixmap 画一个简单的红色铃铛 icon（用于 app/window icon）
QPixmap makeBellIcon(int size) {
    QPixmap pix(size, size);
    pix.fill(Qt::transparent);
    QPainter p(&pix);
    p.setRenderHint(QPainter::Antialiasing);
    // 红色光晕圆
    p.setBrush(QColor(255, 80, 80, 100));
    p.setPen(Qt::NoPen);
    p.drawEllipse(QRectF(2, 2, size - 4, size - 4));
    // 铃铛主体（简化的 emoji 风格）
    p.setPen(QPen(QColor(180, 30, 30), 2));
    p.setBrush(QColor(220, 50, 50));
    p.drawRoundedRect(QRectF(size * 0.25, size * 0.30, size * 0.5, size * 0.45), 6, 6);
    // 底口
    p.drawLine(QPointF(size * 0.30, size * 0.75),
                QPointF(size * 0.70, size * 0.75));
    // 顶部小圆
    p.setBrush(QColor(180, 30, 30));
    p.drawEllipse(QRectF(size * 0.45, size * 0.22, size * 0.10, size * 0.10));
    return pix;
}

}  // namespace

ReminderPopup::ReminderPopup(QWidget* parent)
    : QWidget(parent, Qt::Window | Qt::WindowStaysOnTopHint | Qt::WindowTitleHint)
{
    setAttribute(Qt::WA_DeleteOnClose, false);
    setWindowFlag(Qt::WindowCloseButtonHint, false);
    setWindowFlag(Qt::WindowSystemMenuHint, false);

    // 固定大小：禁止鼠标拖动改变大小
    setFixedSize(720, 320);

    // 应用图标：红色铃铛
    static QPixmap bell = makeBellIcon(64);
    if (!bell.isNull()) {
        QIcon icon(bell);
        setWindowIcon(icon);
    }

    // 故意不加超时兜底：弹窗弹出后必须由用户主动点按钮关闭

    setupUi();
}

ReminderPopup::~ReminderPopup() = default;

void ReminderPopup::setupUi() {
    setWindowTitle(QStringLiteral("提醒"));
    setStyleSheet(R"QSS(
        ReminderPopup {
            background: qlineargradient(x1:0, y1:0, x2:1, y2:1,
                stop:0   #d62836,
                stop:0.5 #b51d28,
                stop:1   #8b1820);
            border-radius: 12px;
        }
        QLabel { color: white; background: transparent; }
        QLabel#popupSubtitle {
            color: #f0d0d2;
            font-size: 14px;
            background: transparent;
        }
        QLabel#popupContent {
            color: #ffd84d;
            font-size: 18px;
            font-weight: bold;
            background: transparent;
            padding: 4px 0;
        }
        QLabel#popupTime {
            color: #f0d0d2;
            font-size: 13px;
            background: transparent;
        }
        QPushButton {
            border: none;
            border-radius: 10px;
            padding: 12px 18px;
            font-size: 14px;
            font-weight: bold;
            min-height: 44px;
        }
        QPushButton#btnSnooze30 {
            background: #ffd84d;
            color: #2a1500;
        }
        QPushButton#btnSnooze30:hover { background: #ffce3a; }
        QPushButton#btnSnooze30:pressed { background: #f0c020; }
        QPushButton#btnSnooze10 {
            background: #ffd84d;
            color: #2a1500;
        }
        QPushButton#btnSnooze10:hover { background: #ffce3a; }
        QPushButton#btnSnooze10:pressed { background: #f0c020; }
        QPushButton#btnAck {
            background: white;
            color: #b51d28;
        }
        QPushButton#btnAck:hover { background: #f5f5f5; }
        QPushButton#btnAck:pressed { background: #e0e0e0; }
    )QSS");

    // 顶层水平布局：左侧大铃铛 + 右侧文字/按钮
    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(28, 24, 28, 24);
    root->setSpacing(20);

    // ---- 左侧大铃铛图标 ----
    auto* iconBox = new QLabel(this);
    iconBox->setText(QStringLiteral("🔔"));
    iconBox->setAlignment(Qt::AlignCenter);
    iconBox->setStyleSheet(R"QSS(
        font-size: 110px;
        color: #ff5050;
        background: qradialgradient(cx:0.5, cy:0.5, radius:0.5,
            fx:0.5, fy:0.5,
            stop:0 rgba(255, 80, 80, 180),
            stop:0.6 rgba(255, 80, 80, 80),
            stop:1 rgba(255, 80, 80, 0));
    )QSS");
    iconBox->setMinimumSize(180, 180);
    iconBox->setMaximumSize(180, 180);
    root->addWidget(iconBox, 0, Qt::AlignVCenter);

    // ---- 右侧内容区（没有"强提醒！"标题了，按用户要求）----
    auto* right = new QVBoxLayout;
    right->setSpacing(8);

    subtitleLabel_ = new QLabel(this);
    subtitleLabel_->setObjectName(QStringLiteral("popupSubtitle"));
    subtitleLabel_->setText(QStringLiteral("是时候处理这件事了"));
    right->addWidget(subtitleLabel_);

    contentLabel_ = new QLabel(this);
    contentLabel_->setObjectName(QStringLiteral("popupContent"));
    contentLabel_->setWordWrap(true);
    right->addWidget(contentLabel_);

    timeLabel_ = new QLabel(this);
    timeLabel_->setObjectName(QStringLiteral("popupTime"));
    right->addWidget(timeLabel_);

    right->addStretch(1);

    // ---- 三个按钮（顺序：30 / 10 / 知道） ----
    auto* buttonRow = new QHBoxLayout;
    buttonRow->setSpacing(10);

    btnSnooze30_ = new QPushButton(QStringLiteral("30 分钟后提醒我"), this);
    btnSnooze30_->setObjectName(QStringLiteral("btnSnooze30"));
    btnSnooze30_->setCursor(Qt::PointingHandCursor);
    connect(btnSnooze30_, &QPushButton::clicked, this, [this]() {
        if (currentTaskId_ < 0) return;
        emit snoozeRequested(currentTaskId_, 30);
        programmaticClose_ = true;
        close();
    });

    btnSnooze10_ = new QPushButton(QStringLiteral("10 分钟后提醒我"), this);
    btnSnooze10_->setObjectName(QStringLiteral("btnSnooze10"));
    btnSnooze10_->setCursor(Qt::PointingHandCursor);
    connect(btnSnooze10_, &QPushButton::clicked, this, [this]() {
        if (currentTaskId_ < 0) return;
        emit snoozeRequested(currentTaskId_, 10);
        programmaticClose_ = true;
        close();
    });

    btnAck_ = new QPushButton(QStringLiteral("我知道了"), this);
    btnAck_->setObjectName(QStringLiteral("btnAck"));
    btnAck_->setCursor(Qt::PointingHandCursor);
    btnAck_->setDefault(true);
    connect(btnAck_, &QPushButton::clicked, this, [this]() {
        if (currentTaskId_ < 0) return;
        emit acknowledged(currentTaskId_);
        programmaticClose_ = true;
        close();
    });

    buttonRow->addWidget(btnSnooze30_);
    buttonRow->addWidget(btnSnooze10_);
    buttonRow->addWidget(btnAck_);
    right->addLayout(buttonRow);

    root->addLayout(right, 1);
}

void ReminderPopup::showTask(const ReminderTask& task) {
    currentTaskId_ = task.id.value_or(-1);
    contentLabel_->setText(task.content.isEmpty()
                               ? QStringLiteral("（无内容）")
                               : task.content);
    if (task.scheduledAt.isValid()) {
        timeLabel_->setText(QStringLiteral("⏱  预设时间：%1")
                                .arg(task.scheduledAt.toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"))));
    } else {
        timeLabel_->setText(QStringLiteral("⏱  预设时间：未知"));
    }

    if (isVisible()) {
        applyTopMost();
    } else {
        if (QScreen* screen = QApplication::primaryScreen()) {
            const QRect avail = screen->availableGeometry();
            const int w = width();
            const int h = height();
            move(avail.center().x() - w / 2, avail.center().y() - h / 2);
        }
        show();
        raise();
        activateWindow();
    }
    applyTopMost();
    // 无超时：弹窗一直挂着，直到用户主动点
}

void ReminderPopup::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
    applyTopMost();
}

void ReminderPopup::closeEvent(QCloseEvent* event) {
    if (programmaticClose_) {
        const int id = currentTaskId_;
        currentTaskId_ = -1;
        programmaticClose_ = false;
        emit popupClosed(id);
        QWidget::closeEvent(event);
    } else {
        event->ignore();
    }
}

void ReminderPopup::keyPressEvent(QKeyEvent* event) {
    event->ignore();
}

void ReminderPopup::applyTopMost() {
    setWindowFlag(Qt::WindowStaysOnTopHint, true);
#ifdef Q_OS_WIN
    platform::forceTopMost(reinterpret_cast<void*>(winId()));
#endif
}

}  // namespace reminder
