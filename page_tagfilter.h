// ============================================================================
// 文件名：page_tagfilter.h
// 功能概述：标签筛选页面头文件 —— 提供按词库分类（四级/六级/考研/雅思等）
//          筛选单词的功能。顶部使用流式布局排列可互斥选中的标签按钮组，
//          下方以 QTableWidget 分页展示筛选结果，底部提供翻页控件。
// ============================================================================

#ifndef PAGE_TAGFILTER_H
#define PAGE_TAGFILTER_H

#include <QWidget>
#include <QTableWidget>
#include <QPushButton>
#include <QButtonGroup>
#include <QLabel>
#include "wordmanager.h"   // Word 结构体和 WordManager 定义

// PageTagFilter 类 —— 标签筛选页面
// 功能：通过流式布局的标签按钮组（QButtonGroup 互斥模式）按词库分类筛选单词，
//       以分页形式（每页 20 条）展示筛选结果，
//       支持点击行查看单词详情、翻页浏览。
class PageTagFilter : public QWidget
{
    Q_OBJECT
public:
    // 构造函数：传入用户 ID 和 API Key，构建完整 UI 并初始加载数据
    // @param userId 当前登录用户主键
    // @param apiKey AI 服务密钥（供 WordDetailDialog 使用）
    // @param parent 父级 Widget
    explicit PageTagFilter(int userId, const QString &apiKey, QWidget *parent = nullptr);

private slots:
    // 标签按钮点击槽函数：切换筛选条件，重置页码并刷新表格
    // @param index QButtonGroup 中的按钮 ID
    void onTagClicked(int index);

    // 表格单元格点击槽函数：点击单词行时打开详情对话框
    // @param row    被点击的行索引
    // @param column 被点击的列索引
    void onTableCellClicked(int row, int column);

    // "上一页"按钮点击：页码减 1 并刷新
    void onPrevClicked();

    // "下一页"按钮点击：页码加 1 并刷新
    void onNextClicked();

private:
    // 根据当前标签和页码从数据库加载数据，刷新表格和分页状态
    void refreshTable();

    // 将指定单词列表填充到表格中
    // @param words 要显示的单词列表
    void populateTable(const QVector<Word> &words);

    int m_userId;               // 当前用户 ID
    QString m_apiKey;           // AI 服务 API 密钥
    QString m_currentTag;       // 当前选中的标签（空字符串="全部"）
    int m_currentPage;          // 当前页码（从 1 开始）
    int m_pageSize;             // 每页显示数量（默认 20）

    QTableWidget *m_table;      // 单词列表表格
    QButtonGroup *m_tagGroup;   // 标签按钮组（互斥选中）
    QPushButton *m_prevBtn;     // "上一页"按钮
    QPushButton *m_nextBtn;     // "下一页"按钮
    QLabel *m_pageLabel;        // 页码显示标签（如 "1 / 5 页"）
    QLabel *m_totalLabel;       // 总单词数标签（如 "共 100 个单词"）
};

#endif // PAGE_TAGFILTER_H
