#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QButtonGroup>
#include <QTableWidget>
#include "databasemanager.h"

// 前向声明，减少编译依赖
class FlowLayout;

// Qt 命名空间声明（Qt Designer 生成的 UI 类需要）
QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

// 视图模式枚举
// 定义主页面的两种显示模式：表格视图和闪卡视图
enum class ViewMode {
    Table,  // 表格视图：以列表形式显示单词，支持搜索和分页
    Card    // 闪卡视图：以卡片形式显示单词，支持翻转查看详情
};

// MainWindow 类 — 主窗口
// 功能：
//   1. 单词列表展示（表格视图 / 闪卡视图切换）
//   2. 单词搜索和分页浏览
//   3. 用户打卡功能
//   4. 单词详情查看（点击表格行或双击卡片）
//   5. 词库导入导出
//   6. 侧边栏导航（首页、复习、生词本、导入导出、学习统计）
//   7. 管理员功能（重置用户密码）
//   8. 用户退出登录
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    // 构造函数（无用户信息）
    // 参数：parent — 父窗口指针，默认为 nullptr
    explicit MainWindow(QWidget *parent = nullptr);

    // 构造函数（带用户信息）
    // 参数：
    //   user   — 当前登录用户信息（含 ID、用户名、角色）
    //   parent — 父窗口指针，默认为 nullptr
    explicit MainWindow(const User &user, QWidget *parent = nullptr);

    // 析构函数
    // 释放 Qt Designer 生成的 UI 对象
    ~MainWindow() override;

private slots:
    // 搜索框文字变化时触发
    // 参数：text — 当前搜索关键词
    // 行为：实时搜索单词，重置到第一页
    void onSearchTextChanged(const QString &text);

    // 点击上一页按钮时触发
    // 行为：如果当前页大于 1，跳转到上一页
    void onPrevClicked();

    // 点击下一页按钮时触发
    // 行为：如果当前页小于总页数，跳转到下一页
    void onNextClicked();

    // 每页显示数量变化时触发
    // 参数：index — 下拉框选中的索引（对应不同的每页数量）
    // 行为：重新计算页码并刷新视图
    void onPageSizeChanged(int index);

    // 页码输入框编辑完成时触发
    // 行为：跳转到用户输入的指定页码
    void onJumpToPage();

    // 点击今日打卡按钮时触发
    // 行为：调用 WordManager 进行打卡，更新打卡状态和累计天数
    void onCheckInClicked();

    // 点击表格单元格时触发
    // 参数：
    //   row    — 点击的行索引
    //   column — 点击的列索引
    // 行为：获取该行对应的单词 ID，弹出单词详情窗口
    void onTableCellClicked(int row, int column);

    // 点击导入词汇文件按钮时触发（旧入口，已迁移到导入导出页面）
    // 行为：选择 JSON/TXT 文件，替换当前词库
    void onImportWordsClicked();

    // 切换表格 / 闪卡视图
    // 行为：在表格视图和闪卡视图之间切换，刷新显示内容
    void onToggleView();

    // 双击闪卡时触发
    // 参数：wordId — 双击的单词 ID
    // 行为：弹出单词详情窗口（复用 showWordDetail 逻辑）
    void onCardDoubleClicked(int wordId);

    // 管理员重置用户密码
    // 行为：弹出重置密码对话框，输入用户名和新密码，调用 UserManager 重置
    void onResetPasswordClicked();

    // 点击左侧导航栏按钮时触发
    // 参数：index — 按钮索引（对应 stackedWidget 的页面索引）
    // 行为：切换到对应的页面（首页、复习、生词本、导入导出、学习统计）
    void onNavButtonClicked(int index);

    // 生词本页面表格点击事件
    // 参数：
    //   row    — 点击的行索引
    //   column — 点击的列索引
    // 行为：获取该行对应的单词 ID，弹出单词详情窗口
    void onWordsTableCellClicked(int row, int column);

    // 刷新生词本页面
    // 行为：从数据库获取用户收藏的单词，更新生词本表格
    void refreshWordsPage();

    // 退出登录
    // 行为：弹出确认对话框，确认后关闭主窗口，返回登录界面
    void onLogoutClicked();

    // 导入导出页面 — 导入按钮点击
    // 行为：选择 JSON/TXT 文件，替换当前词库
    void onImportBtnClicked();

    // 导入导出页面 — 导出按钮点击
    // 行为：根据用户选择（全部单词/收藏单词）生成 PDF 文件
    void onExportBtnClicked();

private:
    // 初始化函数
    // 功能：通用初始化逻辑，被两个构造函数调用
    // 包括：数据库连接、UI 初始化、信号槽绑定、样式设置
    void init();

    // 把查询到的一页单词显示到 QTableWidget 表格中
    // 参数：words — 当前页的单词列表
    // 行为：清空表格，逐行添加单词数据，设置等级标签颜色
    void populateTable(const QVector<Word> &words);

    // 用单词列表填充卡片流式布局
    // 参数：words — 当前页的单词列表
    // 行为：清空卡片布局，创建 FlashCard 组件并添加到 FlowLayout
    void populateCards(const QVector<Word> &words);

    // 按当前搜索关键词、页码、每页数量重新查询并刷新当前视图
    // 行为：根据当前视图模式（表格/卡片）调用对应的填充方法
    void refreshTable();

    // 刷新累计打卡天数标签
    // 行为：从数据库获取用户累计打卡天数，更新界面显示
    void refreshCheckinCount();

    // 刷新学习统计卡片
    // 行为：获取用户今日学习单词数和已掌握单词数，更新界面显示
    void refreshStudyStats();

    // 更新日期卡片显示当天日期
    // 行为：获取当前日期，显示日期、星期等信息
    void updateDateCard();

    // 设置主窗口整体样式表
    // 行为：应用自定义样式（颜色、字体、边框等）
    void applyMainStyle();

    // 根据 wordId 弹出单词详情窗口
    // 参数：wordId — 单词 ID
    // 行为：查询单词信息，创建 WordDetailDialog 并显示
    void showWordDetail(int wordId);

    // ========== 成员变量 ==========

    Ui::MainWindow *ui;              // Qt Designer 生成的界面对象，包含所有 UI 控件
    int m_currentPage;               // 当前页码，从 1 开始
    int m_pageSize;                  // 每页显示的单词数量（默认 10）
    QString m_searchKeyword;         // 当前搜索关键词（为空时显示全部单词）
    User m_currentUser;              // 当前登录用户信息（含 ID、用户名、角色）
    FlowLayout *m_cardFlowLayout;    // 流式布局指针，用于卡片视图的自动排列
    ViewMode m_viewMode;             // 当前视图模式（表格视图 or 闪卡视图）
    QButtonGroup *m_navGroup;        // 左侧导航按钮分组，实现互斥选中
    QTableWidget *m_wordsTable;      // 生词本页面的表格控件指针
};

#endif // MAINWINDOW_H