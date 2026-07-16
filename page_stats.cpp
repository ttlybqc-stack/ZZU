#include "page_stats.h"
#include "./ui_page_stats.h"
#include "wordmanager.h"
#include "usermanager.h"
#include <QVBoxLayout>
#include <QSizePolicy>
#include <QPainter>

PageStats::PageStats(int userId, QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::PageStats)
    , m_userId(userId)
    , m_wordCountChart(nullptr)
    , m_wordCountChartView(nullptr)
    , m_studySeries(nullptr)
    , m_reviewSeries(nullptr)
    , m_wordCountYAxis(nullptr)
    , m_wordCountXAxis(nullptr)
    , m_durationChart(nullptr)
    , m_durationChartView(nullptr)
    , m_durationSeries(nullptr)
    , m_durationYAxis(nullptr)
    , m_durationXAxis(nullptr)
{
    ui->setupUi(this);
    setupCharts();
    refresh();

    connect(ui->wordCountWeekBtn, &QPushButton::clicked, this, &PageStats::onWordCountWeekBtnClicked);
    connect(ui->wordCountMonthBtn, &QPushButton::clicked, this, &PageStats::onWordCountMonthBtnClicked);
    connect(ui->durationWeekBtn, &QPushButton::clicked, this, &PageStats::onDurationWeekBtnClicked);
    connect(ui->durationMonthBtn, &QPushButton::clicked, this, &PageStats::onDurationMonthBtnClicked);
}

PageStats::~PageStats()
{
    delete ui;
}

void PageStats::setupCharts()
{
    m_wordCountChart = new QChart();
    m_wordCountChart->setTitle("");
    m_wordCountChart->legend()->setVisible(true);
    m_wordCountChart->legend()->setAlignment(Qt::AlignRight);
    m_wordCountChart->legend()->setBackgroundVisible(false);
    m_wordCountChart->legend()->setShowToolTips(false);

    m_studySeries = new QLineSeries();
    m_studySeries->setName("学习");
    QPen studyPen(QColor("#2563eb"));
    studyPen.setWidth(2);
    m_studySeries->setPen(studyPen);

    m_reviewSeries = new QLineSeries();
    m_reviewSeries->setName("复习");
    QPen reviewPen(QColor("#f59e0b"));
    reviewPen.setWidth(2);
    m_reviewSeries->setPen(reviewPen);

    m_wordCountChart->addSeries(m_studySeries);
    m_wordCountChart->addSeries(m_reviewSeries);

    m_wordCountXAxis = new QBarCategoryAxis();
    m_wordCountChart->addAxis(m_wordCountXAxis, Qt::AlignBottom);
    m_wordCountXAxis->setLabelsAngle(0);
    QFont xAxisFont = m_wordCountXAxis->labelsFont();
    xAxisFont.setPointSize(11);
    m_wordCountXAxis->setLabelsFont(xAxisFont);

    m_wordCountYAxis = new QValueAxis();
    m_wordCountYAxis->setLabelFormat("%d");
    m_wordCountYAxis->setTitleText("单词");
    QFont yAxisFont = m_wordCountYAxis->labelsFont();
    yAxisFont.setPointSize(10);
    m_wordCountYAxis->setLabelsFont(yAxisFont);
    QFont yTitleFont = m_wordCountYAxis->titleFont();
    yTitleFont.setPointSize(11);
    m_wordCountYAxis->setTitleFont(yTitleFont);
    m_wordCountChart->addAxis(m_wordCountYAxis, Qt::AlignLeft);

    m_studySeries->attachAxis(m_wordCountXAxis);
    m_studySeries->attachAxis(m_wordCountYAxis);
    m_reviewSeries->attachAxis(m_wordCountXAxis);
    m_reviewSeries->attachAxis(m_wordCountYAxis);

    m_wordCountChartView = new QChartView(m_wordCountChart);
    m_wordCountChartView->setRenderHint(QPainter::Antialiasing);
    m_wordCountChartView->setBackgroundBrush(QColor("#ffffff"));
    m_wordCountChartView->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_wordCountChartView->setMinimumSize(QSize(0, 0));

    QVBoxLayout *wordCountLayout = new QVBoxLayout(ui->wordCountChartContainer);
    wordCountLayout->setContentsMargins(0, 0, 0, 0);
    wordCountLayout->addWidget(m_wordCountChartView);

    m_durationChart = new QChart();
    m_durationChart->setTitle("");
    m_durationChart->legend()->setVisible(true);
    m_durationChart->legend()->setAlignment(Qt::AlignRight);
    m_durationChart->legend()->setBackgroundVisible(false);
    m_durationChart->legend()->setShowToolTips(false);

    m_durationSeries = new QLineSeries();
    m_durationSeries->setName("学习时长");
    QPen durationPen(QColor("#8b5cf6"));
    durationPen.setWidth(2);
    m_durationSeries->setPen(durationPen);

    m_durationChart->addSeries(m_durationSeries);

    m_durationXAxis = new QBarCategoryAxis();
    m_durationChart->addAxis(m_durationXAxis, Qt::AlignBottom);
    m_durationXAxis->setLabelsAngle(0);
    QFont durationXAxisFont = m_durationXAxis->labelsFont();
    durationXAxisFont.setPointSize(11);
    m_durationXAxis->setLabelsFont(durationXAxisFont);

    m_durationYAxis = new QValueAxis();
    m_durationYAxis->setLabelFormat("%d");
    m_durationYAxis->setTitleText("分钟");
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

void PageStats::refresh()
{
    WordManager wm;
    UserManager um;

    int totalWords = wm.getTotalWordCount();
    int learnedWords = wm.getLearnedWordCount(m_userId);
    int checkinCount = wm.getCheckinCount(m_userId);
    int favoritesCount = wm.getFavoriteCount(m_userId);

    ui->totalWordsValue->setText(QString::number(totalWords));
    ui->learnedValue->setText(QString::number(learnedWords));
    ui->checkinValue->setText(QString::number(checkinCount));
    ui->favoritesValue->setText(QString::number(favoritesCount));

    updateWordCountChart(7);
    updateDurationChart(7);
}

void PageStats::updateWordCountChart(int days)
{
    UserManager um;

    QMap<QString, int> studyCounts = um.getDailyStudyCount(m_userId, days, 0);
    QMap<QString, int> reviewCounts = um.getDailyStudyCount(m_userId, days, 1);

    m_studySeries->clear();
    m_reviewSeries->clear();

    QStringList categories;
    QStringList dateKeys = studyCounts.keys();
    int index = 0;

    if (days <= 7) {
        for (const QString &date : dateKeys) {
            categories.append(date);
            m_studySeries->append(index, studyCounts[date]);
            m_reviewSeries->append(index, reviewCounts.value(date, 0));
            index++;
        }
    } else {
        int chunkSize = 7;
        int totalDays = dateKeys.size();
        int chunkIndex = 0;
        for (int start = 0; start < totalDays; start += chunkSize) {
            int end = qMin(start + chunkSize - 1, totalDays - 1);
            QString label = dateKeys[start];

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

    m_wordCountXAxis->clear();
    m_wordCountXAxis->append(categories);

    if (days <= 7) {
        m_wordCountYAxis->setRange(0, 50);
    } else {
        m_wordCountYAxis->setRange(0, 500);
    }
    m_wordCountChart->update();
}

void PageStats::updateDurationChart(int days)
{
    UserManager um;

    QMap<QString, int> durations = um.getDailyStudyDuration(m_userId, days);

    m_durationSeries->clear();

    QStringList categories;
    QStringList dateKeys = durations.keys();
    int index = 0;

    if (days <= 7) {
        for (const QString &date : dateKeys) {
            categories.append(date);
            int minutes = durations[date] / 60;
            m_durationSeries->append(index, minutes);
            index++;
        }
    } else {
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
            m_durationSeries->append(chunkIndex, durationSum / 3600);
            chunkIndex++;
        }
    }

    m_durationXAxis->clear();
    m_durationXAxis->append(categories);

    if (days <= 7) {
        m_durationYAxis->setTitleText("分钟");
        m_durationYAxis->setRange(0, 30);
    } else {
        m_durationYAxis->setTitleText("小时");
        m_durationYAxis->setRange(0, 20);
    }
    m_durationChart->update();
}

void PageStats::onWordCountWeekBtnClicked()
{
    ui->wordCountWeekBtn->setChecked(true);
    ui->wordCountMonthBtn->setChecked(false);
    updateWordCountChart(7);
}

void PageStats::onWordCountMonthBtnClicked()
{
    ui->wordCountWeekBtn->setChecked(false);
    ui->wordCountMonthBtn->setChecked(true);
    updateWordCountChart(30);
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
