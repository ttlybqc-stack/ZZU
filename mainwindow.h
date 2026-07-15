#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QButtonGroup>
#include "databasemanager.h"

// 前向声明各个页面组件
class PageHome;
class PageWords;
class PageImport;

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

// MainWindow 类 — 主窗口（重构后只负责侧边栏导航和页面切换）
// 各页面逻辑已拆分到独立的 Page 组件中：
//   PageHome  — 首页概览（单词表格、闪卡、搜索、分页、打卡、统计）
//   PageImport — 导入导出（JSON/TXT 导入、PDF 导出）
//   PageWords  — 生词本（收藏单词管理）
//   PageReview / PageStats — 空壳占位，待开发
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    // 构造函数（带用户信息）
    explicit MainWindow(const User &user, QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    // 导航按钮点击 — 切换页面
    void onNavButtonClicked(int index);
    // 导入完成 — 刷新首页数据
    void onImportCompleted();
    // 退出登录
    void onLogoutClicked();

private:
    // 通用初始化
    void init();
    // 设置全局样式
    void applyMainStyle();
    // 创建管理员重置密码按钮
    void setupAdminButton();

    Ui::MainWindow *ui;
    User m_currentUser;
    QButtonGroup *m_navGroup;

    // ===== 页面组件 =====
    PageHome  *m_pageHome;   // 首页概览
    PageWords *m_pageWords;  // 生词本
    PageImport *m_pageImport; // 导入导出
};

#endif // MAINWINDOW_H
