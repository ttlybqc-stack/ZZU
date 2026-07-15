#include "mainwindow.h"
#include "./ui_mainwindow.h"
#include "aiservice.h"
#include "databasemanager.h"
#include "wordmanager.h"
#include "usermanager.h"
#include "worddetaildialog.h"
#include "flowlayout.h"
#include "flashcard.h"
#include <QDebug>
#include <QCoreApplication>
#include <QSqlQuery>
#include <QSqlError>
#include <QMessageBox>
#include <QAbstractItemView>
#include <QHeaderView>
#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QFileDialog>
#include <QSettings>
#include <QDate>
#include <QLineEdit>
#include <QProcess>
#include <QPrinter>
#include <QPageSize>
#include <QTextDocument>
#include <QDateTime>

// ================================================================================
// 构造函数与初始化
// ================================================================================

// 构造函数（无用户信息）
// 参数：parent — 父窗口指针
// 行为：调用 init() 进行通用初始化
MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    init();
}

// 构造函数（带用户信息）
// 参数：
//   user   — 当前登录用户信息
//   parent — 父窗口指针
// 行为：保存用户信息，然后调用 init() 进行通用初始化
MainWindow::MainWindow(const User &user, QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_currentUser(user)
{
    init();
}

// 初始化函数
// 功能：通用初始化逻辑，被两个构造函数调用
// 包括：UI 设置、样式应用、信号槽绑定、数据库连接、表格初始化、导航栏设置等
void MainWindow::init()
{
    // 1. 设置 UI（从 Qt Designer 生成的 ui_mainwindow.h 加载）
    ui->setupUi(this);

    // 2. 应用主窗口样式表
    applyMainStyle();

    // ===== 左侧导航栏初始化 =====
    // 创建按钮分组，实现导航按钮互斥选中
    m_navGroup = new QButtonGroup(this);
    m_navGroup->setExclusive(true);  // 互斥模式：只能选中一个按钮

    // 将导航按钮添加到分组，并设置对应的页面索引
    m_navGroup->addButton(ui->navHomeBtn, 0);      // 首页
    m_navGroup->addButton(ui->navReviewBtn, 1);    // 复习
    m_navGroup->addButton(ui->navWordsBtn, 2);     // 生词本
    m_navGroup->addButton(ui->navImportBtn, 3);    // 导入导出
    m_navGroup->addButton(ui->navStatsBtn, 4);     // 学习统计

    // 绑定导航按钮点击信号：点击按钮时切换到对应页面
    connect(m_navGroup, QOverload<int>::of(&QButtonGroup::idClicked),
            this, &MainWindow::onNavButtonClicked);

    // 默认显示首页（索引 0），选中首页按钮
    ui->stackedWidget->setCurrentIndex(0);
    ui->navHomeBtn->setChecked(true);

    // 设置退出登录按钮样式（红色边框，悬停变红底）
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

    // 绑定退出登录按钮点击事件
    connect(ui->navLogoutBtn, &QPushButton::clicked, this, &MainWindow::onLogoutClicked);

    // 绑定导入导出页面的按钮事件
    connect(ui->importBtn, &QPushButton::clicked, this, &MainWindow::onImportBtnClicked);
    connect(ui->exportBtn, &QPushButton::clicked, this, &MainWindow::onExportBtnClicked);

    // ===== 数据库连接 =====
    // 获取 DataBaseManager 单例并建立连接
    auto& db = DataBaseManager::getInstance();
    db.connect();

    // ===== 首页表格初始化 =====
    // 设置列数和表头
    ui->tableWidget->setColumnCount(4);
    ui->tableWidget->setHorizontalHeaderLabels(
        QStringList() << "ID" << "英文单词" << "中文释义" << "单词等级"
        );

    // 设置列宽度
    ui->tableWidget->setColumnWidth(0, 70);   // ID 列
    ui->tableWidget->setColumnWidth(1, 180);  // 英文单词列
    ui->tableWidget->setColumnWidth(2, 420);  // 中文释义列
    ui->tableWidget->setColumnWidth(3, 120);  // 单词等级列

    // 表格样式设置
    ui->tableWidget->horizontalHeader()->setStretchLastSection(true);  // 最后一列自适应
    ui->tableWidget->setSelectionBehavior(QAbstractItemView::SelectRows);  // 整行选中
    ui->tableWidget->setEditTriggers(QAbstractItemView::NoEditTriggers);   // 禁止编辑
    ui->tableWidget->setAlternatingRowColors(true);  // 交替行颜色
    ui->tableWidget->setShowGrid(false);             // 不显示网格线
    ui->tableWidget->verticalHeader()->setVisible(false);  // 隐藏行号
    ui->tableWidget->verticalHeader()->setDefaultSectionSize(38);  // 行高
    ui->tableWidget->horizontalHeader()->setFixedHeight(40);      // 表头高度
    ui->tableWidget->horizontalHeader()->setDefaultAlignment(Qt::AlignCenter);  // 表头居中

    // ===== 信号槽绑定 =====
    // 搜索框文字变化：实时搜索单词
    connect(ui->searchEdit, &QLineEdit::textChanged,
            this, &MainWindow::onSearchTextChanged);

    // 分页按钮：上一页 / 下一页
    connect(ui->prevBtn, &QPushButton::clicked,
            this, &MainWindow::onPrevClicked);
    connect(ui->nextBtn, &QPushButton::clicked,
            this, &MainWindow::onNextClicked);

    // 每页数量下拉框：切换每页显示条数
    connect(ui->pageSizeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onPageSizeChanged);

    // 打卡按钮：今日打卡
    connect(ui->checkInBtn, &QPushButton::clicked,
            this, &MainWindow::onCheckInClicked);

    // 表格点击：查看单词详情
    connect(ui->tableWidget, &QTableWidget::cellClicked,
            this, &MainWindow::onTableCellClicked);

    // 导入词汇按钮（旧入口，已隐藏）
    connect(ui->importWordsBtn, &QPushButton::clicked,
            this, &MainWindow::onImportWordsClicked);
    ui->importWordsBtn->hide();  // 隐藏旧按钮，统一在导入导出页面操作

    // 视图切换按钮：表格 ↔ 闪卡
    connect(ui->viewToggleBtn, &QPushButton::clicked,
            this, &MainWindow::onToggleView);

    // ===== 卡片视图初始化 =====
    // 为卡片容器设置流式布局（FlowLayout）
    // 卡片容器放在 QScrollArea 中，支持滚动查看所有卡片
    m_cardFlowLayout = new FlowLayout(ui->cardContainer, 16, 16, 16);
    ui->cardContainer->setLayout(m_cardFlowLayout);

    // ===== API Key 设置 =====
    // 从系统配置中读取用户上次保存的 DeepSeek API Key
    QSettings settings("EnglishVocabularyHelper", "xiaoxueqi791");
    ui->apiKeyEdit->setText(settings.value("deepseek/apiKey").toString());

    // 保存 API Key：用户输入完成后自动保存到系统配置
    connect(ui->apiKeyEdit, &QLineEdit::editingFinished, this, [this]() {
        QSettings settings("EnglishVocabularyHelper", "xiaoxueqi791");
        settings.setValue("deepseek/apiKey", ui->apiKeyEdit->text().trimmed());
        statusBar()->showMessage("DeepSeek API Key 已保存到本机配置。", 3000);
    });

    // 页码跳转：按回车或失去焦点时触发
    connect(ui->jumpSpin, &QSpinBox::editingFinished,
            this, &MainWindow::onJumpToPage);

    // ===== 管理员专属功能 =====
    // 如果当前用户是管理员，在签到栏添加"重置密码"按钮
    if (m_currentUser.role == "admin") {
        QPushButton *resetPwdBtn = new QPushButton("重置密码", this);
        resetPwdBtn->setStyleSheet(
            "QPushButton { background-color: #dc2626; color: #ffffff; border-radius: 8px; "
            "padding: 7px 14px; font-size: 13px; font-weight: 600; }"
            "QPushButton:hover { background-color: #b91c1c; }"
        );
        // 插入到 apiKeyEdit（index 3）之后、spacer（index 4）之前
        ui->checkinLayout->insertWidget(4, resetPwdBtn);
        connect(resetPwdBtn, &QPushButton::clicked,
                this, &MainWindow::onResetPasswordClicked);
    }

    // ===== 生词本页面初始化 =====
    // 创建生词本表格控件
    m_wordsTable = new QTableWidget();
    m_wordsTable->setColumnCount(5);
    m_wordsTable->setHorizontalHeaderLabels(
        QStringList() << "ID" << "英文单词" << "音标" << "中文释义" << "操作"
        );

    // 设置列宽度
    m_wordsTable->setColumnWidth(0, 60);   // ID
    m_wordsTable->setColumnWidth(1, 140);  // 英文单词
    m_wordsTable->setColumnWidth(2, 120);  // 音标
    m_wordsTable->setColumnWidth(3, 380);  // 中文释义
    m_wordsTable->setColumnWidth(4, 100);  // 操作（取消收藏按钮）

    // 表格样式设置
    m_wordsTable->horizontalHeader()->setStretchLastSection(false);
    m_wordsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_wordsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_wordsTable->setAlternatingRowColors(true);
    m_wordsTable->setShowGrid(false);
    m_wordsTable->verticalHeader()->setVisible(false);
    m_wordsTable->verticalHeader()->setDefaultSectionSize(38);
    m_wordsTable->horizontalHeader()->setFixedHeight(40);
    m_wordsTable->horizontalHeader()->setDefaultAlignment(Qt::AlignCenter);

    // 绑定生词本表格点击事件
    connect(m_wordsTable, &QTableWidget::cellClicked,
            this, &MainWindow::onWordsTableCellClicked);

    // 将生词本表格添加到页面布局中
    QVBoxLayout *wordsLayout = qobject_cast<QVBoxLayout*>(ui->pageWords->layout());
    if (!wordsLayout) {
        wordsLayout = new QVBoxLayout(ui->pageWords);
    }
    wordsLayout->setContentsMargins(18, 18, 18, 14);
    wordsLayout->setSpacing(12);

    // 添加标题和提示
    QLabel *wordsTitle = new QLabel("生词本");
    wordsTitle->setStyleSheet("font-size: 20px; font-weight: 700; color: #1f2937;");
    wordsLayout->addWidget(wordsTitle);

    QLabel *wordsTip = new QLabel("点击单词行查看详情，点击「取消收藏」移除生词。");
    wordsTip->setStyleSheet("font-size: 13px; color: #6b7280;");
    wordsLayout->addWidget(wordsTip);

    // 添加表格
    wordsLayout->addWidget(m_wordsTable);

    // ===== 初始状态设置 =====
    m_currentPage = 1;       // 初始页码：第 1 页
    m_pageSize = 10;         // 初始每页数量：10 条
    m_viewMode = ViewMode::Table;  // 初始视图模式：表格视图

    // 刷新数据显示
    refreshTable();          // 刷新单词表格
    refreshCheckinCount();   // 刷新累计打卡天数
    refreshStudyStats();     // 刷新学习统计
    updateDateCard();        // 更新日期卡片

    // 状态栏提示
    statusBar()->showMessage("点击表格中的单词行，可以查看单词详情。");
}

// ================================================================================
// 样式设置
// ================================================================================

// 设置窗口整体样式表
// 功能：统一设置所有控件的外观，包括颜色、字体、边框、圆角等
void MainWindow::applyMainStyle()
{
    // 设置窗口标题和尺寸
    setWindowTitle("英语词汇学习助手");
    setMinimumSize(980, 680);  // 最小尺寸
    resize(1080, 720);         // 默认尺寸

    // 应用全局样式表（QSS）
    setStyleSheet(R"(
        /* 主窗口背景 */
        QMainWindow {
            background-color: #f4f7fb;
        }

        /* 中央控件背景 */
        QWidget#centralwidget {
            background-color: #f4f7fb;
        }

        /* 卡片式控件样式（标题栏、打卡栏、分页栏、统计卡片等） */
        QWidget#titleBar, QWidget#checkinBar, QWidget#pageBar,
        QWidget#totalWordsCard, QWidget#pageInfoCard, QWidget#searchStatusCard,
        QWidget#studyTodayCard, QWidget#knownWordsCard {
            background-color: #ffffff;
            border: 1px solid #e3e8f0;
            border-radius: 12px;
        }

        /* 顶部标题区 */
        QWidget#headerWidget {
            background-color: #ffffff;
            border: 1px solid #e3e8f0;
            border-radius: 14px;
        }

        /* 日期卡片 */
        QWidget#dateCard {
            background-color: #f8fafc;
            border: 1.5px solid #e2e8f0;
            border-radius: 12px;
        }

        /* 日期卡片 - 日期数字 */
        QLabel#dateDayLabel {
            color: #1e3a8a;
            font-size: 32px;
            font-weight: 800;
        }

        /* 日期卡片 - 星期 */
        QLabel#dateWeekdayLabel {
            color: #475569;
            font-size: 12px;
            font-weight: 600;
        }

        /* 日期卡片 - 完整日期 */
        QLabel#dateFullLabel {
            color: #94a3b8;
            font-size: 10px;
        }

        /* 统计卡片左侧边框颜色 */
        QWidget#totalWordsCard { border-left: 4px solid #2563eb; }  /* 蓝色 - 单词总数 */
        QWidget#pageInfoCard   { border-left: 4px solid #7c3aed; }  /* 紫色 - 当前页码 */
        QWidget#searchStatusCard { border-left: 4px solid #059669; } /* 绿色 - 搜索状态 */
        QWidget#studyTodayCard { border-left: 4px solid #f59e0b; }  /* 橙色 - 今日已学 */
        QWidget#knownWordsCard { border-left: 4px solid #8b5cf6; }  /* 紫色 - 已掌握 */

        /* 主标题 */
        QLabel#titleLabel {
            color: #1f2937;
            font-size: 24px;
            font-weight: 700;
        }

        /* 副标题 */
        QLabel#subTitleLabel {
            color: #6b7280;
            font-size: 13px;
        }

        /* 通用标签 */
        QLabel {
            color: #374151;
            font-size: 13px;
        }

        /* 打卡计数标签 */
        QLabel#checkinCountLabel {
            color: #2563eb;
            font-size: 14px;
            font-weight: 600;
        }

        /* 统计卡片标题 */
        QLabel#statTotalWordsTitle, QLabel#statPageTitle, QLabel#statSearchTitle {
            color: #6b7280;
            font-size: 12px;
            font-weight: 600;
        }

        /* 统计卡片数值 */
        QLabel#statTotalWordsValue, QLabel#statPageValue, QLabel#statSearchValue {
            color: #111827;
            font-size: 18px;
            font-weight: 700;
        }

        /* 输入控件样式（搜索框、页码输入框、下拉框） */
        QLineEdit, QSpinBox, QComboBox {
            background-color: #ffffff;
            border: 1px solid #d1d5db;
            border-radius: 8px;
            padding: 6px 10px;
            color: #111827;
            font-size: 13px;
        }

        /* 输入控件聚焦样式 */
        QLineEdit:focus, QSpinBox:focus, QComboBox:focus {
            border: 1px solid #3b82f6;
        }

        /* 通用按钮样式 */
        QPushButton {
            background-color: #2563eb;
            color: #ffffff;
            border: none;
            border-radius: 8px;
            padding: 7px 14px;
            font-size: 13px;
            font-weight: 600;
        }

        /* 按钮悬停样式 */
        QPushButton:hover {
            background-color: #1d4ed8;
        }

        /* 按钮按下样式 */
        QPushButton:pressed {
            background-color: #1e40af;
        }

        /* 按钮禁用样式 */
        QPushButton:disabled {
            background-color: #cbd5e1;
            color: #64748b;
        }

        /* 导入词汇按钮（绿色） */
        QPushButton#importWordsBtn {
            background-color: #059669;
        }
        QPushButton#importWordsBtn:hover {
            background-color: #047857;
        }

        /* 分页按钮（蓝色边框） */
        QPushButton#prevBtn, QPushButton#nextBtn {
            background-color: #eef4ff;
            color: #1d4ed8;
            border: 1px solid #bfdbfe;
        }
        QPushButton#prevBtn:hover, QPushButton#nextBtn:hover {
            background-color: #dbeafe;
        }
        QPushButton#prevBtn:disabled, QPushButton#nextBtn:disabled {
            background-color: #f1f5f9;
            color: #94a3b8;
            border: 1px solid #e2e8f0;
        }

        /* 闪卡滚动区域 */
        QScrollArea#cardScrollArea {
            background-color: transparent;
            border: none;
        }

        /* 卡片容器 */
        QWidget#cardContainer {
            background-color: transparent;
        }

        /* 表格控件 */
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

        /* 表格表头 */
        QHeaderView::section {
            background-color: #eef4ff;
            color: #1f2937;
            border: none;
            border-bottom: 1px solid #dbe4f0;
            padding: 8px;
            font-weight: 700;
        }

        /* 状态栏 */
        QStatusBar {
            background-color: #f4f7fb;
            color: #6b7280;
        }

        /* 左侧导航栏 */
        QWidget#navWidget {
            background-color: #ffffff;
            border-right: 1px solid #e3e8f0;
        }

        /* 导航栏 Logo */
        QLabel#navLogoLabel {
            color: #1f2937;
            font-size: 34px;
            font-weight: 800;
        }

        /* 导航栏标题 */
        QLabel#navTitleLabel {
            color: #1f2937;
            font-size: 15px;
            font-weight: 700;
            padding-bottom: 8px;
        }

        /* 导航按钮（未选中状态） */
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

        /* 导航按钮悬停状态 */
        QPushButton#navHomeBtn:hover, QPushButton#navReviewBtn:hover,
        QPushButton#navWordsBtn:hover, QPushButton#navImportBtn:hover,
        QPushButton#navStatsBtn:hover {
            background-color: #eef4ff;
            color: #1d4ed8;
        }

        /* 导航按钮选中状态（蓝色背景） */
        QPushButton#navHomeBtn:checked, QPushButton#navReviewBtn:checked,
        QPushButton#navWordsBtn:checked, QPushButton#navImportBtn:checked,
        QPushButton#navStatsBtn:checked {
            background-color: #2563eb;
            color: #ffffff;
        }

        /* 页面切换容器 */
        QStackedWidget#stackedWidget {
            background-color: #f4f7fb;
            border: none;
        }
    )");
}

// ================================================================================
// 数据显示与刷新
// ================================================================================

// 把单词列表显示到表格中
// 参数：words — 当前页的单词列表
void MainWindow::populateTable(const QVector<Word> &words)
{
    // 设置表格行数为单词数量
    ui->tableWidget->setRowCount(words.size());

    // 遍历单词列表，逐行填充表格
    for (int i = 0; i < words.size(); ++i) {
        const Word& w = words[i];

        // 填充各列数据
        ui->tableWidget->setItem(i, 0, new QTableWidgetItem(QString::number(w.id)));    // ID
        ui->tableWidget->setItem(i, 1, new QTableWidgetItem(w.word));                    // 英文单词
        ui->tableWidget->setItem(i, 2, new QTableWidgetItem(w.meaning));                 // 中文释义
        ui->tableWidget->setItem(i, 3, new QTableWidgetItem(w.tag));                     // 单词等级

        // 设置单元格对齐方式
        ui->tableWidget->item(i, 0)->setTextAlignment(Qt::AlignCenter);
        ui->tableWidget->item(i, 1)->setTextAlignment(Qt::AlignCenter);
        ui->tableWidget->item(i, 2)->setTextAlignment(Qt::AlignVCenter | Qt::AlignLeft);
        ui->tableWidget->item(i, 3)->setTextAlignment(Qt::AlignCenter);
    }
}

// 刷新表格数据
// 功能：根据搜索关键词、当前页码、每页数量重新查询数据库并更新界面
void MainWindow::refreshTable()
{
    WordManager wm;       // 单词管理器
    int total = 0;        // 总记录数
    QVector<Word> page;   // 当前页的单词列表
    int offset = (m_currentPage - 1) * m_pageSize;  // SQL 查询偏移量

    // 根据是否有搜索关键词，选择不同的查询方式
    if (m_searchKeyword.isEmpty()) {
        // 无搜索关键词：查询全部单词
        total = wm.getWordCount();
        page  = wm.getWordsPaged(offset, m_pageSize);
    } else {
        // 有搜索关键词：按关键词搜索
        total = wm.getSearchCount(m_searchKeyword);
        page  = wm.searchWordsPaged(m_searchKeyword, offset, m_pageSize);
    }

    // 计算总页数（向上取整）
    int totalPages = qMax(1, (total + m_pageSize - 1) / m_pageSize);

    // 边界检查：当前页码不能超过总页数，也不能小于 1
    if (m_currentPage > totalPages) m_currentPage = totalPages;
    if (m_currentPage < 1)          m_currentPage = 1;

    // 根据当前视图模式刷新对应的界面
    if (m_viewMode == ViewMode::Table) {
        populateTable(page);  // 表格视图：填充表格
    } else {
        populateCards(page);  // 闪卡视图：填充卡片
    }

    // 更新分页信息显示
    ui->totalPageValue->setText(QString::number(totalPages));        // 总页数
    ui->currentPagelValue->setText(QString::number(m_currentPage));  // 当前页码
    ui->totalWordValue->setText(QString::number(total));              // 总单词数

    // 更新统计卡片显示
    ui->statTotalWordsValue->setText(QString("%1 个单词").arg(total));
    ui->statPageValue->setText(QString("第 %1 / %2 页").arg(m_currentPage).arg(totalPages));
    ui->statSearchValue->setText(m_searchKeyword.isEmpty()
                                     ? "显示全部单词"
                                     : QString("搜索：%1").arg(m_searchKeyword));

    // 更新页码跳转控件（阻止信号触发以避免循环刷新）
    ui->jumpSpin->blockSignals(true);
    ui->jumpSpin->setMaximum(totalPages);
    ui->jumpSpin->setValue(m_currentPage);
    ui->jumpSpin->blockSignals(false);

    // 更新上一页/下一页按钮状态
    ui->prevBtn->setEnabled(m_currentPage > 1);             // 第一页时禁用上一页
    ui->nextBtn->setEnabled(m_currentPage < totalPages);    // 最后一页时禁用下一页
}

// 刷新累计打卡天数
// 行为：从数据库获取当前用户的累计打卡天数，更新界面显示
void MainWindow::refreshCheckinCount()
{
    WordManager wm;
    int count = wm.getCheckinCount(m_currentUser.id);
    ui->checkinCountLabel->setText(QString("累计打卡：%1 天").arg(count));
}

// 刷新学习统计卡片
// 行为：获取当前用户今日学习单词数和已掌握单词数，更新界面显示
void MainWindow::refreshStudyStats()
{
    int userId = m_currentUser.id;
    WordManager wm;
    UserManager um;

    // 获取今日学习数量和已掌握数量
    int todayCount = wm.getTodayStudyCount(userId);
    int knownCount = um.getKnownCount(userId);

    // 更新界面显示
    ui->statStudyTodayValue->setText(QString("%1 个单词").arg(todayCount));
    ui->statKnownValue->setText(QString("%1 个单词").arg(knownCount));
}

// 更新日期卡片
// 行为：获取当前日期，显示日期数字、星期和完整日期
void MainWindow::updateDateCard()
{
    QDate today = QDate::currentDate();

    // 星期数组（1=周一，7=周日）
    static const QString weekdays[] = {"星期一", "星期二", "星期三", "星期四", "星期五", "星期六", "星期日"};
    int dow = today.dayOfWeek();

    // 更新日期显示
    ui->dateDayLabel->setText(QString::number(today.day()));          // 日期数字（如 15）
    ui->dateWeekdayLabel->setText(weekdays[dow - 1]);                 // 星期（如 星期三）
    ui->dateFullLabel->setText(today.toString("yyyy年M月d日"));       // 完整日期（如 2024年3月15日）
}

// ================================================================================
// 搜索与分页
// ================================================================================

// 搜索框文字变化时触发
// 参数：text — 当前搜索关键词
// 行为：保存关键词，重置到第一页，刷新表格
void MainWindow::onSearchTextChanged(const QString &text)
{
    m_searchKeyword = text.trimmed();  // 去除首尾空格
    m_currentPage = 1;                 // 搜索时重置到第一页
    refreshTable();                    // 刷新表格显示
}

// 点击上一页按钮
// 行为：如果当前页大于 1，页码减一，刷新表格
void MainWindow::onPrevClicked()
{
    if (m_currentPage > 1) {
        --m_currentPage;
        refreshTable();
    }
}

// 点击下一页按钮
// 行为：页码加一，刷新表格（边界检查在 refreshTable 中处理）
void MainWindow::onNextClicked()
{
    ++m_currentPage;
    refreshTable();
}

// 每页显示数量变化
// 参数：index — 下拉框选中的索引（0=10, 1=20, 2=50）
// 行为：更新每页数量，重置到第一页，刷新表格
void MainWindow::onPageSizeChanged(int index)
{
    static const int sizes[] = {10, 20, 50};  // 每页数量选项
    if (index >= 0 && index < 3) m_pageSize = sizes[index];

    m_currentPage = 1;  // 切换每页数量时重置到第一页
    refreshTable();
}

// 页码跳转
// 行为：跳转到用户输入的指定页码，刷新表格
void MainWindow::onJumpToPage()
{
    int target = ui->jumpSpin->value();  // 获取目标页码

    // 验证目标页码有效性
    if (target != m_currentPage && target >= 1) {
        m_currentPage = target;
        refreshTable();
    }
}

// ================================================================================
// 打卡功能
// ================================================================================

// 点击今日打卡按钮
// 行为：调用 WordManager 进行打卡，根据返回值提示打卡成功或已打卡
void MainWindow::onCheckInClicked()
{
    WordManager wm;
    bool ok = wm.checkInToday(m_currentUser.id);

    if (ok) {
        QMessageBox::information(this, "提示", "打卡成功！");
    } else {
        QMessageBox::information(this, "提示", "今天已经打过卡了！");
    }

    // 刷新打卡计数显示
    refreshCheckinCount();
}

// ================================================================================
// 单词详情
// ================================================================================

// 点击表格单元格
// 参数：
//   row    — 点击的行索引
//   column — 点击的列索引（未使用）
// 行为：获取该行对应的单词 ID，弹出单词详情窗口
void MainWindow::onTableCellClicked(int row, int column)
{
    Q_UNUSED(column);  // 忽略列索引（点击整行都有效）

    // 获取 ID 列的单元格
    QTableWidgetItem *idItem = ui->tableWidget->item(row, 0);
    if (idItem == nullptr) {
        return;
    }

    // 获取单词 ID 并弹出详情窗口
    int id = idItem->text().toInt();
    WordDetailDialog dlg(id, m_currentUser.id, ui->apiKeyEdit->text(), this);
    dlg.exec();

    // 刷新学习统计（可能在详情窗口中修改了单词状态）
    refreshStudyStats();
}

// 显示单词详情窗口
// 参数：wordId — 单词 ID
// 行为：创建 WordDetailDialog 并显示，关闭后刷新学习统计
void MainWindow::showWordDetail(int wordId)
{
    WordDetailDialog dlg(wordId, m_currentUser.id, ui->apiKeyEdit->text(), this);
    dlg.exec();
    refreshStudyStats();
}

// ================================================================================
// 导入导出功能
// ================================================================================

// 导入词汇文件（旧入口）
// 行为：选择 JSON/TXT 文件，替换当前词库
void MainWindow::onImportWordsClicked()
{
    // 打开文件选择对话框
    QString filePath = QFileDialog::getOpenFileName(
        this,
        "选择词汇文件（JSON 或 TXT）",
        QString(),
        "词汇文件 (*.json *.txt);;JSON文件 (*.json);;TXT文件 (*.txt);;所有文件 (*.*)"
        );

    if (filePath.isEmpty()) {
        return;  // 用户取消选择
    }

    // 确认导入（会清空当前词库）
    int ret = QMessageBox::question(
        this,
        "确认导入",
        "导入后会清空当前词库，并使用所选文件中的单词重新生成词库。\n确定继续吗？",
        QMessageBox::Yes | QMessageBox::No
        );

    if (ret != QMessageBox::Yes) {
        return;  // 用户取消
    }

    // 根据文件扩展名选择导入方式
    int count = -1;
    WordManager wm;
    if (filePath.endsWith(".txt", Qt::CaseInsensitive)) {
        count = wm.replaceWordsFromTxt(filePath);  // TXT 文件导入
    } else {
        count = wm.replaceWordsFromJson(filePath); // JSON 文件导入
    }

    // 检查导入结果
    if (count < 0) {
        QMessageBox::warning(this, "导入失败", "文件格式不正确，或导入过程中出现错误。");
        return;
    }

    // 重置搜索状态，刷新表格
    m_searchKeyword.clear();
    m_currentPage = 1;
    ui->searchEdit->clear();
    refreshTable();

    // 提示导入成功
    QMessageBox::information(this, "导入成功", QString("已成功导入 %1 个单词。").arg(count));
    statusBar()->showMessage(QString("词库导入成功，共 %1 个单词。").arg(count));
}

// 导入导出页面 — 导入按钮
// 行为：同 onImportWordsClicked，统一的导入入口
void MainWindow::onImportBtnClicked()
{
    // 打开文件选择对话框
    QString filePath = QFileDialog::getOpenFileName(
        this,
        "选择词汇文件（JSON 或 TXT）",
        QString(),
        "词汇文件 (*.json *.txt);;JSON文件 (*.json);;TXT文件 (*.txt);;所有文件 (*.*)"
        );

    if (filePath.isEmpty()) {
        return;  // 用户取消选择
    }

    // 确认导入（会清空当前词库）
    int ret = QMessageBox::question(
        this,
        "确认导入",
        "导入后会清空当前词库，并使用所选文件中的单词重新生成词库。\n确定继续吗？",
        QMessageBox::Yes | QMessageBox::No
        );

    if (ret != QMessageBox::Yes) {
        return;  // 用户取消
    }

    // 根据文件扩展名选择导入方式
    int count = -1;
    WordManager wm;
    if (filePath.endsWith(".txt", Qt::CaseInsensitive)) {
        count = wm.replaceWordsFromTxt(filePath);  // TXT 文件导入
    } else {
        count = wm.replaceWordsFromJson(filePath); // JSON 文件导入
    }

    // 检查导入结果
    if (count < 0) {
        QMessageBox::warning(this, "导入失败", "文件格式不正确，或导入过程中出现错误。");
        return;
    }

    // 重置搜索状态，刷新表格
    m_searchKeyword.clear();
    m_currentPage = 1;
    ui->searchEdit->clear();
    refreshTable();

    // 提示导入成功
    QMessageBox::information(this, "导入成功", QString("已成功导入 %1 个单词。").arg(count));
    statusBar()->showMessage(QString("词库导入成功，共 %1 个单词。").arg(count));
}

// 导入导出页面 — 导出按钮
// 行为：根据用户选择（全部单词/收藏单词）生成 PDF 文件
void MainWindow::onExportBtnClicked()
{
    // 选择保存路径
    QString filePath = QFileDialog::getSaveFileName(
        this,
        "导出 PDF",
        QString(),
        "PDF文件 (*.pdf);;所有文件 (*.*)"
        );

    if (filePath.isEmpty()) {
        return;  // 用户取消选择
    }

    // 确保文件名以 .pdf 结尾
    if (!filePath.endsWith(".pdf", Qt::CaseInsensitive)) {
        filePath += ".pdf";
    }

    // 根据用户选择获取要导出的单词列表
    QVector<Word> words;
    WordManager wm;
    UserManager um;

    if (ui->exportAllBtn->isChecked()) {
        words = wm.getAllWords();  // 导出全部单词
    } else {
        words = um.getFavoriteWords(m_currentUser.id);  // 导出收藏单词
    }

    // 检查是否有可导出的单词
    if (words.isEmpty()) {
        QMessageBox::warning(this, "导出失败", "没有可导出的单词。");
        return;
    }

    // ===== PDF 生成 =====
    // 创建打印机对象，设置为 PDF 格式
    QPrinter printer(QPrinter::HighResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(filePath);
    printer.setPageSize(QPageSize(QPageSize::A4));       // A4 纸张
    printer.setPageMargins(QMarginsF(20, 20, 20, 20));   // 页边距

    // 创建文本文档，使用 HTML 格式
    QTextDocument doc;
    QString html = QString("<html><head><meta charset='UTF-8'>"
                           "<style>table { border-collapse: collapse; width: 100%; }"
                           "th, td { border: 1px solid #ddd; padding: 8px; text-align: left; }"
                           "th { background-color: #f8fafc; font-weight: bold; }"
                           "tr:nth-child(even) { background-color: #f8fafc; }"
                           "h1 { text-align: center; color: #1f2937; }"
                           ".subtitle { text-align: center; color: #6b7280; font-size: 14px; }"
                           "</style></head><body>");

    // 添加标题和副标题
    html += QString("<h1>英语词汇学习助手</h1>"
                    "<p class='subtitle'>导出时间：%1 | 共 %2 个单词</p>"
                    "<br>").arg(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss")).arg(words.size());

    // 添加表格表头
    html += "<table><tr><th>单词</th><th>音标</th><th>释义</th></tr>";

    // 添加单词数据
    for (const Word &w : words) {
        html += QString("<tr><td>%1</td><td>%2</td><td>%3</td></tr>")
                .arg(w.word)
                .arg(w.phonetic.isEmpty() ? "-" : w.phonetic)
                .arg(w.meaning);
    }

    // 关闭 HTML 标签
    html += "</table></body></html>";

    // 设置文档内容并打印
    doc.setHtml(html);
    doc.print(&printer);

    // 提示导出成功
    QMessageBox::information(this, "导出成功", QString("PDF 文件已导出到：\n%1").arg(filePath));
}

// ================================================================================
// 视图切换（表格/卡片）
// ================================================================================

// 切换表格视图和闪卡视图
void MainWindow::onToggleView()
{
    if (m_viewMode == ViewMode::Table) {
        // 切换到闪卡视图
        m_viewMode = ViewMode::Card;
        ui->tableWidget->setVisible(false);      // 隐藏表格
        ui->cardScrollArea->setVisible(true);    // 显示卡片滚动区域
        ui->viewToggleBtn->setText("切换表格视图");  // 更新按钮文字
        refreshTable();  // 刷新卡片数据
        statusBar()->showMessage("已切换到闪卡视图。单击卡片翻转查看释义，双击查看详情。");
    } else {
        // 切换回表格视图
        m_viewMode = ViewMode::Table;
        ui->cardScrollArea->setVisible(false);   // 隐藏卡片滚动区域
        ui->tableWidget->setVisible(true);       // 显示表格
        ui->viewToggleBtn->setText("切换卡片视图");  // 更新按钮文字
        refreshTable();  // 刷新表格数据
        statusBar()->showMessage("已切换到表格视图。点击行查看详情。");
    }
}

// 双击闪卡时触发
// 参数：wordId — 双击的单词 ID
// 行为：弹出单词详情窗口
void MainWindow::onCardDoubleClicked(int wordId)
{
    WordDetailDialog dlg(wordId, m_currentUser.id, ui->apiKeyEdit->text(), this);
    dlg.exec();
    refreshStudyStats();
}

// 用单词列表填充流式卡片布局
// 参数：words — 当前页的单词列表
void MainWindow::populateCards(const QVector<Word> &words)
{
    // 清空旧的卡片
    m_cardFlowLayout->clear();

    // 遍历单词列表，创建 FlashCard 组件
    for (const Word &word : words) {
        FlashCard *card = new FlashCard(word, ui->cardContainer);

        // 绑定双击事件：双击卡片时显示详情
        connect(card, &FlashCard::doubleClicked,
                this, &MainWindow::onCardDoubleClicked);

        // 添加到流式布局
        m_cardFlowLayout->addWidget(card);
    }
}

// ================================================================================
// 导航与页面切换
// ================================================================================

// 点击左侧导航栏按钮时切换页面
// 参数：index — 按钮索引（对应 stackedWidget 的页面索引）
void MainWindow::onNavButtonClicked(int index)
{
    ui->stackedWidget->setCurrentIndex(index);

    // 如果切换到生词本页面（索引 2），刷新数据
    if (index == 2) {
        refreshWordsPage();
    }
}

// ================================================================================
// 生词本功能
// ================================================================================

// 刷新生词本页面数据
void MainWindow::refreshWordsPage()
{
    if (!m_wordsTable) return;  // 表格未初始化，直接返回

    // 清空表格
    m_wordsTable->setRowCount(0);

    // 获取当前用户收藏的单词列表
    UserManager um;
    QVector<Word> favorites = um.getFavoriteWords(m_currentUser.id);

    // 遍历收藏列表，填充表格
    for (int i = 0; i < favorites.size(); ++i) {
        const Word &w = favorites[i];

        // 插入新行
        m_wordsTable->insertRow(i);

        // 填充各列数据
        m_wordsTable->setItem(i, 0, new QTableWidgetItem(QString::number(w.id)));
        m_wordsTable->setItem(i, 1, new QTableWidgetItem(w.word));
        m_wordsTable->setItem(i, 2, new QTableWidgetItem(w.phonetic.isEmpty() ? "-" : w.phonetic));
        m_wordsTable->setItem(i, 3, new QTableWidgetItem(w.meaning));

        // 创建"取消收藏"按钮
        QPushButton *removeBtn = new QPushButton("取消收藏");
        removeBtn->setStyleSheet(
            "QPushButton { background-color: #fee2e2; color: #dc2626; border-radius: 6px; "
            "padding: 4px 10px; font-size: 12px; font-weight: 600; }"
            "QPushButton:hover { background-color: #fecaca; }"
        );

        // 绑定取消收藏事件（使用 lambda 捕获当前单词）
        connect(removeBtn, &QPushButton::clicked, this, [this, w]() {
            UserManager um2;
            um2.removeFavorite(m_currentUser.id, w.id);  // 移除收藏
            refreshWordsPage();  // 刷新页面
        });

        // 将按钮添加到操作列
        m_wordsTable->setCellWidget(i, 4, removeBtn);

        // 设置单元格对齐方式
        m_wordsTable->item(i, 0)->setTextAlignment(Qt::AlignCenter);
        m_wordsTable->item(i, 1)->setTextAlignment(Qt::AlignCenter);
        m_wordsTable->item(i, 2)->setTextAlignment(Qt::AlignCenter);
        m_wordsTable->item(i, 3)->setTextAlignment(Qt::AlignVCenter | Qt::AlignLeft);
    }

    // 更新状态栏提示
    statusBar()->showMessage(QString("生词本共 %1 个单词").arg(favorites.size()));
}

// 生词本表格点击事件
// 参数：
//   row    — 点击的行索引
//   column — 点击的列索引
// 行为：如果点击的是操作列（索引 4）则忽略，否则显示单词详情
void MainWindow::onWordsTableCellClicked(int row, int column)
{
    if (column == 4) return;  // 点击操作列，不处理

    // 获取 ID 单元格
    QTableWidgetItem *idItem = m_wordsTable->item(row, 0);
    if (!idItem) return;

    // 获取单词 ID 并显示详情
    int id = idItem->text().toInt();
    WordDetailDialog dlg(id, m_currentUser.id, ui->apiKeyEdit->text(), this);
    dlg.exec();

    // 刷新生词本页面（可能在详情中取消了收藏）
    refreshWordsPage();
}

// ================================================================================
// 用户操作（退出登录、管理员功能）
// ================================================================================

// 退出登录
// 行为：弹出确认对话框，确认后关闭主窗口返回登录界面
void MainWindow::onLogoutClicked()
{
    QMessageBox::StandardButton reply;
    reply = QMessageBox::question(this, "退出登录", "确定要退出当前账号吗？",
                                  QMessageBox::Yes | QMessageBox::No);

    if (reply == QMessageBox::Yes) {
        this->close();  // 关闭主窗口，返回登录界面
    }
}

// 管理员重置用户密码
// 行为：弹出对话框，输入用户名和新密码，调用 UserManager 重置密码
void MainWindow::onResetPasswordClicked()
{
    // 创建重置密码对话框
    QDialog dlg(this);
    dlg.setWindowTitle("重置用户密码");
    dlg.setFixedSize(420, 260);

    // 创建布局
    QVBoxLayout *layout = new QVBoxLayout(&dlg);
    layout->setSpacing(12);

    // 添加提示信息
    QLabel *infoLabel = new QLabel("请输入要重置密码的<strong>用户名</strong>和<strong>新密码</strong>：");
    infoLabel->setWordWrap(true);
    layout->addWidget(infoLabel);

    // 添加用户名输入框
    QHBoxLayout *userLayout = new QHBoxLayout();
    QLabel *userLabel = new QLabel("用户名：");
    userLabel->setFixedWidth(60);
    userLayout->addWidget(userLabel);
    QLineEdit *userEdit = new QLineEdit();
    userEdit->setPlaceholderText("输入要重置的用户名");
    userLayout->addWidget(userEdit);
    layout->addLayout(userLayout);

    // 添加新密码输入框
    QHBoxLayout *pwdLayout = new QHBoxLayout();
    QLabel *pwdLabel = new QLabel("新密码：");
    pwdLabel->setFixedWidth(60);
    pwdLayout->addWidget(pwdLabel);
    QLineEdit *pwdEdit = new QLineEdit();
    pwdEdit->setPlaceholderText("输入新密码（至少4位）");
    pwdEdit->setEchoMode(QLineEdit::Password);  // 密码隐藏
    pwdLayout->addWidget(pwdEdit);
    layout->addLayout(pwdLayout);

    // 添加间距
    layout->addStretch();

    // 添加按钮（取消 / 确认重置）
    QHBoxLayout *btnLayout = new QHBoxLayout();
    btnLayout->addStretch();
    QPushButton *cancelBtn = new QPushButton("取消");
    QPushButton *confirmBtn = new QPushButton("确认重置");

    // 设置确认按钮样式（红色）
    confirmBtn->setStyleSheet(
        "QPushButton { background-color: #dc2626; color: #ffffff; border-radius: 6px; "
        "padding: 6px 16px; font-weight: 600; }"
        "QPushButton:hover { background-color: #b91c1c; }"
    );

    btnLayout->addWidget(cancelBtn);
    btnLayout->addWidget(confirmBtn);
    layout->addLayout(btnLayout);

    // 绑定取消按钮
    connect(cancelBtn, &QPushButton::clicked, &dlg, &QDialog::reject);

    // 绑定确认按钮（使用 lambda 处理业务逻辑）
    connect(confirmBtn, &QPushButton::clicked, &dlg, [&]() {
        QString username = userEdit->text().trimmed();
        QString newPwd = pwdEdit->text();

        // 验证输入
        if (username.isEmpty() || newPwd.isEmpty()) {
            QMessageBox::warning(&dlg, "提示", "用户名和新密码不能为空。");
            return;
        }

        if (newPwd.length() < 4) {
            QMessageBox::warning(&dlg, "提示", "密码长度不能少于4位。");
            return;
        }

        // 二次确认（防止误操作）
        QMessageBox::StandardButton reply = QMessageBox::question(
            &dlg, "确认操作",
            QString("确定要重置用户 <b>%1</b> 的密码吗？\n\n"
                    "重置后该用户需使用新密码登录。\n"
                    "用户的学习数据和签到记录将保持不变。")
                .arg(username),
            QMessageBox::Yes | QMessageBox::No
        );

        if (reply != QMessageBox::Yes) return;

        // 调用 UserManager 重置密码
        UserManager um;
        if (um.resetPassword(username, newPwd)) {
            QMessageBox::information(&dlg, "成功",
                QString("用户 <b>%1</b> 的密码已重置成功。").arg(username));
            dlg.accept();  // 关闭对话框
        } else {
            QMessageBox::warning(&dlg, "失败",
                QString("用户 <b>%1</b> 不存在，密码重置失败。").arg(username));
        }
    });

    // 显示对话框
    dlg.exec();
}

// ================================================================================
// 析构函数
// ================================================================================

// 析构函数
// 行为：释放 Qt Designer 生成的 UI 对象
MainWindow::~MainWindow()
{
    delete ui;
}