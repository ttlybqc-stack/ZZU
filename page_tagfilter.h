#ifndef PAGE_TAGFILTER_H
#define PAGE_TAGFILTER_H

#include <QWidget>
#include <QTableWidget>
#include <QPushButton>
#include <QButtonGroup>
#include <QLabel>
#include "wordmanager.h"

class PageTagFilter : public QWidget
{
    Q_OBJECT
public:
    explicit PageTagFilter(int userId, const QString &apiKey, QWidget *parent = nullptr);

private slots:
    void onTagClicked(int index);
    void onTableCellClicked(int row, int column);
    void onPrevClicked();
    void onNextClicked();

private:
    void refreshTable();
    void populateTable(const QVector<Word> &words);

    int m_userId;
    QString m_apiKey;
    QString m_currentTag;   // 当前选中的标签，空字符串表示全部
    int m_currentPage;
    int m_pageSize;

    QTableWidget *m_table;
    QButtonGroup *m_tagGroup;
    QPushButton *m_prevBtn;
    QPushButton *m_nextBtn;
    QLabel *m_pageLabel;
    QLabel *m_totalLabel;
};

#endif // PAGE_TAGFILTER_H