#ifndef PAGE_WORDS_H
#define PAGE_WORDS_H

#include <QWidget>
#include <QTableWidget>
#include <QButtonGroup>
#include "wordmanager.h"

class QLineEdit;
class QLabel;

class PageWords : public QWidget
{
    Q_OBJECT
public:
    explicit PageWords(int userId, const QString &apiKey, QWidget *parent = nullptr);
    void refreshWordsPage();  // 刷新显示

private slots:
    void onWordsTableCellClicked(int row, int column);
    void onFilterChanged();

private:
    QLineEdit *m_searchEdit = nullptr;
    QButtonGroup *m_levelGroup = nullptr;
    QLabel *m_countLabel = nullptr;
    QTableWidget *m_wordsTable = nullptr;
    int m_userId = 0;
    QString m_apiKey;
};

#endif
