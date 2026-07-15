#ifndef PAGE_STATS_H
#define PAGE_STATS_H

#include <QWidget>
#include <QChart>
#include <QChartView>
#include <QLineSeries>
#include <QValueAxis>
#include <QBarCategoryAxis>

QT_BEGIN_NAMESPACE
namespace Ui {
class PageStats;
}
QT_END_NAMESPACE

class PageStats : public QWidget
{
    Q_OBJECT

public:
    explicit PageStats(int userId, QWidget *parent = nullptr);
    ~PageStats() override;

    void refresh();

private slots:
    void onWordCountWeekBtnClicked();
    void onWordCountMonthBtnClicked();
    void onDurationWeekBtnClicked();
    void onDurationMonthBtnClicked();

private:
    void setupCharts();
    void updateWordCountChart(int days);
    void updateDurationChart(int days);

    Ui::PageStats *ui;
    int m_userId;

    // 单词学习量图表
    QChart *m_wordCountChart;
    QChartView *m_wordCountChartView;
    QLineSeries *m_studySeries;
    QLineSeries *m_reviewSeries;
    QValueAxis *m_wordCountYAxis;
    QBarCategoryAxis *m_wordCountXAxis;

    // 学习时长图表
    QChart *m_durationChart;
    QChartView *m_durationChartView;
    QLineSeries *m_durationSeries;
    QValueAxis *m_durationYAxis;
    QBarCategoryAxis *m_durationXAxis;
};

#endif // PAGE_STATS_H