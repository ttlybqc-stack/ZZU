// ============================================================================
// 文件名：page_words.h
// 功能概述：收藏词书页面头文件 —— 纯代码构建 QTableWidget 展示用户收藏单词，
//          每行提供"取消收藏"按钮可移除单词，点击行可打开单词详情弹窗。
// ============================================================================

#ifndef PAGE_WORDS_H
#define PAGE_WORDS_H

#include <QWidget>
#include <QTableWidget>
#include "wordmanager.h"   // Word 数据结构定义

// PageWords 类 —— 收藏词书页面
// 功能：纯代码构造表格视图，展示用户所有收藏单词，
//       支持行点击查看单词详情、行内"取消收藏"按钮一键移除。
class PageWords : public QWidget
{
    Q_OBJECT
public:
    // 构造函数：传入用户 ID 和 API Key，构建页面 UI
    // @param userId 当前登录用户主键
    // @param apiKey AI 服务密钥（供 WordDetailDialog 使用）
    // @param parent 父级 Widget
    explicit PageWords(int userId, const QString &apiKey, QWidget *parent = nullptr);

    // 刷新收藏列表显示（重新从数据库加载并填充表格）
    void refreshWordsPage();

private slots:
    // 表格单元格点击槽函数：点击单词行（非操作列）时打开详情对话框
    // @param row    被点击的行索引
    // @param column 被点击的列索引
    void onWordsTableCellClicked(int row, int column);

private:
    QTableWidget *m_wordsTable;  // 收藏单词表格（纯代码构建，非 .ui 设计）
    int m_userId;                // 当前用户 ID
    QString m_apiKey;            // AI 服务 API 密钥
};

#endif
