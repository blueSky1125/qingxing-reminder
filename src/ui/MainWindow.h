#pragma once

#include "core/ReminderTask.h"

#include <QDateTime>
#include <QMainWindow>

#include <vector>

class QLabel;
class QListWidget;
class QLineEdit;
class QPushButton;
class QVBoxLayout;

namespace reminder {

class ReminderRepository;
class AddReminderDialog;
class Scheduler;
class ReminderPopup;
class TrayIcon;

// 应用主窗口（按新UI.png 设计）。
// - 顶部：🔔 红色 logo + 标题 + 副标题 + 搜索框
// - 左侧菜单：新建提醒 / 清空已完成 / 待提醒 [N] / 已完成 [N] / 底部提示卡
// - 主区：3 张统计卡 + 筛选 tab（全部/今天/未来7天/自定义）+ 任务列表
// - 底部：共 N 个提醒 / 共 N 个已完成
// - 仿微信：关闭按钮只 hide() 到托盘
class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    MainWindow(ReminderRepository* repo,
               Scheduler* scheduler,
               ReminderPopup* popup,
               TrayIcon* tray = nullptr,
               QWidget* parent = nullptr);
    ~MainWindow() override;

    void reload();

    ReminderRepository* repo_;
    Scheduler* scheduler_;
    ReminderPopup* popup_;
    TrayIcon* tray_ = nullptr;
    AddReminderDialog* addDialog_ = nullptr;

signals:
    void quitRequested();
    // 关闭按钮被点 → 窗口隐藏到托盘（用于弹通知提醒用户应用还在）
    void hiddenToTray();

protected:
    void closeEvent(QCloseEvent* event) override;

private slots:
    // 左侧菜单
    void onAddClicked();
    void onMenuPendingClicked();
    void onMenuDoneClicked();
    void onSettingsClicked();

    // 搜索 + 筛选
    void onSearchTextChanged(const QString& text);
    void onFilterTodayClicked();
    void onFilter7DaysClicked();
    void onFilterAllClicked();

    // 列表项操作
    void onItemCompletedClicked(int taskId);
    void onItemEditClicked(int taskId);
    void onItemDeleteClicked(int taskId);

private:
    enum class MenuMode { Pending, Done };
    // tab 顺序：Today（默认）→ Next7Days → All
    enum class Range { Today, Next7Days, All };

    void setupUi();
    QWidget* buildTopBar();
    QWidget* buildSideMenu();
    QWidget* buildStatCards();
    QWidget* buildFilterBar();
    QWidget* buildListArea();
    QWidget* buildBottomBar();

    // 数据过滤
    std::vector<ReminderTask> fetchAndFilter();
    bool matchRange(const ReminderTask& t) const;
    bool matchSearch(const ReminderTask& t) const;

    // 弹中文确认框（替代 QMessageBox::question Yes/No）
    bool confirmDialog(const QString& title, const QString& text);

    // UI helpers
    QPushButton* makeFilterTab(const QString& text, bool checked);
    void updateMenuBadges();
    void updateStatCards();
    void updateBottomBar();


    // 顶部条
    QLineEdit* searchEdit_ = nullptr;

    // 左侧菜单
    QPushButton* menuPendingBtn_ = nullptr;
    QPushButton* menuDoneBtn_ = nullptr;
    QLabel* menuPendingBadge_ = nullptr;
    QLabel* menuDoneBadge_ = nullptr;

    // 统计卡
    QLabel* statPendingValue_ = nullptr;
    QLabel* statDoneValue_ = nullptr;
    QLabel* statTodayValue_ = nullptr;
    QLabel* statPendingSub_ = nullptr;
    QLabel* statDoneSub_ = nullptr;
    QLabel* statTodaySub_ = nullptr;

    // 筛选 tab（按用户要求顺序：今天 / 未来 7 天 / 全部）
    QPushButton* tabToday_ = nullptr;
    QPushButton* tab7Days_ = nullptr;
    QPushButton* tabAll_ = nullptr;

    // 列表
    QListWidget* listWidget_ = nullptr;
    QLabel* emptyLabel_ = nullptr;

    // 底部
    QLabel* bottomTotalLabel_ = nullptr;
    QLabel* bottomDoneLabel_ = nullptr;

    // 状态
    MenuMode menuMode_ = MenuMode::Pending;
    Range rangeMode_ = Range::Today;  // 默认今天
};

}  // namespace reminder
