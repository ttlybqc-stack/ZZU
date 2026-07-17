// ============================================================================
// 文件名：page_review.h
// 功能概述：生词复习页面 —— 展示用户标记为"不认识"的单词列表，
//          支持点击单元格查看单词详情，点击"开始复习"按钮调用 ReviewDialog
//          进行交互式复习流程。
// ============================================================================

#ifndef PAGEREVIEW_H
#define PAGEREVIEW_H

#include <QWidget>

namespace Ui {
class PageReview;  // UI 设计师生成的界面类前向声明
}

// PageReview 类 —— 生词复习页面
// 功能：以表格形式展示用户所有"不认识"的单词（来源于 UserManager::getUnknownWords），
//       提供"开始复习"按钮启动 ReviewDialog 复习弹窗，
//       点击表格行可打开 WordDetailDialog 查看单词详情。
class PageReview : public QWidget
{
    Q_OBJECT

public:
    // 构造函数：初始化 UI 布局、表格样式、信号槽绑定
    explicit PageReview(QWidget *parent = nullptr);
    ~PageReview();

    // 设置当前登录用户 ID，并自动刷新复习列表
    void setUserId(int userId);

    // 刷新复习页面表格数据（重新从数据库加载生词列表）
    void refreshReviewPage();

private slots:
    // 表格单元格点击槽函数：点击某行时打开该单词的详情对话框
    // @param row    被点击的行索引
    // @param column 被点击的列索引
    void onReviewTableCellClicked(int row, int column);

private:
    Ui::PageReview *ui;  // 由 .ui 设计师文件生成的 UI 对象
    int m_userId;        // 当前登录用户的 ID
};

#endif // PAGEREVIEW_H
