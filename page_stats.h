// ============================================================================
// 文件名：page_stats.h
// 功能概述：学习统计页面头文件 —— 使用 Qt Charts 绘制学习数据趋势图。
//          包含"每日学习单词数"（学习+复习双折线）和"每日学习时长"两张图表，
//          每张图表支持周/月视图切换。顶部有概览统计区域（总词数、已学、打卡、收藏）。
// ============================================================================

#ifndef PAGE_STATS_H
#define PAGE_STATS_H

#include <QWidget>
#include <QChart>          // Qt Charts 图表对象
#include <QChartView>      // 图表渲染视图
#include <QLineSeries>     // 折线图数据系列
#include <QValueAxis>      // 数值坐标轴
#include <QBarCategoryAxis> // 分类坐标轴（用于日期标签）

QT_BEGIN_NAMESPACE
namespace Ui {
class PageStats;   // UI 设计师生成的页面类
}
QT_END_NAMESPACE

// PageStats 类 —— 学习统计页面
// 功能：以 Qt Charts 折线图展示用户的学习和复习数据趋势，
//       包括每日学习单词数（双折线）、每日学习时长，支持按周/月切换视角。
class PageStats : public QWidget
{
    Q_OBJECT

public:
    // 构造函数：传入用户 ID，初始化图表和概览数据
    // @param userId 当前登录用户主键
    // @param parent 父级 Widget
    explicit PageStats(int userId, QWidget *parent = nullptr);
    ~PageStats();

    // 刷新所有统计数据（概览 + 图表），供外部调用
    void refresh();

private slots:
    // --- 单词数量图：周/月切换按钮槽函数 ---
    void onWordCountWeekBtnClicked();   // 切换到"周"视图（7天）
    void onWordCountMonthBtnClicked();  // 切换到"月"视图（30天）

    // --- 学习时长图：周/月切换按钮槽函数 ---
    void onDurationWeekBtnClicked();    // 切换到"周"视图（7天）
    void onDurationMonthBtnClicked();   // 切换到"月"视图（30天）

private:
    // 初始化两个图表（单词数量图 + 学习时长图）
    void setupCharts();

    // 根据天数更新单词数量折线图
    // @param days 天数（7=周, 30=月）
    void updateWordCountChart(int days);

    // 根据天数更新学习时长折线图
    // @param days 天数（7=周, 30=月）
    void updateDurationChart(int days);

    Ui::PageStats *ui;     // UI 对象
    int m_userId;          // 当前用户 ID

    // ===== 图表一：每日学习单词数 =====
    QChart *m_wordCountChart;            // 图表对象
    QChartView *m_wordCountChartView;    // 渲染视图
    QLineSeries *m_studySeries;          // "学习"折线（蓝色）
    QLineSeries *m_reviewSeries;         // "复习"折线（橙色）
    QValueAxis *m_wordCountYAxis;        // Y 轴：单词数（数值轴）
    QBarCategoryAxis *m_wordCountXAxis;  // X 轴：日期标签（分类轴）

    // ===== 图表二：每日学习时长 =====
    QChart *m_durationChart;             // 图表对象
    QChartView *m_durationChartView;     // 渲染视图
    QLineSeries *m_durationSeries;       // "时长"折线（紫色）
    QValueAxis *m_durationYAxis;         // Y 轴：时长（分钟/小时）
    QBarCategoryAxis *m_durationXAxis;   // X 轴：日期标签
};

#endif // PAGE_STATS_H
