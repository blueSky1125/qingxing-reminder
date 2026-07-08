#include "ui/MainWindow.h"

#include "core/ReminderRepository.h"
#include "core/ReminderTask.h"
#include "core/Scheduler.h"
#include "platform/AppIcon.h"
#include "ui/AddReminderDialog.h"
#include "ui/ReminderItemWidget.h"
#include "ui/ReminderPopup.h"
#include "ui/TrayIcon.h"
#include "ui/TrayIcon.h"

#include <QAction>
#include <QCloseEvent>
#include <QDateTime>
#include <QDateTimeEdit>
#include <QDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QPainter>
#include <QApplication>
#include <QSettings>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSizePolicy>
#include <QStatusBar>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QWidget>

namespace reminder {

namespace {

QString formatDeadline(const ReminderTask& t) {
    const QDateTime now = QDateTime::currentDateTime();
    const qint64 secs = now.secsTo(t.scheduledAt);
    if (secs <= 0) {
        const qint64 days = now.daysTo(t.scheduledAt) * -1;
        if (days >= 1) return QString::number(days) + QStringLiteral(" 天前过期");
        const qint64 hours = -(now.secsTo(t.scheduledAt)) / 3600;
        if (hours >= 1) return QString::number(hours) + QStringLiteral(" 小时前过期");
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

QString formatMeta(const ReminderTask& t) {
    return QStringLiteral("⏰  预设 ") + t.scheduledAt.toString(QStringLiteral("yyyy-MM-dd HH:mm"))
         + QStringLiteral("  ·  ") + formatDeadline(t);
}

bool isSameDay(const QDateTime& a, const QDateTime& b) {
    return a.date() == b.date();
}

QDateTime startOfDay(const QDateTime& dt) {
    return QDateTime(dt.date(), QTime(0, 0));
}
QDateTime endOfDay(const QDateTime& dt) {
    return QDateTime(dt.date(), QTime(23, 59, 59));
}

}  // namespace

MainWindow::MainWindow(ReminderRepository* repo, Scheduler* scheduler, ReminderPopup* popup, TrayIcon* tray, QWidget* parent)
    : QMainWindow(parent)
    , repo_(repo)
    , scheduler_(scheduler)
    , popup_(popup)
    , tray_(tray)
{
    setWindowTitle(QStringLiteral("轻醒"));
    setMinimumSize(900, 600);
    resize(1080, 680);

    // 应用图标（黄色铃铛）
    setWindowIcon(QIcon(platform::makeAppIcon(64)));

    setupUi();
    reload();

    // 自动刷新：任何来源（API/手动/弹窗）变更都自动 reload
    connect(repo_, &ReminderRepository::dataChanged, this, &MainWindow::reload,
            Qt::QueuedConnection);
}

MainWindow::~MainWindow() = default;

void MainWindow::setupUi() {
    // 全局样式
    setStyleSheet(R"QSS(
        QMainWindow { background: #fafafa; color: #202020; }
        QLabel { color: #202020; background: transparent; }
        QStatusBar { background: white; border-top: 1px solid #e5e7eb; color: #6b7280; }
        QListWidget { background: #fafafa; border: none; outline: none; padding: 4px; }
        QListWidget::item { background: transparent; padding: 4px; border: none; }
        QListWidget::item:selected { background: transparent; }
    )QSS");

    auto* central = new QWidget(this);
    auto* root = new QVBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    root->addWidget(buildTopBar());

    auto* body = new QWidget(central);
    auto* bodyLayout = new QHBoxLayout(body);
    bodyLayout->setContentsMargins(0, 0, 0, 0);
    bodyLayout->setSpacing(0);

    auto* sideMenu = buildSideMenu();
    sideMenu->setFixedWidth(220);
    bodyLayout->addWidget(sideMenu);

    auto* right = new QWidget(body);
    auto* rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(24, 20, 24, 16);
    rightLayout->setSpacing(16);

    rightLayout->addWidget(buildStatCards());
    rightLayout->addWidget(buildFilterBar());
    rightLayout->addWidget(buildListArea(), 1);
    rightLayout->addWidget(buildBottomBar());

    bodyLayout->addWidget(right, 1);
    root->addWidget(body, 1);

    setCentralWidget(central);
    statusBar()->hide();
}

QWidget* MainWindow::buildTopBar() {
    auto* bar = new QWidget(this);
    bar->setStyleSheet("background: white; border-bottom: 1px solid #e5e7eb;");
    auto* layout = new QHBoxLayout(bar);
    layout->setContentsMargins(24, 14, 24, 14);
    layout->setSpacing(12);


    auto* titleCol = new QVBoxLayout;
    titleCol->setSpacing(0);
    auto* title = new QLabel(QStringLiteral("轻醒"), bar);
    QFont tf = title->font();
    tf.setPointSize(tf.pointSize() + 4);
    tf.setBold(true);
    title->setFont(tf);
    title->setStyleSheet("color: #111827; font-size: 18px;");
    titleCol->addWidget(title);

    auto* sub = new QLabel(QStringLiteral("重要事项 · 准时提醒 · 绝不遗漏"), bar);
    sub->setStyleSheet("color: #6b7280; font-size: 12px;");
    titleCol->addWidget(sub);
    layout->addLayout(titleCol);

    layout->addStretch(1);

    // 搜索框
    searchEdit_ = new QLineEdit(bar);
    searchEdit_->setPlaceholderText(QStringLiteral("🔍 搜索提醒内容"));
    searchEdit_->setClearButtonEnabled(true);
    searchEdit_->setFixedWidth(280);
    searchEdit_->setStyleSheet(R"QSS(
        QLineEdit {
            background: #f9fafb; color: #202020;
            border: 1px solid #e5e7eb; border-radius: 18px;
            padding: 8px 14px; font-size: 13px;
        }
        QLineEdit:focus { border: 1px solid #b91c1c; background: white; }
    )QSS");
    connect(searchEdit_, &QLineEdit::textChanged, this, &MainWindow::onSearchTextChanged);
    layout->addWidget(searchEdit_, 0, Qt::AlignVCenter);

    return bar;
}

QWidget* MainWindow::buildSideMenu() {
    auto* menu = new QWidget(this);
    menu->setStyleSheet("background: white; border-right: 1px solid #e5e7eb;");
    auto* layout = new QVBoxLayout(menu);
    layout->setContentsMargins(12, 16, 12, 16);
    layout->setSpacing(6);

    // 1. 新建提醒
    auto* addBtn = new QPushButton(QStringLiteral("➕ 新建提醒"), menu);
    addBtn->setCursor(Qt::PointingHandCursor);
    addBtn->setStyleSheet(R"QSS(
        QPushButton {
            background: #b91c1c; color: white; border: none;
            border-radius: 8px; padding: 10px; font-size: 14px; font-weight: bold;
        }
        QPushButton:hover { background: #991b1b; }
    )QSS");
    connect(addBtn, &QPushButton::clicked, this, &MainWindow::onAddClicked);
    layout->addWidget(addBtn);

    // 2. 清空已完成按钮已禁用（数据库 trigger + UI 隐藏）
    // 用户要删除时自己手工用 sqlite3.exe 改（SQL trigger 阻止应用层删除）


    // 分隔
    auto* sep = new QFrame(menu);
    sep->setFrameShape(QFrame::HLine);
    sep->setStyleSheet("color: #e5e7eb;");
    sep->setFixedHeight(1);
    layout->addSpacing(8);
    layout->addWidget(sep);
    layout->addSpacing(8);

    // 3. 待提醒
    auto* pendingRow = new QHBoxLayout;
    pendingRow->setSpacing(0);
    menuPendingBtn_ = new QPushButton(QStringLiteral("🕐  待提醒"), menu);
    menuPendingBtn_->setCursor(Qt::PointingHandCursor);
    menuPendingBtn_->setCheckable(true);
    menuPendingBtn_->setChecked(true);
    menuPendingBtn_->setStyleSheet(R"QSS(
        QPushButton {
            background: transparent; color: #202020; border: none;
            border-radius: 8px; padding: 8px 10px; font-size: 14px; text-align: left;
        }
        QPushButton:hover { background: #f3f4f6; }
        QPushButton:checked { background: #fef2f2; color: #b91c1c; font-weight: bold; }
    )QSS");
    connect(menuPendingBtn_, &QPushButton::clicked, this, &MainWindow::onMenuPendingClicked);
    pendingRow->addWidget(menuPendingBtn_, 1);
    menuPendingBadge_ = new QLabel(QStringLiteral("0"), menu);
    menuPendingBadge_->setStyleSheet(R"QSS(
        background: transparent; color: #b91c1c; font-size: 13px; font-weight: bold;
        padding: 0 10px;
    )QSS");
    pendingRow->addWidget(menuPendingBadge_, 0, Qt::AlignVCenter);
    layout->addLayout(pendingRow);

    // 4. 已完成
    auto* doneRow = new QHBoxLayout;
    doneRow->setSpacing(0);
    menuDoneBtn_ = new QPushButton(QStringLiteral("✓  已完成"), menu);
    menuDoneBtn_->setCursor(Qt::PointingHandCursor);
    menuDoneBtn_->setCheckable(true);
    menuDoneBtn_->setStyleSheet(R"QSS(
        QPushButton {
            background: transparent; color: #202020; border: none;
            border-radius: 8px; padding: 8px 10px; font-size: 14px; text-align: left;
        }
        QPushButton:hover { background: #f3f4f6; }
        QPushButton:checked { background: #f0fdf4; color: #047857; font-weight: bold; }
    )QSS");
    connect(menuDoneBtn_, &QPushButton::clicked, this, &MainWindow::onMenuDoneClicked);
    doneRow->addWidget(menuDoneBtn_, 1);
    menuDoneBadge_ = new QLabel(QStringLiteral("0"), menu);
    menuDoneBadge_->setStyleSheet(R"QSS(
        background: transparent; color: #047857; font-size: 13px; font-weight: bold;
        padding: 0 10px;
    )QSS");
    doneRow->addWidget(menuDoneBadge_, 0, Qt::AlignVCenter);
    layout->addLayout(doneRow);

    layout->addStretch(1);

    // 底部：🔔 提示卡
    auto* tipCard = new QWidget(menu);
    tipCard->setStyleSheet(R"QSS(
        background: #fef2f2; border-radius: 10px; padding: 12px;
    )QSS");
    auto* tipLayout = new QVBoxLayout(tipCard);
    tipLayout->setContentsMargins(0, 0, 0, 0);
    tipLayout->setSpacing(6);
    auto* tipIcon = new QLabel(tipCard);
    tipIcon->setPixmap(platform::makeAppIcon(160));
    tipIcon->setMinimumSize(160, 160);
    tipIcon->setMaximumSize(160, 160);
    tipIcon->setAlignment(Qt::AlignCenter);
    tipIcon->setStyleSheet("background: transparent; border: none; padding: 0; margin: 0;");
    tipLayout->addWidget(tipIcon, 0, Qt::AlignHCenter);
    auto* tipTitle = new QLabel(QStringLiteral("强提醒 · 准时可靠"), tipCard);
    tipTitle->setStyleSheet("color: #111827; font-weight: bold; font-size: 13px; background: transparent;");
    tipTitle->setAlignment(Qt::AlignCenter);
    tipTitle->setWordWrap(true);
    tipLayout->addWidget(tipTitle);
    auto* tipBody = new QLabel(
        QStringLiteral("重要事项及时提醒，\n帮您专注当下，\n绝不遗漏任何重要时刻。"),
        tipCard);
    tipBody->setStyleSheet("color: #6b7280; font-size: 11px; background: transparent;");
    tipBody->setAlignment(Qt::AlignCenter);
    tipBody->setWordWrap(true);
    tipLayout->addWidget(tipBody);
    layout->addWidget(tipCard);

    return menu;
}

QWidget* MainWindow::buildStatCards() {
    auto* row = new QWidget(this);
    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(12);

    auto makeCard = [&](const QString& icon, const QString& title, const QString& sub,
                        const QString& titleColor, const QString& valueColor, const QString& cardBg,
                        QLabel** valueOut, QLabel** subOut) -> QWidget* {
        auto* card = new QWidget(row);
        card->setStyleSheet(QStringLiteral("background: %1; border-radius: 10px;").arg(cardBg));
        auto* l = new QHBoxLayout(card);
        l->setContentsMargins(20, 16, 20, 16);
        l->setSpacing(16);

        auto* iconLabel = new QLabel(icon, card);
        iconLabel->setStyleSheet(QStringLiteral("font-size: 48px; color: %1; background: transparent;").arg(titleColor));
        iconLabel->setAlignment(Qt::AlignCenter);
        iconLabel->setFixedSize(56, 56);
        l->addWidget(iconLabel, 0, Qt::AlignVCenter);

        auto* col = new QVBoxLayout;
        col->setSpacing(2);
        auto* t = new QLabel(title, card);
        QFont ff = t->font();
        ff.setPointSize(ff.pointSize() + 1);
        ff.setBold(true);
        t->setFont(ff);
        t->setStyleSheet(QStringLiteral("color: %1; background: transparent; font-size: 14px;").arg(titleColor));
        col->addWidget(t);

        *valueOut = new QLabel(QStringLiteral("0"), card);
        QFont vf = (*valueOut)->font();
        vf.setPointSize(vf.pointSize() + 12);
        vf.setBold(true);
        (*valueOut)->setFont(vf);
        (*valueOut)->setStyleSheet(QStringLiteral("color: %1; background: transparent; font-size: 28px;").arg(valueColor));
        col->addWidget(*valueOut);

        *subOut = new QLabel(sub, card);
        (*subOut)->setStyleSheet("color: #6b7280; background: transparent; font-size: 11px;");
        col->addWidget(*subOut);

        l->addLayout(col);
        return card;
    };

    // 顺序按用户要求：今日提醒 → 待提醒 → 已完成
    auto* card1 = makeCard(QStringLiteral("📅"), QStringLiteral("今日提醒"),
                           QStringLiteral("今天需要处理"), QStringLiteral("#7c3aed"),
                           QStringLiteral("#5b21b6"), QStringLiteral("#f5f3ff"),
                           &statTodayValue_, &statTodaySub_);
    layout->addWidget(card1, 1);

    auto* card2 = makeCard(QStringLiteral("🕐"), QStringLiteral("待提醒"),
                           QStringLiteral("即将到期的提醒"), QStringLiteral("#1d4ed8"),
                           QStringLiteral("#1e3a8a"), QStringLiteral("#eff6ff"),
                           &statPendingValue_, &statPendingSub_);
    layout->addWidget(card2, 1);

    auto* card3 = makeCard(QStringLiteral("✓"), QStringLiteral("已完成"),
                           QStringLiteral("已完成的提醒"), QStringLiteral("#047857"),
                           QStringLiteral("#065f46"), QStringLiteral("#ecfdf5"),
                           &statDoneValue_, &statDoneSub_);
    layout->addWidget(card3, 1);

    return row;
}

QWidget* MainWindow::buildFilterBar() {
    auto* wrap = new QWidget(this);
    auto* layout = new QHBoxLayout(wrap);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    // "提醒列表"标题已删除（按用户要求），三个 tab 直接从最左边开始

    auto tabSelected = R"QSS(
        QPushButton {
            background: transparent; color: #b91c1c; border: none;
            border-bottom: 2px solid #b91c1c; padding: 6px 14px;
            font-size: 13px; font-weight: bold;
        }
    )QSS";
    auto tabNormal = R"QSS(
        QPushButton {
            background: transparent; color: #6b7280; border: none;
            border-bottom: 2px solid transparent; padding: 6px 14px;
            font-size: 13px;
        }
        QPushButton:hover { color: #111827; }
    )QSS";

    auto make = [&](const QString& text, Range r) -> QPushButton* {
        auto* b = new QPushButton(text, wrap);
        b->setCursor(Qt::PointingHandCursor);
        b->setCheckable(true);
        b->setStyleSheet(rangeMode_ == r ? tabSelected : tabNormal);
        if (r == Range::All)        tabAll_ = b;
        else if (r == Range::Today) tabToday_ = b;
        else if (r == Range::Next7Days) tab7Days_ = b;
        return b;
    };

    tabAll_ = make(QStringLiteral("全部"), Range::All);
    tabToday_ = make(QStringLiteral("今天"), Range::Today);
    tab7Days_ = make(QStringLiteral("未来7天"), Range::Next7Days);
    layout->addWidget(tabAll_, 0, Qt::AlignBottom);
    layout->addWidget(tabToday_, 0, Qt::AlignBottom);
    layout->addWidget(tab7Days_, 0, Qt::AlignBottom);

    layout->addStretch(1);

    // 信号连接
    connect(tabToday_, &QPushButton::clicked, this, &MainWindow::onFilterTodayClicked);
    connect(tab7Days_, &QPushButton::clicked, this, &MainWindow::onFilter7DaysClicked);
    connect(tabAll_, &QPushButton::clicked, this, &MainWindow::onFilterAllClicked);

    return wrap;
}

QWidget* MainWindow::buildListArea() {
    auto* wrap = new QWidget(this);
    auto* layout = new QVBoxLayout(wrap);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(8);

    listWidget_ = new QListWidget(wrap);
    listWidget_->setSelectionMode(QAbstractItemView::NoSelection);
    listWidget_->setUniformItemSizes(false);
    listWidget_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);  // 禁止横向滚动
    listWidget_->verticalScrollBar()->setStyleSheet("QScrollBar:vertical { width: 10px; background: #f9fafb; }");
    layout->addWidget(listWidget_, 1);

    emptyLabel_ = new QLabel(wrap);
    emptyLabel_->setAlignment(Qt::AlignCenter);
    emptyLabel_->setStyleSheet("color: #9ca3af; font-size: 14px; padding: 40px;");
    emptyLabel_->setVisible(false);
    layout->addWidget(emptyLabel_);

    return wrap;
}

QWidget* MainWindow::buildBottomBar() {
    auto* bar = new QWidget(this);
    auto* layout = new QHBoxLayout(bar);
    layout->setContentsMargins(0, 8, 0, 0);
    layout->setSpacing(0);

    bottomTotalLabel_ = new QLabel(QStringLiteral("共 0 个提醒"), bar);
    bottomTotalLabel_->setStyleSheet("color: #1d4ed8; font-size: 13px; font-weight: bold;");
    layout->addWidget(bottomTotalLabel_);

    // 把"已完成"推到右边缘（"提醒"保持居左不动）
    layout->addStretch(1);

    bottomDoneLabel_ = new QLabel(QStringLiteral("共 0 个已完成"), bar);
    bottomDoneLabel_->setStyleSheet("color: #047857; font-size: 13px; font-weight: bold;");
    layout->addWidget(bottomDoneLabel_);

    return bar;
}

void MainWindow::reload() {
    if (!listWidget_) return;

    // 1. 拉所有数据
    const auto allPending = repo_->listByStatus(ReminderTask::Status::Pending, 5000);
    const auto allDone = repo_->listByStatus(ReminderTask::Status::Done, 5000);

    // 2. 更新统计
    const int todayCount = static_cast<int>(std::count_if(
        allPending.begin(), allPending.end(),
        [](const ReminderTask& t) { return isSameDay(t.scheduledAt, QDateTime::currentDateTime()); }));

    if (statPendingValue_) statPendingValue_->setText(QString::number(allPending.size()));
    if (statDoneValue_)    statDoneValue_->setText(QString::number(allDone.size()));
    if (statTodayValue_)   statTodayValue_->setText(QString::number(todayCount));
    if (menuPendingBadge_) menuPendingBadge_->setText(QString::number(allPending.size()));
    if (menuDoneBadge_)    menuDoneBadge_->setText(QString::number(allDone.size()));
    if (bottomTotalLabel_) bottomTotalLabel_->setText(QStringLiteral("共 ") +
        QString::number(allPending.size()) + QStringLiteral(" 个提醒"));
    if (bottomDoneLabel_)  bottomDoneLabel_->setText(QStringLiteral("共 ") +
        QString::number(allDone.size()) + QStringLiteral(" 个已完成"));

    // 3. 根据 menuMode 决定列表源 + 应用过滤
    const bool isPending = (menuMode_ == MenuMode::Pending);
    std::vector<ReminderTask> source = isPending ? allPending : allDone;
    std::vector<ReminderTask> filtered;
    for (const auto& t : source) {
        if (!matchRange(t)) continue;
        if (!matchSearch(t)) continue;
        filtered.push_back(t);
    }

    // 4. 填列表
    listWidget_->clear();
    if (filtered.empty()) {
        emptyLabel_->setText(isPending
            ? QStringLiteral("📋 暂无待提醒任务\n通过上方「新建提醒」按钮或 API 添加")
            : QStringLiteral("📋 暂无已完成任务"));
        emptyLabel_->setVisible(true);
    } else {
        emptyLabel_->setVisible(false);
        for (const auto& t : filtered) {
            const auto mode = isPending ? ReminderItemWidget::Mode::Pending
                                        : ReminderItemWidget::Mode::Done;
            auto* itemW = new ReminderItemWidget(t, mode, listWidget_);
            connect(itemW, &ReminderItemWidget::completedClicked, this, &MainWindow::onItemCompletedClicked);
            connect(itemW, &ReminderItemWidget::editClicked, this, &MainWindow::onItemEditClicked);
            connect(itemW, &ReminderItemWidget::deleteClicked, this, &MainWindow::onItemDeleteClicked);
            auto* lvi = new QListWidgetItem(listWidget_);
            lvi->setSizeHint(itemW->sizeHint());
            listWidget_->addItem(lvi);
            listWidget_->setItemWidget(lvi, itemW);
        }
    }
}

bool MainWindow::matchRange(const ReminderTask& t) const {
    const QDateTime now = QDateTime::currentDateTime();
    switch (rangeMode_) {
    case Range::All: return true;
    case Range::Today: return isSameDay(t.scheduledAt, now);
    case Range::Next7Days: {
        const qint64 secs = now.secsTo(t.scheduledAt);
        return secs >= -86400 && secs <= 7 * 86400;
    }
    }
    return true;
}

bool MainWindow::matchSearch(const ReminderTask& t) const {
    if (!searchEdit_) return true;
    const QString q = searchEdit_->text().trimmed();
    if (q.isEmpty()) return true;
    return t.content.contains(q, Qt::CaseInsensitive);
}

bool MainWindow::confirmDialog(const QString& title, const QString& text) {
    QMessageBox box(this);
    box.setWindowTitle(title);
    box.setText(text);
    box.setIcon(QMessageBox::Question);
    box.setStandardButtons(QMessageBox::Yes | QMessageBox::No);
    box.button(QMessageBox::Yes)->setText(QStringLiteral("确定"));
    box.button(QMessageBox::No)->setText(QStringLiteral("取消"));
    // 紧凑弹窗（不再撑满全宽）
    box.setMinimumSize(280, 130);
    box.setMaximumSize(420, 200);
    box.setStyleSheet(R"QSS(
        QMessageBox { background: white; }
        QMessageBox QLabel { color: #202020; font-size: 13px; min-width: 200px; max-width: 360px; padding: 4px; }
        QPushButton {
            color: #202020; background: white; border: 1px solid #d1d5db;
            border-radius: 4px; padding: 6px 18px; min-width: 64px; min-height: 28px;
            font-size: 13px;
        }
        QPushButton:hover { background: #f3f4f6; }
        QPushButton:pressed { background: #e5e7eb; }
    )QSS");
    return box.exec() == QMessageBox::Yes;
}

void MainWindow::onAddClicked() {
    if (!addDialog_) addDialog_ = new AddReminderDialog(this);
    addDialog_->reset();   // 关键：先重置（防上次数据残留）
    if (addDialog_->exec() != QDialog::Accepted) return;
    ReminderTask t;
    t.content = addDialog_->content();
    t.scheduledAt = addDialog_->scheduledAt();
    t.createdAt = QDateTime::currentDateTime();
    t.createdVia = ReminderTask::CreatedVia::Manual;
    t.status = ReminderTask::Status::Pending;
    const int id = repo_->create(t);
    Q_UNUSED(id);
    if (scheduler_) scheduler_->refresh();
    statusBar()->showMessage(QStringLiteral("已新增任务"), 2000);
    // 弹 Windows 通知（与托盘"新增提醒"一致）
    if (tray_) {
        tray_->showNotification(QStringLiteral("已新增提醒"),
                                QStringLiteral("%1  ·  %2")
                                    .arg(t.content,
                                         t.scheduledAt.toString(QStringLiteral("MM-dd HH:mm"))));
    }
}

void MainWindow::onSearchTextChanged(const QString& /*text*/) {
    reload();
}

void MainWindow::onFilterAllClicked() {
    rangeMode_ = Range::All;
    if (tabAll_)    tabAll_->setStyleSheet("QPushButton { background: transparent; color: #b91c1c; border: none; border-bottom: 2px solid #b91c1c; padding: 6px 14px; font-size: 13px; font-weight: bold; }");
    if (tabToday_)  tabToday_->setStyleSheet("QPushButton { background: transparent; color: #6b7280; border: none; border-bottom: 2px solid transparent; padding: 6px 14px; font-size: 13px; } QPushButton:hover { color: #111827; }");
    if (tab7Days_)  tab7Days_->setStyleSheet("QPushButton { background: transparent; color: #6b7280; border: none; border-bottom: 2px solid transparent; padding: 6px 14px; font-size: 13px; } QPushButton:hover { color: #111827; }");
    reload();
}

void MainWindow::onFilterTodayClicked() {
    rangeMode_ = Range::Today;
    if (tabToday_)  tabToday_->setStyleSheet("QPushButton { background: transparent; color: #b91c1c; border: none; border-bottom: 2px solid #b91c1c; padding: 6px 14px; font-size: 13px; font-weight: bold; }");
    if (tab7Days_)  tab7Days_->setStyleSheet("QPushButton { background: transparent; color: #6b7280; border: none; border-bottom: 2px solid transparent; padding: 6px 14px; font-size: 13px; } QPushButton:hover { color: #111827; }");
    if (tabAll_)    tabAll_->setStyleSheet("QPushButton { background: transparent; color: #6b7280; border: none; border-bottom: 2px solid transparent; padding: 6px 14px; font-size: 13px; } QPushButton:hover { color: #111827; }");
    reload();
}

void MainWindow::onFilter7DaysClicked() {
    rangeMode_ = Range::Next7Days;
    if (tab7Days_)  tab7Days_->setStyleSheet("QPushButton { background: transparent; color: #b91c1c; border: none; border-bottom: 2px solid #b91c1c; padding: 6px 14px; font-size: 13px; font-weight: bold; }");
    if (tabToday_)  tabToday_->setStyleSheet("QPushButton { background: transparent; color: #6b7280; border: none; border-bottom: 2px solid transparent; padding: 6px 14px; font-size: 13px; } QPushButton:hover { color: #111827; }");
    if (tabAll_)    tabAll_->setStyleSheet("QPushButton { background: transparent; color: #6b7280; border: none; border-bottom: 2px solid transparent; padding: 6px 14px; font-size: 13px; } QPushButton:hover { color: #111827; }");
    reload();
}

void MainWindow::onItemEditClicked(int taskId) {
    auto t = repo_->findById(taskId);
    if (!t.has_value()) return;
    if (!addDialog_) addDialog_ = new AddReminderDialog(this);
    addDialog_->setEditMode(*t);
    if (addDialog_->exec() == QDialog::Accepted) {
        t->content = addDialog_->content();
        t->scheduledAt = addDialog_->scheduledAt();
        repo_->update(*t);
    }
    addDialog_->reset();
}

void MainWindow::onItemCompletedClicked(int taskId) {
    repo_->markDone(taskId);
}

void MainWindow::onMenuPendingClicked() {
    menuMode_ = MenuMode::Pending;
    if (menuPendingBtn_) menuPendingBtn_->setChecked(true);
    if (menuDoneBtn_) menuDoneBtn_->setChecked(false);
    reload();
}

void MainWindow::onMenuDoneClicked() {
    menuMode_ = MenuMode::Done;
    if (menuDoneBtn_) menuDoneBtn_->setChecked(true);
    if (menuPendingBtn_) menuPendingBtn_->setChecked(false);
    reload();
}

void MainWindow::onSettingsClicked() {
    // 设置入口已按用户要求从 UI 移除（齿轮已删除），保留桩函数防止链接失败。
}

void MainWindow::updateMenuBadges() {
    if (menuPendingBadge_) menuPendingBadge_->setText(QString::number(repo_->listByStatus(ReminderTask::Status::Pending, 1).size()));
    if (menuDoneBadge_) menuDoneBadge_->setText(QString::number(repo_->listByStatus(ReminderTask::Status::Done, 1).size()));
}


void MainWindow::onItemDeleteClicked(int taskId) {
    // 1. 查任务，给用户看预览
    auto t = repo_->findById(taskId);
    if (!t.has_value()) {
        statusBar()->showMessage(QStringLiteral("任务不存在"), 2500);
        return;
    }
    // 截取前 30 字符作为预览，避免长内容撑爆弹窗
    QString preview = t->content;
    if (preview.size() > 30) {
        preview = preview.left(30) + QStringLiteral("…");
    }
    const QString timeStr = t->scheduledAt.toString(QStringLiteral("yyyy-MM-dd HH:mm"));
    const QString text = QStringLiteral("确定要删除这条提醒吗？\n\n内容：%1\n时间：%2")
                             .arg(preview, timeStr);

    // 2. 二次确认
    if (!confirmDialog(QStringLiteral("删除确认"), text)) {
        return;
    }

    // 3. 执行删除
    const bool ok = repo_->remove(taskId);
    if (ok) {
        statusBar()->showMessage(QStringLiteral("已删除"), 2000);
        if (scheduler_) scheduler_->refresh();
    } else {
        statusBar()->showMessage(QStringLiteral("删除失败"), 2500);
    }
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (popup_ && popup_->isVisible()) {
        // 不应在此处隐藏弹窗（弹窗是独立的生命周期）
    }
    event->ignore();
    hide();
}

}  // namespace reminder
