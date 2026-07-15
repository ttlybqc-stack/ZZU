#include "mainwindow.h"
#include "./ui_mainwindow.h"
#include "page_home.h"
#include "page_import.h"
#include "page_words.h"
#include <QMessageBox>
#include <QPushButton>

// ================================================================================
// MainWindow — 主窗口
// 重构后只负责：侧边栏导航、页面切换、全局样式、退出登录
// 各页面逻辑已拆分到独立的 Page 组件中
// ================================================================================

MainWindow::MainWindow(const User &user, QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_currentUser(user)
{
    init();
}

MainWindow::~MainWindow()
{
    delete ui;
}

// ================================================================================
// 初始化
// ================================================================================

void MainWindow::init()
{
    // 1. 加载 UI（只有侧边栏 + QStackedWidget 空壳）
    ui->setupUi(this);

    // 2. 应用全局样式
    applyMainStyle();

    // 3. 确保数据库连接
    auto& db = DataBaseManager::getInstance();
    db.connect();

    // ===== 左侧导航栏初始化 =====
    m_navGroup = new QButtonGroup(this);
    m_navGroup->setExclusive(true);
    m_navGroup->addButton(ui->navHomeBtn, 0);    // 首页
    m_navGroup->addButton(ui->navReviewBtn, 1);   // 复习
    m_navGroup->addButton(ui->navWordsBtn, 2);    // 生词本
    m_navGroup->addButton(ui->navImportBtn, 3);   // 导入导出
    m_navGroup->addButton(ui->navStatsBtn, 4);    // 学习统计

    connect(m_navGroup, QOverload<int>::of(&QButtonGroup::idClicked),
            this, &MainWindow::onNavButtonClicked);

    ui->stackedWidget->setCurrentIndex(0);
    ui->navHomeBtn->setChecked(true);

    // ===== 退出登录按钮样式 =====
    ui->navLogoutBtn->setStyleSheet("QPushButton {"
        "background-color: transparent;"
        "border: 1px solid #ef4444;"
        "color: #ef4444;"
        "border-radius: 8px;"
        "padding: 8px 16px;"
        "font-size: 13px;"
        "} QPushButton:hover {"
        "background-color: #fef2f2;"
        "}");
    connect(ui->navLogoutBtn, &QPushButton::clicked,
            this, &MainWindow::onLogoutClicked);

    // ===== 创建各页面组件 =====

    // 首页概览 — 最复杂的页面，包含表格/闪卡/搜索/分页/打卡/统计
    m_pageHome = new PageHome(m_currentUser.id, QString(), this);
    ui->pageHome->setLayout(new QVBoxLayout);
    ui->pageHome->layout()->setContentsMargins(0, 0, 0, 0);
    ui->pageHome->layout()->addWidget(m_pageHome);

    // 导入导出页面 — 自包含的导入导出逻辑
    m_pageImport = new PageImport(m_currentUser.id, this);
    ui->pageImport->setLayout(new QVBoxLayout);
    ui->pageImport->layout()->setContentsMargins(0, 0, 0, 0);
    ui->pageImport->layout()->addWidget(m_pageImport);
    connect(m_pageImport, &PageImport::importCompleted,
            this, &MainWindow::onImportCompleted);

    // 生词本页面 — 收藏单词管理
    m_pageWords = new PageWords(m_currentUser.id, m_pageHome->getApiKey(), this);
    ui->pageWords->setLayout(new QVBoxLayout);
    ui->pageWords->layout()->setContentsMargins(0, 0, 0, 0);
    ui->pageWords->layout()->addWidget(m_pageWords);

    // ===== 管理员专属：重置密码按钮 =====
    setupAdminButton();

    // 状态栏提示
    statusBar()->showMessage("点击表格中的单词行，可以查看单词详情。");
}

// ================================================================================
// 全局样式
// ================================================================================

void MainWindow::applyMainStyle()
{
    setWindowTitle("英语词汇学习助手");
    setMinimumSize(980, 680);
    resize(1080, 720);

    setStyleSheet(R"(
        QMainWindow { background-color: #f4f7fb; }
        QWidget#centralwidget { background-color: #f4f7fb; }

        /* 统计卡片 */
        QWidget#totalWordsCard, QWidget#pageInfoCard, QWidget#searchStatusCard,
        QWidget#studyTodayCard, QWidget#knownWordsCard {
            background-color: #ffffff;
            border: 1px solid #e3e8f0;
            border-radius: 12px;
        }
        QWidget#headerWidget {
            background-color: #ffffff;
            border: 1px solid #e3e8f0;
            border-radius: 14px;
        }
        QWidget#dateCard {
            background-color: #f8fafc;
            border: 1.5px solid #e2e8f0;
            border-radius: 12px;
        }

        /* 日期卡片文字 */
        QLabel#dateDayLabel { color: #1e3a8a; font-size: 32px; font-weight: 800; }
        QLabel#dateWeekdayLabel { color: #475569; font-size: 12px; font-weight: 600; }
        QLabel#dateFullLabel { color: #94a3b8; font-size: 10px; }

        /* 统计卡片左侧色条 */
        QWidget#totalWordsCard { border-left: 4px solid #2563eb; }
        QWidget#pageInfoCard { border-left: 4px solid #7c3aed; }
        QWidget#searchStatusCard { border-left: 4px solid #059669; }
        QWidget#studyTodayCard { border-left: 4px solid #f59e0b; }
        QWidget#knownWordsCard { border-left: 4px solid #8b5cf6; }

        /* 标题 */
        QLabel#titleLabel { color: #1f2937; font-size: 24px; font-weight: 700; }
        QLabel#subTitleLabel { color: #6b7280; font-size: 13px; }
        QLabel { color: #374151; font-size: 13px; }
        QLabel#checkinCountLabel { color: #2563eb; font-size: 14px; font-weight: 600; }

        /* 统计卡片 */
        QLabel#statTotalWordsTitle, QLabel#statPageTitle, QLabel#statSearchTitle,
        QLabel#statStudyTodayTitle, QLabel#statKnownTitle {
            color: #6b7280; font-size: 12px; font-weight: 600;
        }
        QLabel#statTotalWordsValue, QLabel#statPageValue, QLabel#statSearchValue,
        QLabel#statStudyTodayValue, QLabel#statKnownValue {
            color: #111827; font-size: 18px; font-weight: 700;
        }

        /* 输入控件 */
        QLineEdit, QSpinBox, QComboBox {
            background-color: #ffffff;
            border: 1px solid #d1d5db;
            border-radius: 8px;
            padding: 6px 10px;
            color: #111827;
            font-size: 13px;
        }
        QLineEdit:focus, QSpinBox:focus, QComboBox:focus { border: 1px solid #3b82f6; }

        /* 通用按钮 */
        QPushButton {
            background-color: #2563eb;
            color: #ffffff;
            border: none;
            border-radius: 8px;
            padding: 7px 14px;
            font-size: 13px;
            font-weight: 600;
        }
        QPushButton:hover { background-color: #1d4ed8; }
        QPushButton:pressed { background-color: #1e40af; }
        QPushButton:disabled { background-color: #cbd5e1; color: #64748b; }

        /* 导入按钮 */
        QPushButton#importWordsBtn { background-color: #059669; }
        QPushButton#importWordsBtn:hover { background-color: #047857; }

        /* 分页按钮 */
        QPushButton#prevBtn, QPushButton#nextBtn {
            background-color: #eef4ff;
            color: #1d4ed8;
            border: 1px solid #bfdbfe;
        }
        QPushButton#prevBtn:hover, QPushButton#nextBtn:hover { background-color: #dbeafe; }
        QPushButton#prevBtn:disabled, QPushButton#nextBtn:disabled {
            background-color: #f1f5f9;
            color: #94a3b8;
            border: 1px solid #e2e8f0;
        }

        /* 卡片视图 */
        QScrollArea#cardScrollArea { background-color: transparent; border: none; }
        QWidget#cardContainer { background-color: transparent; }

        /* 表格 */
        QTableWidget {
            background-color: #ffffff;
            alternate-background-color: #f8fafc;
            border: 1px solid #e3e8f0;
            border-radius: 12px;
            color: #111827;
            gridline-color: #eef2f7;
            selection-background-color: #dbeafe;
            selection-color: #1e3a8a;
            font-size: 13px;
        }
        QHeaderView::section {
            background-color: #eef4ff;
            color: #1f2937;
            border: none;
            border-bottom: 1px solid #dbe4f0;
            padding: 8px;
            font-weight: 700;
        }

        /* 状态栏与侧边栏 */
        QStatusBar { background-color: #f4f7fb; color: #6b7280; }
        QWidget#navWidget { background-color: #ffffff; border-right: 1px solid #e3e8f0; }
        QLabel#navLogoLabel { color: #1f2937; font-size: 34px; font-weight: 800; }
        QLabel#navTitleLabel { color: #1f2937; font-size: 15px; font-weight: 700; padding-bottom: 8px; }

        /* 导航按钮 */
        QPushButton#navHomeBtn, QPushButton#navReviewBtn,
        QPushButton#navWordsBtn, QPushButton#navImportBtn,
        QPushButton#navStatsBtn {
            background-color: transparent;
            color: #475569;
            border: none;
            border-radius: 8px;
            padding: 10px 14px;
            font-size: 14px;
            font-weight: 600;
            text-align: left;
        }
        QPushButton#navHomeBtn:hover, QPushButton#navReviewBtn:hover,
        QPushButton#navWordsBtn:hover, QPushButton#navImportBtn:hover,
        QPushButton#navStatsBtn:hover {
            background-color: #eef4ff;
            color: #1d4ed8;
        }
        QPushButton#navHomeBtn:checked, QPushButton#navReviewBtn:checked,
        QPushButton#navWordsBtn:checked, QPushButton#navImportBtn:checked,
        QPushButton#navStatsBtn:checked {
            background-color: #2563eb;
            color: #ffffff;
        }
        QStackedWidget#stackedWidget { background-color: #f4f7fb; border: none; }
    )");
}

// ================================================================================
// 管理员按钮
// ================================================================================

void MainWindow::setupAdminButton()
{
    if (m_currentUser.role != "admin") return;

    // 在首页的 checkin 布局中添加重置密码按钮
    // PageHome 的 checkinLayout 中 insertWidget(index 4)
    // 注意：这需要在 PageHome 内部操作，通过查找子控件实现
    QWidget *homeWidget = ui->pageHome;
    QPushButton *resetPwdBtn = homeWidget->findChild<QPushButton*>("resetPwdBtn");
    if (!resetPwdBtn) {
        resetPwdBtn = new QPushButton("重置密码", homeWidget);
        resetPwdBtn->setObjectName("resetPwdBtn");
        resetPwdBtn->setStyleSheet(
            "QPushButton { background-color: #dc2626; color: #ffffff; border-radius: 8px; "
            "padding: 7px 14px; font-size: 13px; font-weight: 600; }"
            "QPushButton:hover { background-color: #b91c1c; }"
        );
        // 放到 PageHome 的 apiKeyEdit 旁边
        QLineEdit *apiEdit = homeWidget->findChild<QLineEdit*>("apiKeyEdit");
        if (apiEdit && apiEdit->parentWidget()) {
            QHBoxLayout *checkinLayout = qobject_cast<QHBoxLayout*>(
                apiEdit->parentWidget()->parentWidget()->layout());
            if (!checkinLayout) {
                // 尝试通过 parent 查找
                checkinLayout = qobject_cast<QHBoxLayout*>(
                    apiEdit->parentWidget()->layout() ?
                    apiEdit->parentWidget()->layout()->parentWidget()->findChild<QHBoxLayout*>()
                    : nullptr);
            }
            if (checkinLayout) {
                checkinLayout->addWidget(resetPwdBtn);
            }
        }
    }

    connect(resetPwdBtn, &QPushButton::clicked, this, [this]() {
        // 调用 PageHome 的重置密码方法
        m_pageHome->onResetPasswordClicked();
    });
}

// ================================================================================
// 页面切换
// ================================================================================

void MainWindow::onNavButtonClicked(int index)
{
    ui->stackedWidget->setCurrentIndex(index);

    // 切换到生词本时刷新数据
    if (index == 2) {
        m_pageWords->refreshWordsPage();
    }
}

// ================================================================================
// 导入完成回调
// ================================================================================

void MainWindow::onImportCompleted()
{
    // 导入完成后刷新首页数据
    m_pageHome->refreshAll();
    statusBar()->showMessage("词库已更新，首页数据已刷新。");
}

// ================================================================================
// 退出登录
// ================================================================================

void MainWindow::onLogoutClicked()
{
    QMessageBox::StandardButton reply;
    reply = QMessageBox::question(this, "退出登录",
                                  "确定要退出当前账号吗？",
                                  QMessageBox::Yes | QMessageBox::No);
    if (reply == QMessageBox::Yes) {
        this->close();
    }
}
