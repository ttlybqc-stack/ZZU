// ================================================================================
// 文件：mainwindow.cpp
// 功能：主窗口类的实现 — 侧边栏导航系统、9 个功能页面的创建与切换、全局样式管理
//
// 核心架构说明：
//   1. 导航栏使用 QButtonGroup（互斥模式）实现单选导航
//      — 9 个按钮分别映射 QStackedWidget 的 9 个页面（index 0-8）
//      — 按钮 checkable 属性由 UI 文件设置，QButtonGroup::setExclusive(true) 确保单选
//   2. 各功能页面（Page* 类）创建后嵌入 QStackedWidget 中的占位 QWidget
//      — PageHome 等作为子控件添加到 pageHome/pageWords 等占位容器中
//      — 使用 QVBoxLayout 使子页面填满整个容器
//   3. 信号槽连接实现页面间通信
//      — PageImport::importCompleted → MainWindow::onImportCompleted → 刷新首页数据
//      — QButtonGroup::idClicked → MainWindow::onNavButtonClicked → 切换页面 + 刷新数据
//   4. 全局样式通过 applyMainStyle() 中的 QSS 样式表统一管理
// ================================================================================

#include "mainwindow.h"
#include "./ui_mainwindow.h"
#include "page_home.h"
#include "page_import.h"
#include "page_words.h"
#include "page_quiz.h"
#include "page_review.h"
#include "page_stats.h"
#include "page_sentences.h"
#include "page_tagfilter.h"
#include "page_ebbinghaus.h"
#include <QMessageBox>
#include <QLabel>

// ================================================================================
// 构造函数
// ================================================================================

// 【功能】MainWindow 构造函数 — 初始化主窗口框架
// 【参数】
//   user   — 当前登录用户，包含 ID、用户名、角色等信息
//   parent — 父窗口指针，默认为 nullptr
// 【核心逻辑】
//   1. 通过初始化列表保存用户信息到 m_currentUser
//   2. 调用 init() 完成所有初始化工作（UI、导航、页面创建、信号连接）
MainWindow::MainWindow(const User &user, QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)        // 通过 new 创建 Qt Designer 生成的 UI 对象
    , m_currentUser(user)           // 保存登录用户信息，供各个子页面使用
{
    init();  // 统一初始化入口
}

// ================================================================================
// 析构函数
// ================================================================================

// 【功能】资源释放
// 【核心逻辑】只释放 ui 对象。子页面（m_pageHome 等）作为 QWidget 子控件，
//   Qt 父对象机制会自动级联释放，无需手动 delete。
MainWindow::~MainWindow()
{
    delete ui;
}

// ================================================================================
// init() — 统一初始化入口
// ================================================================================

// 【功能】完成主窗口的所有初始化工作
// 【核心逻辑】
//   1. 加载 UI 文件（setupUi）并应用全局样式
//   2. 确保数据库连接可用
//   3. 初始化左侧导航栏（QButtonGroup 互斥按钮组）
//   4. 依次创建 9 个功能页面并挂载到 QStackedWidget 的对应位置
//   5. 连接各页面之间的信号槽（如导入完成后自动刷新首页）
//
// 【设计说明】
//   — QButtonGroup::setExclusive(true)：确保导航栏中同时只有一个按钮处于 checked 状态，
//     实现类似 Tab 的互斥导航效果
//   — 每个页面的容器（pageHome/pageWords 等）是在 UI 文件中预设的空白 QWidget，
//     此处通过 QVBoxLayout 将具体的 Page* 实例填入其中，使页面填满容器
//   — PageHome 的构造函数需要 API Key，通过 m_pageHome->getApiKey() 传递给
//     后续需要 AI 功能的页面（PageWords、PageTagFilter、PageEbbinghaus）
void MainWindow::init()
{
    // 加载 Qt Designer 生成的 UI 布局（侧边栏、占位容器、状态栏等）
    ui->setupUi(this);

    // 应用全局 QSS 样式表
    applyMainStyle();

    // ===== 确保数据库连接 =====
    // 使用单例模式获取数据库管理器并建立连接
    auto& db = DataBaseManager::getInstance();
    db.connect();

    // ===== 左侧导航栏初始化 =====
    // 创建互斥按钮组，实现导航按钮的单选效果
    m_navGroup = new QButtonGroup(this);
    m_navGroup->setExclusive(true);  // 互斥模式：同一时间只有一个按钮处于选中状态

    // 将 UI 文件中预设的 9 个导航按钮加入按钮组，并分配唯一 ID
    // ID 与 QStackedWidget 的页面索引一一对应：
    //   0 = 首页  1 = 复习  2 = 生词本  3 = 导入  4 = 统计
    //   5 = 测试  6 = 筛选  7 = 艾宾浩斯  8 = 长难句
    m_navGroup->addButton(ui->navHomeBtn,    0);  // 首页概览
    m_navGroup->addButton(ui->navReviewBtn,  1);  // 复习巩固
    m_navGroup->addButton(ui->navWordsBtn,   2);  // 生词本
    m_navGroup->addButton(ui->navImportBtn,  3);  // 词库导入导出
    m_navGroup->addButton(ui->navStatsBtn,   4);  // 学习统计
    m_navGroup->addButton(ui->navDev1Btn,    5);  // 单词测试（开发功能1）
    m_navGroup->addButton(ui->navDev2Btn,    6);  // 单词筛选（开发功能2）
    m_navGroup->addButton(ui->navDev3Btn,    7);  // 艾宾浩斯（开发功能3）
    m_navGroup->addButton(ui->navDev4Btn,    8);  // 长难句（开发功能4）

    // 连接按钮组信号：当任一个按钮被点击时，触发 onNavButtonClicked 槽函数
    // QOverload<int>::of(&QButtonGroup::idClicked) 用于解决 idClicked 信号的重载歧义
    // （Qt 5 中有 int 和 QAbstractButton* 两个重载版本，需要明确指定）
    connect(m_navGroup, QOverload<int>::of(&QButtonGroup::idClicked),
            this, &MainWindow::onNavButtonClicked);

    // 默认显示首页（index 0），并设置对应导航按钮为选中态
    ui->stackedWidget->setCurrentIndex(0);
    ui->navHomeBtn->setChecked(true);

    // ===== 退出登录按钮样式 =====
    // 退出登录使用红色边框+红色文字的警示风格，与其他蓝色导航按钮形成视觉区分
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
    // 连接退出登录按钮点击信号
    connect(ui->navLogoutBtn, &QPushButton::clicked,
            this, &MainWindow::onLogoutClicked);

    // ===== 创建各页面组件 =====

    // --- 页面 0: 首页概览 ---
    // PageHome 需要用户 ID 和角色（角色决定是否显示管理员功能按钮）
    m_pageHome = new PageHome(m_currentUser.id, m_currentUser.role, QString(), this);
    ui->pageHome->setLayout(new QVBoxLayout);          // 创建垂直布局
    ui->pageHome->layout()->setContentsMargins(0, 0, 0, 0);  // 无边距，让子页面填满整个容器
    ui->pageHome->layout()->addWidget(m_pageHome);     // 将首页组件嵌入容器

    // --- 页面 3: 导入导出页面 ---
    m_pageImport = new PageImport(m_currentUser.id, this);
    ui->pageImport->setLayout(new QVBoxLayout);
    ui->pageImport->layout()->setContentsMargins(0, 0, 0, 0);
    ui->pageImport->layout()->addWidget(m_pageImport);
    // 连接导入完成信号：当用户完成词库导入后，通知主窗口刷新首页数据
    connect(m_pageImport, &PageImport::importCompleted,
            this, &MainWindow::onImportCompleted);

    // --- 页面 2: 生词本页面 ---
    // PageWords 需要用户 ID 和 API Key（用于 AI 翻译功能）
    // API Key 从 PageHome 获取，确保配置的统一管理
    m_pageWords = new PageWords(m_currentUser.id, m_pageHome->getApiKey(), this);
    ui->pageWords->setLayout(new QVBoxLayout);
    ui->pageWords->layout()->setContentsMargins(0, 0, 0, 0);
    ui->pageWords->layout()->addWidget(m_pageWords);

    // --- 页面 1: 复习巩固页面 ---
    // PageReview 不直接在构造函数中设置用户 ID（先创建后设置）
    m_pageReview = new PageReview(this);
    m_pageReview->setUserId(m_currentUser.id);  // 延迟设置用户 ID
    ui->pageReview->setLayout(new QVBoxLayout);
    ui->pageReview->layout()->setContentsMargins(0, 0, 0, 0);
    ui->pageReview->layout()->addWidget(m_pageReview);

    // --- 页面 4: 学习统计页面 ---
    m_pageStats = new PageStats(m_currentUser.id, this);
    ui->pageStats->setLayout(new QVBoxLayout);
    ui->pageStats->layout()->setContentsMargins(0, 0, 0, 0);
    ui->pageStats->layout()->addWidget(m_pageStats);

    // --- 页面 5: 单词测试页面（原 navDev1Btn） ---
    m_pageQuiz = new PageQuiz(m_currentUser.id, this);
    ui->pageDev1->setLayout(new QVBoxLayout);
    ui->pageDev1->layout()->setContentsMargins(0, 0, 0, 0);
    ui->pageDev1->layout()->addWidget(m_pageQuiz);

    // --- 页面 6: 单词筛选页面（原 navDev2Btn） ---
    m_pageTagFilter = new PageTagFilter(m_currentUser.id, m_pageHome->getApiKey(), this);
    ui->pageDev2->setLayout(new QVBoxLayout);
    ui->pageDev2->layout()->setContentsMargins(0, 0, 0, 0);
    ui->pageDev2->layout()->addWidget(m_pageTagFilter);

    // --- 页面 7: 艾宾浩斯遗忘曲线 + AI 语法测试（原 navDev3Btn） ---
    m_pageEbbinghaus = new PageEbbinghaus(m_currentUser.id, m_pageHome->getApiKey(), this);
    ui->pageDev3->setLayout(new QVBoxLayout);
    ui->pageDev3->layout()->setContentsMargins(0, 0, 0, 0);
    ui->pageDev3->layout()->addWidget(m_pageEbbinghaus);
    // 动态修改导航按钮文本，反映实际功能（UI 文件中按钮文本可能不同）
    ui->navDev3Btn->setText("🧠 艾宾浩斯巩固");

    // --- 页面 8: 长难句精读页面（原 navDev4Btn） ---
    m_pageSentences = new PageSentences(ui->pageDev4);
    QVBoxLayout *layout4 = new QVBoxLayout(ui->pageDev4);
    layout4->setContentsMargins(0, 0, 0, 0);
    layout4->addWidget(m_pageSentences);

    // 在状态栏显示操作提示
    statusBar()->showMessage("点击表格中的单词行，可以查看单词详情。");
}

// ================================================================================
// applyMainStyle() — 全局样式表
// ================================================================================

// 【功能】应用全局 QSS 样式表，统一管理所有组件的视觉风格
// 【核心逻辑】
//   1. 设置窗口标题和默认/最小尺寸
//   2. 通过 setStyleSheet() 加载大型 QSS 样式表
//
// 【样式设计说明】
//   — 整体采用蓝紫色系配色方案（#2563eb 主色 #6366f1 辅助色），风格统一
//   — 导航按钮：未选中 = 透明背景灰色文字，悬停 = 浅蓝背景蓝色文字，选中 = 蓝色背景白色文字
//   — 统计卡片：左侧彩色边框（border-left）作为视觉区分标识
//   — 表格：背景白色、交替行色、选中行蓝色高亮
//   — QSS 使用原始字符串字面量 R"(...)" 避免大量转义字符
void MainWindow::applyMainStyle()
{
    // 设置窗口标题和尺寸
    setWindowTitle("英语词汇学习助手");
    setMinimumSize(980, 680);   // 最小尺寸，防止布局崩溃
    resize(1080, 720);          // 默认尺寸

    // QSS 样式表：使用 C++ 原始字符串 R"(...)" 方便书写多行 CSS 语法
    setStyleSheet(R"(
        /* ===== 窗口和主背景 ===== */
        QMainWindow { background-color: #f4f7fb; }
        QWidget#centralwidget { background-color: #f4f7fb; }

        /* ===== 首页统计卡片 ===== */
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

        /* ===== 日期显示标签 ===== */
        QLabel#dateDayLabel { color: #1e3a8a; font-size: 32px; font-weight: 800; }
        QLabel#dateWeekdayLabel { color: #475569; font-size: 12px; font-weight: 600; }
        QLabel#dateFullLabel { color: #94a3b8; font-size: 10px; }

        /* ===== 卡片左侧彩色标识条（通过不同颜色快速区分卡片类型） ===== */
        QWidget#totalWordsCard { border-left: 4px solid #2563eb; }    /* 蓝色：总词数 */
        QWidget#pageInfoCard { border-left: 4px solid #7c3aed; }      /* 紫色：页面信息 */
        QWidget#searchStatusCard { border-left: 4px solid #059669; }  /* 绿色：搜索状态 */
        QWidget#studyTodayCard { border-left: 4px solid #f59e0b; }    /* 橙色：今日学习 */
        QWidget#knownWordsCard { border-left: 4px solid #8b5cf6; }    /* 紫罗兰：已掌握 */

        /* ===== 通用标签样式 ===== */
        QLabel#titleLabel { color: #1f2937; font-size: 24px; font-weight: 700; }
        QLabel#subTitleLabel { color: #6b7280; font-size: 13px; }
        QLabel { color: #374151; font-size: 13px; }
        QLabel#checkinCountLabel { color: #2563eb; font-size: 14px; font-weight: 600; }

        /* ===== 统计卡片标题和数值 ===== */
        QLabel#statTotalWordsTitle, QLabel#statPageTitle, QLabel#statSearchTitle,
        QLabel#statStudyTodayTitle, QLabel#statKnownTitle {
            color: #6b7280; font-size: 12px; font-weight: 600;
        }
        QLabel#statTotalWordsValue, QLabel#statPageValue, QLabel#statSearchValue,
        QLabel#statStudyTodayValue, QLabel#statKnownValue {
            color: #111827; font-size: 18px; font-weight: 700;
        }

        /* ===== 输入组件（输入框、数字框、下拉框） ===== */
        QLineEdit, QSpinBox, QComboBox {
            background-color: #ffffff;
            border: 1px solid #d1d5db;
            border-radius: 8px;
            padding: 6px 10px;
            color: #111827;
            font-size: 13px;
        }
        QLineEdit:focus, QSpinBox:focus, QComboBox:focus { border: 1px solid #3b82f6; }

        /* ===== 通用按钮 ===== */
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

        /* ===== 导入按钮特殊样式（绿色，表示正向操作） ===== */
        QPushButton#importWordsBtn { background-color: #059669; }
        QPushButton#importWordsBtn:hover { background-color: #047857; }

        /* ===== 分页按钮 ===== */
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

        /* ===== 滚动区域 ===== */
        QScrollArea#cardScrollArea { background-color: transparent; border: none; }
        QWidget#cardContainer { background-color: transparent; }

        /* ===== 表格控件 ===== */
        QTableWidget {
            background-color: #ffffff;
            alternate-background-color: #f8fafc;        /* 交替行颜色 */
            border: 1px solid #e3e8f0;
            border-radius: 12px;
            color: #111827;
            gridline-color: #eef2f7;
            selection-background-color: #dbeafe;         /* 选中行蓝色高亮 */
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
        QHeaderView#wordsHeader::section {
            border-right: 1px solid #dbe4f0;
        }
        QHeaderView#wordsHeader::section:last {
            border-right: none;
        }
        QTableWidget#wordsTable::item {
            border-right: 1px solid #e3e8f0;
        }

        QStatusBar { background-color: #f4f7fb; color: #6b7280; }

        /* ===== 左侧导航栏 ===== */
        QWidget#navWidget { background-color: #ffffff; border-right: 1px solid #e3e8f0; }
        QLabel#navLogoLabel { color: #1f2937; font-size: 34px; font-weight: 800; }
        QLabel#navTitleLabel { color: #1f2937; font-size: 15px; font-weight: 700; padding-bottom: 8px; }

        /* 导航按钮默认状态：透明背景、灰色文字 */
        QPushButton#navHomeBtn, QPushButton#navReviewBtn,
        QPushButton#navWordsBtn, QPushButton#navImportBtn,
        QPushButton#navStatsBtn, QPushButton#navDev1Btn,
        QPushButton#navDev2Btn, QPushButton#navDev3Btn, QPushButton#navDev4Btn {
            background-color: transparent;
            color: #475569;
            border: none;
            border-radius: 8px;
            padding: 10px 14px;
            font-size: 14px;
            font-weight: 600;
            text-align: left;
        }
        /* 导航按钮悬停状态：浅蓝背景、蓝色文字 */
        QPushButton#navHomeBtn:hover, QPushButton#navReviewBtn:hover,
        QPushButton#navWordsBtn:hover, QPushButton#navImportBtn:hover,
        QPushButton#navStatsBtn:hover, QPushButton#navDev1Btn:hover,
        QPushButton#navDev2Btn:hover, QPushButton#navDev3Btn:hover, QPushButton#navDev4Btn:hover {
            background-color: #eef4ff;
            color: #1d4ed8;
        }
        /* 导航按钮选中状态（QButtonGroup 管理的 checked 状态）：蓝色背景、白色文字 */
        QPushButton#navHomeBtn:checked, QPushButton#navReviewBtn:checked,
        QPushButton#navWordsBtn:checked, QPushButton#navImportBtn:checked,
        QPushButton#navStatsBtn:checked, QPushButton#navDev1Btn:checked,
        QPushButton#navDev2Btn:checked, QPushButton#navDev3Btn:checked, QPushButton#navDev4Btn:checked {
            background-color: #2563eb;
            color: #ffffff;
        }

        QStackedWidget#stackedWidget { background-color: #f4f7fb; border: none; }
    )");
}

// ================================================================================
// onNavButtonClicked() — 页面切换
// ================================================================================

// 【功能】响应导航按钮点击，切换到对应的功能页面
// 【参数】
//   index — 按钮 ID（与 QStackedWidget 页面索引一致）
//           0=首页  1=复习  2=生词本  3=导入  4=统计
//           5=测试  6=筛选  7=艾宾浩斯  8=长难句
// 【核心逻辑】
//   1. 调用 QStackedWidget::setCurrentIndex() 切换显示页面
//   2. 根据切换到的页面类型，触发对应的刷新逻辑，确保数据是最新的：
//      — 生词本(index 2)：刷新单词列表
//      — 复习(index 1)：刷新复习内容
//      — 测试(index 5)：刷新测试题目
//      — 艾宾浩斯(index 7)：刷新遗忘曲线数据和测试题
//      — 首页(index 0)、导入(index 3)、统计(index 4)、筛选(index 6)、长难句(index 8)：无需额外刷新
// 【设计说明】
//   — 为什么在切换时才刷新？因为这些页面的数据可能被其他页面（如导入页）修改，
//     切换时刷新确保用户看到的是最新数据，而不必依赖定时器轮询或复杂的观察者模式
void MainWindow::onNavButtonClicked(int index)
{
    // 切换到目标页面
    ui->stackedWidget->setCurrentIndex(index);

    // 根据目标页面类型触发对应的数据刷新
    if (index == 2) {
        // 生词本：刷新单词列表（可能有新导入或删除的单词）
        m_pageWords->refreshWordsPage();
    } else if (index == 1) {
        // 复习巩固：刷新复习数据（学习进度可能已更新）
        m_pageReview->refreshReviewPage();
    } else if (index == 5) {
        // 单词测试：刷新测试题目（可能换了新的测试集）
        m_pageQuiz->refresh();
    } else if (index == 6) {
        // 单词筛选页面：当前无额外刷新逻辑（筛选条件由用户手动触发）
    } else if (index == 7) {
        // 艾宾浩斯巩固：刷新遗忘曲线数据和 AI 语法测试题
        m_pageEbbinghaus->refresh();
    }
    // 其他页面（0=首页, 3=导入, 4=统计, 8=长难句）：无需额外刷新
}

// ================================================================================
// onImportCompleted() — 导入完成回调
// ================================================================================

// 【功能】响应词库导入完成事件，刷新首页数据
// 【核心逻辑】
//   1. 调用 PageHome::refreshAll() 刷新首页的所有统计面板
//   2. 在状态栏显示操作结果提示
// 【设计说明】
//   — PageImport（导入页）和 PageHome（首页）是独立的页面组件，不应互相依赖
//   — 通过 MainWindow 作为中介者（Mediator 模式），在导入页发出 importCompleted 信号后，
//     由主窗口协调触发首页刷新，保持了页面组件之间的解耦
void MainWindow::onImportCompleted()
{
    // 刷新首页所有数据面板（单词总数、今日学习量、已掌握数量等）
    m_pageHome->refreshAll();
    // 状态栏提示用户操作已完成
    statusBar()->showMessage("词库已更新，首页数据已刷新。");
}

// ================================================================================
// onLogoutClicked() — 退出登录
// ================================================================================

// 【功能】退出登录按钮点击处理
// 【核心逻辑】
//   1. 弹出确认对话框（Yes/No），防止误操作
//   2. 用户确认后调用 close() 关闭主窗口
//   3. 主窗口关闭导致 QApplication::exec() 返回，程序回到 main.cpp 的 while 循环
//   4. while 循环中的 break 使程序退出
// 【设计说明】
//   — 使用 QMessageBox::question 而非直接关窗，给用户二次确认的机会
//   — close() 只关闭窗口，不立即退出程序；实际的程序退出由 main.cpp 中 exec() 返回后的流程控制
void MainWindow::onLogoutClicked()
{
    QMessageBox::StandardButton reply;
    reply = QMessageBox::question(this, "退出登录",
                                  "确定要退出当前账号吗？",
                                  QMessageBox::Yes | QMessageBox::No);
    if (reply == QMessageBox::Yes) {
        this->close();  // 关闭主窗口，触发主事件循环退出
    }
}
