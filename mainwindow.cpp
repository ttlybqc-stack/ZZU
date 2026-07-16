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
// MainWindow — 主窗口
// 只负责：侧边栏导航、页面切换、全局样式、退出登录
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

void MainWindow::init()
{
    ui->setupUi(this);
    applyMainStyle();

    // 确保数据库连接
    auto& db = DataBaseManager::getInstance();
    db.connect();

    // ===== 左侧导航栏初始化 =====
    m_navGroup = new QButtonGroup(this);
    m_navGroup->setExclusive(true);
    m_navGroup->addButton(ui->navHomeBtn, 0);
    m_navGroup->addButton(ui->navReviewBtn, 1);
    m_navGroup->addButton(ui->navWordsBtn, 2);
    m_navGroup->addButton(ui->navImportBtn, 3);
    m_navGroup->addButton(ui->navStatsBtn, 4);
    m_navGroup->addButton(ui->navDev1Btn, 5);
    m_navGroup->addButton(ui->navDev2Btn, 6);
    m_navGroup->addButton(ui->navDev3Btn, 7);
    m_navGroup->addButton(ui->navDev4Btn, 8);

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
    // 首页概览（传入用户角色，内部自动处理管理员按钮）
    m_pageHome = new PageHome(m_currentUser.id, m_currentUser.role, QString(), this);
    ui->pageHome->setLayout(new QVBoxLayout);
    ui->pageHome->layout()->setContentsMargins(0, 0, 0, 0);
    ui->pageHome->layout()->addWidget(m_pageHome);

    // 导入导出页面
    m_pageImport = new PageImport(m_currentUser.id, this);
    ui->pageImport->setLayout(new QVBoxLayout);
    ui->pageImport->layout()->setContentsMargins(0, 0, 0, 0);
    ui->pageImport->layout()->addWidget(m_pageImport);
    connect(m_pageImport, &PageImport::importCompleted,
            this, &MainWindow::onImportCompleted);

    // 生词本页面
    m_pageWords = new PageWords(m_currentUser.id, m_pageHome->getApiKey(), this);
    ui->pageWords->setLayout(new QVBoxLayout);
    ui->pageWords->layout()->setContentsMargins(0, 0, 0, 0);
    ui->pageWords->layout()->addWidget(m_pageWords);

    // 复习巩固页面
    m_pageReview = new PageReview(this);
    m_pageReview->setUserId(m_currentUser.id);
    ui->pageReview->setLayout(new QVBoxLayout);
    ui->pageReview->layout()->setContentsMargins(0, 0, 0, 0);
    ui->pageReview->layout()->addWidget(m_pageReview);

    // 学习统计页面
    m_pageStats = new PageStats(m_currentUser.id, this);
    ui->pageStats->setLayout(new QVBoxLayout);
    ui->pageStats->layout()->setContentsMargins(0, 0, 0, 0);
    ui->pageStats->layout()->addWidget(m_pageStats);

    // 单词测试页面
    m_pageQuiz = new PageQuiz(m_currentUser.id, this);
    ui->pageDev1->setLayout(new QVBoxLayout);
    ui->pageDev1->layout()->setContentsMargins(0, 0, 0, 0);
    ui->pageDev1->layout()->addWidget(m_pageQuiz);

    // 待开发功能2：单词筛选页面
    m_pageTagFilter = new PageTagFilter(m_currentUser.id, m_pageHome->getApiKey(), this);
    ui->pageDev2->setLayout(new QVBoxLayout);
    ui->pageDev2->layout()->setContentsMargins(0, 0, 0, 0);
    ui->pageDev2->layout()->addWidget(m_pageTagFilter);

    // 待开发功能3：艾宾浩斯遗忘曲线 + AI 语法测试题
    m_pageEbbinghaus = new PageEbbinghaus(m_currentUser.id, m_pageHome->getApiKey(), this);
    ui->pageDev3->setLayout(new QVBoxLayout);
    ui->pageDev3->layout()->setContentsMargins(0, 0, 0, 0);
    ui->pageDev3->layout()->addWidget(m_pageEbbinghaus);
    ui->navDev3Btn->setText("🧠 艾宾浩斯巩固");

    // 待开发功能4：长难句精读页面
    m_pageSentences = new PageSentences(ui->pageDev4);
    QVBoxLayout *layout4 = new QVBoxLayout(ui->pageDev4);
    layout4->setContentsMargins(0, 0, 0, 0);
    layout4->addWidget(m_pageSentences);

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

        QLabel#dateDayLabel { color: #1e3a8a; font-size: 32px; font-weight: 800; }
        QLabel#dateWeekdayLabel { color: #475569; font-size: 12px; font-weight: 600; }
        QLabel#dateFullLabel { color: #94a3b8; font-size: 10px; }

        QWidget#totalWordsCard { border-left: 4px solid #2563eb; }
        QWidget#pageInfoCard { border-left: 4px solid #7c3aed; }
        QWidget#searchStatusCard { border-left: 4px solid #059669; }
        QWidget#studyTodayCard { border-left: 4px solid #f59e0b; }
        QWidget#knownWordsCard { border-left: 4px solid #8b5cf6; }

        QLabel#titleLabel { color: #1f2937; font-size: 24px; font-weight: 700; }
        QLabel#subTitleLabel { color: #6b7280; font-size: 13px; }
        QLabel { color: #374151; font-size: 13px; }
        QLabel#checkinCountLabel { color: #2563eb; font-size: 14px; font-weight: 600; }

        QLabel#statTotalWordsTitle, QLabel#statPageTitle, QLabel#statSearchTitle,
        QLabel#statStudyTodayTitle, QLabel#statKnownTitle {
            color: #6b7280; font-size: 12px; font-weight: 600;
        }
        QLabel#statTotalWordsValue, QLabel#statPageValue, QLabel#statSearchValue,
        QLabel#statStudyTodayValue, QLabel#statKnownValue {
            color: #111827; font-size: 18px; font-weight: 700;
        }

        QLineEdit, QSpinBox, QComboBox {
            background-color: #ffffff;
            border: 1px solid #d1d5db;
            border-radius: 8px;
            padding: 6px 10px;
            color: #111827;
            font-size: 13px;
        }
        QLineEdit:focus, QSpinBox:focus, QComboBox:focus { border: 1px solid #3b82f6; }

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

        QPushButton#importWordsBtn { background-color: #059669; }
        QPushButton#importWordsBtn:hover { background-color: #047857; }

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

        QScrollArea#cardScrollArea { background-color: transparent; border: none; }
        QWidget#cardContainer { background-color: transparent; }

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
        QWidget#navWidget { background-color: #ffffff; border-right: 1px solid #e3e8f0; }
        QLabel#navLogoLabel { color: #1f2937; font-size: 34px; font-weight: 800; }
        QLabel#navTitleLabel { color: #1f2937; font-size: 15px; font-weight: 700; padding-bottom: 8px; }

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
        QPushButton#navHomeBtn:hover, QPushButton#navReviewBtn:hover,
        QPushButton#navWordsBtn:hover, QPushButton#navImportBtn:hover,
        QPushButton#navStatsBtn:hover, QPushButton#navDev1Btn:hover,
        QPushButton#navDev2Btn:hover, QPushButton#navDev3Btn:hover, QPushButton#navDev4Btn:hover {
            background-color: #eef4ff;
            color: #1d4ed8;
        }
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
// 页面切换
// ================================================================================

void MainWindow::onNavButtonClicked(int index)
{
    ui->stackedWidget->setCurrentIndex(index);
    if (index == 2) {
        m_pageWords->refreshWordsPage();
    } else if (index == 1) {
        m_pageReview->refreshReviewPage();
    } else if (index == 5) {
        m_pageQuiz->refresh();
    } else if (index == 6) {
        // 单词筛选页面无额外刷新逻辑
    } else if (index == 7) {
        m_pageEbbinghaus->refresh();
    }
}

// ================================================================================
// 导入完成回调
// ================================================================================

void MainWindow::onImportCompleted()
{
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
