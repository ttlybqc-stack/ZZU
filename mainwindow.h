// ================================================================================
// 文件：mainwindow.h
// 功能：主窗口类声明 — 英语词汇学习应用的主框架
//
// 架构设计：
//   MainWindow 采用"瘦主框架"设计，自身只负责以下核心职责：
//   1. 左侧导航栏管理（QButtonGroup 互斥按钮组实现单选导航）
//   2. 9 个功能页面的创建、挂载到 QStackedWidget 和切换控制
//   3. 全局样式表（QSS）统一管理
//   4. 退出登录功能
//
//   各功能页面的具体业务逻辑由独立的 Page* 类实现：
//   - PageHome      (首页概览)
//   - PageReview    (复习巩固)
//   - PageWords     (生词本)
//   - PageImport    (词库导入导出)
//   - PageStats     (学习统计)
//   - PageQuiz      (单词测试)
//   - PageTagFilter (单词筛选)
//   - PageEbbinghaus(艾宾浩斯巩固)
//   - PageSentences (长难句精读)
//
//   通过这种分离设计，MainWindow 保持了简洁，各页面模块高度解耦。
// ================================================================================

#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QButtonGroup>
#include "databasemanager.h"

// 前向声明各个页面组件（减少编译依赖，加速编译）
class PageHome;        // 首页概览 — 显示统计数据、签到、词库概览
class PageWords;       // 生词本   — 单词列表、搜索、添加、删除
class PageImport;      // 导入导出 — 批量导入/导出词库数据
class PageQuiz;        // 单词测试 — 选择题形式的词汇测试
class PageReview;      // 复习巩固 — 基于记忆曲线复习已学单词
class PageStats;       // 学习统计 — 学习进度和成绩的可视化图表
class PageSentences;   // 长难句精读 — 长难句分析和学习
class PageTagFilter;   // 单词筛选 — 按标签/分类筛选单词
class PageEbbinghaus;  // 艾宾浩斯巩固 — 基于遗忘曲线的智能复习 + AI语法测试

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;      // 由 Qt Designer / uic 自动生成的 UI 类
}
QT_END_NAMESPACE

// ================================================================================
// MainWindow 类
// 职责：侧边栏导航、页面切换、全局样式、退出登录
// 继承：QMainWindow — Qt 标准主窗口框架（自带菜单栏、状态栏、中心区域）
// ================================================================================
class MainWindow : public QMainWindow
{
    Q_OBJECT  // Qt 元对象系统宏，启用信号/槽和运行时类型信息

public:
    // 【功能】构造函数 — 初始化主窗口
    // 【参数】
    //   user   — 当前登录用户的信息（ID、用户名、角色），由登录对话框传递
    //   parent — 父窗口指针，默认为 nullptr（顶层窗口）
    explicit MainWindow(const User &user, QWidget *parent = nullptr);

    // 【功能】析构函数 — 释放 UI 资源
    ~MainWindow() override;

private slots:
    // 【槽函数】导航按钮点击处理
    // 【功能】根据按钮 ID（index）切换 QStackedWidget 到对应页面
    // 【参数】index — 导航按钮索引（0=首页, 1=复习, 2=生词本, 3=导入, 4=统计, 5=测试, 6=筛选, 7=艾宾浩斯, 8=长难句）
    // 【核心逻辑】切换页面时触发对应页面的数据刷新（refreshWordsPage / refreshReviewPage 等）
    void onNavButtonClicked(int index);

    // 【槽函数】词库导入完成处理
    // 【功能】响应 PageImport::importCompleted 信号，刷新首页数据
    // 【核心逻辑】导入新词库后，首页的统计数据需要同步更新
    void onImportCompleted();

    // 【槽函数】退出登录按钮点击
    // 【功能】弹出确认对话框，用户确认后关闭主窗口
    // 【核心逻辑】关闭主窗口后，main.cpp 中的 while 循环结束，程序退出
    void onLogoutClicked();

private:
    // 【功能】统一初始化入口 — 被构造函数调用
    // 【核心逻辑】依次完成：setupUi → 样式应用 → 数据库连接 → 导航栏初始化 → 9个页面创建挂载
    void init();

    // 【功能】应用全局样式表（QSS）
    // 【核心逻辑】设置窗口标题、大小，并通过 setStyleSheet() 统一管理所有组件的视觉样式
    void applyMainStyle();

    // ===== 成员变量 =====

    Ui::MainWindow *ui;            // Qt Designer 生成的 UI 对象（管理所有 UI 组件）
    User m_currentUser;            // 当前登录用户的信息（ID、用户名、角色）
    QButtonGroup *m_navGroup;     // 互斥按钮组 — 实现导航栏的单选效果（同一时间只有一个按钮被选中）

    // 9 个功能页面组件指针（前向声明，实际定义在各 page_*.h 中）
    PageHome  *m_pageHome;         // 首页概览
    PageWords *m_pageWords;        // 生词本
    PageImport *m_pageImport;      // 词库导入导出
    PageQuiz  *m_pageQuiz;         // 单词测试
    PageReview *m_pageReview;      // 复习巩固
    PageStats *m_pageStats;        // 学习统计
    PageSentences *m_pageSentences; // 长难句精读
    PageTagFilter *m_pageTagFilter; // 单词筛选
    PageEbbinghaus *m_pageEbbinghaus; // 艾宾浩斯巩固
};

#endif // MAINWINDOW_H
