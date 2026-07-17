// ===================================================================
// page_home.h — 首页（主页面）头文件
// 功能概述：
//   1. 展示词库单词列表，支持表格/闪卡双视图切换
//   2. 支持搜索（实时过滤）、分页浏览、页码跳转、每页条数切换
//   3. 每日签到打卡功能
//   4. 学习统计刷新（今日学习数、已掌握数、总词数）
//   5. 日期卡片显示（当前日期/星期）
//   6. 词库分类筛选（按标签过滤）
//   7. 管理员专用：重置其他用户密码
//   8. DeepSeek API Key 配置
// ===================================================================
#ifndef PAGE_HOME_H
#define PAGE_HOME_H

#include <QWidget>
#include <QButtonGroup>
#include <QTableWidget>
#include "databasemanager.h"
#include "wordmanager.h"

// 前向声明 FlowLayout（流式布局，用于卡片视图）
class FlowLayout;

QT_BEGIN_NAMESPACE
namespace Ui {
class PageHome;  // Qt Designer 生成的 UI 类
}
QT_END_NAMESPACE

// 视图模式枚举：控制单词列表以表格还是卡片形式展示
enum class ViewMode {
    Table,  // 表格视图 — 传统行列式展示
    Card    // 闪卡视图 — FlashCard 流式布局展示
};

// PageHome — 应用首页（主页面）
// 集成了单词浏览、搜索、签到、统计、管理员功能
class PageHome : public QWidget
{
    Q_OBJECT
public:
    // 构造函数
    // @param userId   当前登录用户的 ID
    // @param userRole 用户角色（"admin" 或 "student"）
    // @param apiKey   DeepSeek API Key（可为空）
    // @param parent   父窗口
    explicit PageHome(int userId, const QString &userRole, const QString &apiKey, QWidget *parent = nullptr);

    ~PageHome() override;

    // ===== 公共接口 =====
    void refreshAll();                // 刷新首页全部数据（表格、签到、统计、日期）
    QString getApiKey() const;        // 获取当前配置的 API Key

protected:
    // 窗口尺寸变化时重新按比例分配表格列宽
    void resizeEvent(QResizeEvent *event) override;

private slots:
    // ===== 搜索与分页 =====
    void onSearchTextChanged(const QString &text); // 搜索文本框内容变化 → 实时过滤
    void onPrevClicked();                          // 上一页
    void onNextClicked();                          // 下一页
    void onPageSizeChanged(int index);             // 切换每页条数（10/20/50）
    void onJumpToPage();                           // 输入页码直接跳转

    // ===== 签到 =====
    void onCheckInClicked();                       // 每日签到打卡

    // ===== 表格/卡片交互 =====
    void onTableCellClicked(int row, int column);  // 表格行点击 → 打开单词详情弹窗
    void onCardDoubleClicked(int wordId);          // 卡片双击 → 打开单词详情弹窗

    // ===== 视图切换 =====
    void onToggleView();                           // 表格视图 ↔ 卡片视图切换

    // ===== 导入 =====
    void onImportWordsClicked();                   // 导入 JSON/TXT 词库文件

    // ===== 管理员功能 =====
    void onResetPasswordClicked();                 // 管理员重置某用户密码

    // ===== 词库分类 =====
    void onCategoryChanged(int index);             // 切换词库分类下拉框

private:
    // ===== 数据加载 =====
    void populateTable(const QVector<Word> &words);   // 将单词数据填充到 QTableWidget
    void populateCards(const QVector<Word> &words);   // 将单词数据生成为 FlashCard 卡片
    void refreshTable();                              // 根据当前搜索/分页重新加载表格或卡片
    void refreshCheckinCount();                       // 刷新「累计打卡」天数显示
    void refreshStudyStats();                         // 刷新学习统计（今日/已掌握）
    void updateDateCard();                            // 更新日期卡片（日期/星期/年月日）

    // ===== 弹窗 =====
    void showWordDetail(int wordId);                  // 打开指定单词的详细信息弹窗

    // ===== 初始化 =====
    void initCategoryCombo();                         // 初始化词库分类下拉框（从数据库获取标签）

    // ===== 成员变量 =====
    Ui::PageHome *ui;                                // UI 对象（由 .ui 文件自动生成）
    WordManager m_wm;                                // 持久的 WordManager 实例，保持标签筛选状态
    QVector<Word> m_currentPageWords;                // 当前页的单词列表（用于弹窗左右翻页导航）
    int m_currentPage;                               // 当前页码（从 1 开始）
    int m_pageSize;                                  // 每页显示条数（默认 10）
    QString m_searchKeyword;                         // 当前搜索关键词（空串 = 显示全部）
    int m_userId;                                    // 当前登录用户 ID
    QString m_userRole;                              // 用户角色（"admin" / "student"）
    FlowLayout *m_cardFlowLayout;                    // 卡片视图使用的流式布局管理器
    ViewMode m_viewMode;                             // 当前视图模式
};

#endif // PAGE_HOME_H
