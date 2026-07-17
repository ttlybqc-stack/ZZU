// ============================================================================
// 文件名：page_stats.cpp
// 功能概述：学习统计页面实现 —— 使用 Qt Charts 框架绘制学习数据统计图。
//          包含两个图标区域：
//          1. "每日学习单词"折线图：展示"学习"和"复习"两条线（QLineSeries），
//             支持按周/月切换。
//          2. "每日学习时长"折线图：展示每日学习分钟数，同样支持周/月切换。
//          顶部展示总词数、已学词数、打卡次数、收藏数等概览数据。
// ============================================================================

#include "page_stats.h"
#include "./ui_page_stats.h"
#include "wordmanager.h"   // 词库管理（总词数、已学词数、打卡、收藏统计）
#include "usermanager.h"   // 用户管理（获取每日学习/复习数量和时长数据）
#include <QVBoxLayout>
#include <QSizePolicy>
#include <QPainter>

// ============================================================================
// 构造函数
// 【功能】初始化统计页面：加载 UI 布局、创建图表、绑定周/月切换按钮信号、
//         调用 refresh() 填充数据
// 【参数】userId — 当前登录用户 ID
//        parent — 父级 Widget
// ============================================================================
PageStats::PageStats(int userId, QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::PageStats)
    , m_userId(userId)
    // 所有图表成员初始化为 nullptr，后续由 setupCharts() 创建
    , m_wordCountChart(nullptr)
    , m_wordCountChartView(nullptr)
    , m_studySeries(nullptr)       // "学习"折线
    , m_reviewSeries(nullptr)      // "复习"折线
    , m_wordCountYAxis(nullptr)    // 单词数 Y 轴（数值轴）
    , m_wordCountXAxis(nullptr)    // 日期 X 轴（分类轴）
    , m_durationChart(nullptr)
    , m_durationChartView(nullptr)
    , m_durationSeries(nullptr)    // "时长"折线
    , m_durationYAxis(nullptr)     // 时长 Y 轴（数值轴）
    , m_durationXAxis(nullptr)     // 日期 X 轴（分类轴）
{
    ui->setupUi(this);
    setupCharts();  // 创建并配置所有 Qt Charts 组件
    refresh();      // 初始加载数据

    // ===================== 信号绑定：周/月切换按钮 =====================
    // 单词数量图——周按钮点击
    connect(ui->wordCountWeekBtn, &QPushButton::clicked, this, &PageStats::onWordCountWeekBtnClicked);
    // 单词数量图——月按钮点击
    connect(ui->wordCountMonthBtn, &QPushButton::clicked, this, &PageStats::onWordCountMonthBtnClicked);
    // 学习时长图——周按钮点击
    connect(ui->durationWeekBtn, &QPushButton::clicked, this, &PageStats::onDurationWeekBtnClicked);
    // 学习时长图——月按钮点击
    connect(ui->durationMonthBtn, &QPushButton::clicked, this, &PageStats::onDurationMonthBtnClicked);
}

// ============================================================================
// 析构函数
// ============================================================================
PageStats::~PageStats()
{
    delete ui;  // Qt 父子机制会自动清理图表相关对象（添加到了布局中）
}

// ============================================================================
// setupCharts — 创建并配置两个图表
// 【功能】构建"每日学习单词数"和"每日学习时长"两个 QChart 对象，配置
//         坐标轴（QValueAxis / QBarCategoryAxis）、折线系列（QLineSeries）、
//         图例样式、抗锯齿渲染，并将 QChartView 嵌入到 UI 容器中。
// 【核心逻辑】
//   图表一（单词量）：
//     - 两条 QLineSeries：学习（蓝色 #2563eb）和复习（橙色 #f59e0b）
//     - X 轴：QBarCategoryAxis（日期字符串），Y 轴：QValueAxis（整数单词数）
//   图表二（时长）：
//     - 一条 QLineSeries：学习时长（紫色 #8b5cf6）
//     - X 轴：同上，Y 轴：分钟数
// ============================================================================
void PageStats::setupCharts()
{
    // ===================== 图表一：每日学习单词数 =====================
    m_wordCountChart = new QChart();
    m_wordCountChart->setTitle("");               // 标题留空（UI 中已有独立标题）
    m_wordCountChart->legend()->setVisible(true);  // 显示图例
    m_wordCountChart->legend()->setAlignment(Qt::AlignRight);        // 图例右对齐
    m_wordCountChart->legend()->setBackgroundVisible(false);         // 图例背景透明
    m_wordCountChart->legend()->setShowToolTips(false);              // 图例不显示工具提示

    // 学习折线系列
    m_studySeries = new QLineSeries();
    m_studySeries->setName("学习");               // 图例名称
    QPen studyPen(QColor("#2563eb"));              // 蓝色线
    studyPen.setWidth(2);                          // 线宽 2px
    m_studySeries->setPen(studyPen);

    // 复习折线系列
    m_reviewSeries = new QLineSeries();
    m_reviewSeries->setName("复习");               // 图例名称
    QPen reviewPen(QColor("#f59e0b"));             // 橙色线
    reviewPen.setWidth(2);
    m_reviewSeries->setPen(reviewPen);

    // 将两条折线添加到图表
    m_wordCountChart->addSeries(m_studySeries);
    m_wordCountChart->addSeries(m_reviewSeries);

    // X 轴：分类轴（日期标签）
    m_wordCountXAxis = new QBarCategoryAxis();
    m_wordCountChart->addAxis(m_wordCountXAxis, Qt::AlignBottom);
    m_wordCountXAxis->setLabelsAngle(0);           // 标签不旋转
    QFont xAxisFont = m_wordCountXAxis->labelsFont();
    xAxisFont.setPointSize(11);
    m_wordCountXAxis->setLabelsFont(xAxisFont);

    // Y 轴：数值轴（单词数）
    m_wordCountYAxis = new QValueAxis();
    m_wordCountYAxis->setLabelFormat("%d");         // 整数格式
    m_wordCountYAxis->setTitleText("单词");          // Y 轴标题
    QFont yAxisFont = m_wordCountYAxis->labelsFont();
    yAxisFont.setPointSize(10);
    m_wordCountYAxis->setLabelsFont(yAxisFont);
    QFont yTitleFont = m_wordCountYAxis->titleFont();
    yTitleFont.setPointSize(11);
    m_wordCountYAxis->setTitleFont(yTitleFont);
    m_wordCountChart->addAxis(m_wordCountYAxis, Qt::AlignLeft);

    // 将两条折线关联到 X/Y 轴
    m_studySeries->attachAxis(m_wordCountXAxis);
    m_studySeries->attachAxis(m_wordCountYAxis);
    m_reviewSeries->attachAxis(m_wordCountXAxis);
    m_reviewSeries->attachAxis(m_wordCountYAxis);

    // QChartView 渲染视图
    m_wordCountChartView = new QChartView(m_wordCountChart);
    m_wordCountChartView->setRenderHint(QPainter::Antialiasing);  // 抗锯齿
    m_wordCountChartView->setBackgroundBrush(QColor("#ffffff"));  // 白色背景
    m_wordCountChartView->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_wordCountChartView->setMinimumSize(QSize(0, 0));

    // 嵌入到 .ui 中预留的容器 Widget 中
    QVBoxLayout *wordCountLayout = new QVBoxLayout(ui->wordCountChartContainer);
    wordCountLayout->setContentsMargins(0, 0, 0, 0);
    wordCountLayout->addWidget(m_wordCountChartView);

    // ===================== 图表二：每日学习时长 =====================
    m_durationChart = new QChart();
    m_durationChart->setTitle("");
    m_durationChart->legend()->setVisible(true);
    m_durationChart->legend()->setAlignment(Qt::AlignRight);
    m_durationChart->legend()->setBackgroundVisible(false);
    m_durationChart->legend()->setShowToolTips(false);

    // 学习时长折线系列
    m_durationSeries = new QLineSeries();
    m_durationSeries->setName("学习时长");
    QPen durationPen(QColor("#8b5cf6"));            // 紫色线
    durationPen.setWidth(2);
    m_durationSeries->setPen(durationPen);

    m_durationChart->addSeries(m_durationSeries);

    // X 轴：分类轴（日期标签）
    m_durationXAxis = new QBarCategoryAxis();
    m_durationChart->addAxis(m_durationXAxis, Qt::AlignBottom);
    m_durationXAxis->setLabelsAngle(0);
    QFont durationXAxisFont = m_durationXAxis->labelsFont();
    durationXAxisFont.setPointSize(11);
    m_durationXAxis->setLabelsFont(durationXAxisFont);

    // Y 轴：数值轴（时长）
    m_durationYAxis = new QValueAxis();
    m_durationYAxis->setLabelFormat("%d");
    m_durationYAxis->setTitleText("分钟");           // 默认分钟
    QFont durationYAxisFont = m_durationYAxis->labelsFont();
    durationYAxisFont.setPointSize(10);
    m_durationYAxis->setLabelsFont(durationYAxisFont);
    QFont durationYTitleFont = m_durationYAxis->titleFont();
    durationYTitleFont.setPointSize(11);
    m_durationYAxis->setTitleFont(durationYTitleFont);
    m_durationChart->addAxis(m_durationYAxis, Qt::AlignLeft);

    m_durationSeries->attachAxis(m_durationXAxis);
    m_durationSeries->attachAxis(m_durationYAxis);

    m_durationChartView = new QChartView(m_durationChart);
    m_durationChartView->setRenderHint(QPainter::Antialiasing);
    m_durationChartView->setBackgroundBrush(QColor("#ffffff"));
    m_durationChartView->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_durationChartView->setMinimumSize(QSize(0, 0));

    QVBoxLayout *durationLayout = new QVBoxLayout(ui->durationChartContainer);
    durationLayout->setContentsMargins(0, 0, 0, 0);
    durationLayout->addWidget(m_durationChartView);
}

// ============================================================================
// refresh — 刷新所有统计数据
// 【功能】从 WordManager / UserManager 读取概览数据更新顶部标签，
//         然后调用图表更新方法加载折线图数据（默认展示最近 7 天）。
// 【核心逻辑】
//   概览数据包括：总词数、已学词数、打卡次数、收藏数
//   默认为周视图（days=7），月视图为 30 天
// ============================================================================
void PageStats::refresh()
{
    WordManager wm;
    UserManager um;

    // 从数据库获取概览统计
    int totalWords = wm.getTotalWordCount();           // 词库总单词数
    int learnedWords = wm.getLearnedWordCount(m_userId); // 当前用户已学单词数
    int checkinCount = wm.getCheckinCount(m_userId);     // 当前用户打卡天数
    int favoritesCount = wm.getFavoriteCount(m_userId);  // 当前用户收藏单词数

    // 更新顶部 4 个概览数据标签
    ui->totalWordsValue->setText(QString::number(totalWords));
    ui->learnedValue->setText(QString::number(learnedWords));
    ui->checkinValue->setText(QString::number(checkinCount));
    ui->favoritesValue->setText(QString::number(favoritesCount));

    // 默认展示最近 7 天数据
    updateWordCountChart(7);
    updateDurationChart(7);
}

// ============================================================================
// updateWordCountChart — 更新单词数量折线图
// 【功能】根据指定天数从数据库加载数据并更新"学习/复习单词数"折线图
// 【参数】days — 查询最近多少天的数据（7=周，30=月）
// 【核心逻辑】
//   周模式（days≤7）：
//     - 每天一个数据点，直接按日期展示
//     - Y 轴范围 0~50
//   月模式（days>7）：
//     - 每 7 天为一组，求和后展示
//     - Y 轴范围 0~500
//   X 轴使用 QBarCategoryAxis 显示日期标签
// ============================================================================
void PageStats::updateWordCountChart(int days)
{
    UserManager um;

    // 获取每日学习数量（is_review=0 表示学习，1 表示复习）
    QMap<QString, int> studyCounts = um.getDailyStudyCount(m_userId, days, 0);
    QMap<QString, int> reviewCounts = um.getDailyStudyCount(m_userId, days, 1);

    // 清空旧数据
    m_studySeries->clear();
    m_reviewSeries->clear();

    QStringList categories;       // X 轴分类标签
    QStringList dateKeys = studyCounts.keys(); // 已排序的日期列表
    int index = 0;               // 数据点索引

    if (days <= 7) {
        // ======== 周模式：逐日展示 ========
        for (const QString &date : dateKeys) {
            categories.append(date);
            m_studySeries->append(index, studyCounts[date]);
            m_reviewSeries->append(index, reviewCounts.value(date, 0));
            index++;
        }
    } else {
        // ======== 月模式：每 7 天聚合求和 ========
        int chunkSize = 7;       // 每段 7 天
        int totalDays = dateKeys.size();
        int chunkIndex = 0;
        for (int start = 0; start < totalDays; start += chunkSize) {
            int end = qMin(start + chunkSize - 1, totalDays - 1);
            QString label = dateKeys[start];  // 用该段第一天作为标签

            int studySum = 0, reviewSum = 0;
            for (int i = start; i <= end; ++i) {
                studySum += studyCounts.value(dateKeys[i], 0);
                reviewSum += reviewCounts.value(dateKeys[i], 0);
            }

            categories.append(label);
            m_studySeries->append(chunkIndex, studySum);
            m_reviewSeries->append(chunkIndex, reviewSum);
            chunkIndex++;
        }
    }

    // 更新 X 轴标签
    m_wordCountXAxis->clear();
    m_wordCountXAxis->append(categories);

    // 根据模式设置 Y 轴范围
    if (days <= 7) {
        m_wordCountYAxis->setRange(0, 50);   // 周视图：0~50 词
    } else {
        m_wordCountYAxis->setRange(0, 500);  // 月视图：0~500 词（聚合值）
    }
    m_wordCountChart->update();  // 触发重绘
}

// ============================================================================
// updateDurationChart — 更新学习时长折线图
// 【功能】根据指定天数从数据库加载时长数据并更新折线图
// 【参数】days — 查询最近多少天（7=周，30=月）
// 【核心逻辑】
//   周模式（days≤7）：
//     - 每天一个数据点，单位：分钟，Y 轴 0~30
//   月模式（days>7）：
//     - 每 7 天聚合，单位：小时，Y 轴 0~20
//   原始数据以秒存储，需要 /60 转分钟或 /3600 转小时
// ============================================================================
void PageStats::updateDurationChart(int days)
{
    UserManager um;

    // 获取每日学习时长（原始单位：秒）
    QMap<QString, int> durations = um.getDailyStudyDuration(m_userId, days);

    m_durationSeries->clear();

    QStringList categories;
    QStringList dateKeys = durations.keys();
    int index = 0;

    if (days <= 7) {
        // ======== 周模式：逐日展示分钟数 ========
        for (const QString &date : dateKeys) {
            categories.append(date);
            int minutes = durations[date] / 60;  // 秒 → 分钟
            m_durationSeries->append(index, minutes);
            index++;
        }
    } else {
        // ======== 月模式：每 7 天聚合求和，转换为小时 ========
        int chunkSize = 7;
        int totalDays = dateKeys.size();
        int chunkIndex = 0;
        for (int start = 0; start < totalDays; start += chunkSize) {
            int end = qMin(start + chunkSize - 1, totalDays - 1);
            QString label = dateKeys[start];

            int durationSum = 0;
            for (int i = start; i <= end; ++i) {
                durationSum += durations.value(dateKeys[i], 0);
            }

            categories.append(label);
            m_durationSeries->append(chunkIndex, durationSum / 3600);  // 秒 → 小时
            chunkIndex++;
        }
    }

    m_durationXAxis->clear();
    m_durationXAxis->append(categories);

    // 根据模式设置 Y 轴范围和标题
    if (days <= 7) {
        m_durationYAxis->setTitleText("分钟");
        m_durationYAxis->setRange(0, 30);
    } else {
        m_durationYAxis->setTitleText("小时");
        m_durationYAxis->setRange(0, 20);
    }
    m_durationChart->update();
}

// ====================================================================
// 以下 4 个槽函数为周/月切换按钮响应
// 功能：切换按钮选中状态，并调用对应图表更新函数传入 7（周）或 30（月）
// ====================================================================

void PageStats::onWordCountWeekBtnClicked()
{
    ui->wordCountWeekBtn->setChecked(true);   // 标记"周"为选中
    ui->wordCountMonthBtn->setChecked(false);  // 取消"月"选中
    updateWordCountChart(7);                   // 刷新为近 7 天数据
}

void PageStats::onWordCountMonthBtnClicked()
{
    ui->wordCountWeekBtn->setChecked(false);
    ui->wordCountMonthBtn->setChecked(true);
    updateWordCountChart(30);                  // 刷新为近 30 天数据
}

void PageStats::onDurationWeekBtnClicked()
{
    ui->durationWeekBtn->setChecked(true);
    ui->durationMonthBtn->setChecked(false);
    updateDurationChart(7);
}

void PageStats::onDurationMonthBtnClicked()
{
    ui->durationWeekBtn->setChecked(false);
    ui->durationMonthBtn->setChecked(true);
    updateDurationChart(30);
}
