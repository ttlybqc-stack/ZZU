#ifndef PAGE_HOME_H
#define PAGE_HOME_H

#include <QWidget>
#include <QButtonGroup>
#include <QTableWidget>
#include "databasemanager.h"
#include "wordmanager.h"

// 前向声明
class FlowLayout;

QT_BEGIN_NAMESPACE
namespace Ui {
class PageHome;
}
QT_END_NAMESPACE

// 视图模式枚举
enum class ViewMode {
    Table,  // 表格视图
    Card    // 闪卡视图
};

class PageHome : public QWidget
{
    Q_OBJECT
public:
    explicit PageHome(int userId, const QString &userRole, const QString &apiKey, QWidget *parent = nullptr);
    ~PageHome() override;

    // 刷新首页所有数据
    void refreshAll();
    // 获取当前 API Key
    QString getApiKey() const;

protected:
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void onSearchTextChanged(const QString &text);
    void onPrevClicked();
    void onNextClicked();
    void onPageSizeChanged(int index);
    void onJumpToPage();
    void onCheckInClicked();
    void onTableCellClicked(int row, int column);
    void onImportWordsClicked();
    void onToggleView();
    void onCardDoubleClicked(int wordId);
    void onResetPasswordClicked();
    void onCategoryChanged(int index);

private:
    void populateTable(const QVector<Word> &words);
    void populateCards(const QVector<Word> &words);
    void refreshTable();
    void refreshCheckinCount();
    void refreshStudyStats();
    void updateDateCard();
    void showWordDetail(int wordId);
    void initCategoryCombo();

    Ui::PageHome *ui;
    WordManager m_wm;            // 持久的 WordManager，保持标签状态
    QVector<Word> m_currentPageWords;  // 当前页单词列表（用于弹窗导航）
    int m_currentPage;
    int m_pageSize;
    QString m_searchKeyword;
    int m_userId;
    QString m_userRole;
    FlowLayout *m_cardFlowLayout;
    ViewMode m_viewMode;
};

#endif
