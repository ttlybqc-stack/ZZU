#ifndef PAGE_WORDS_H
#define PAGE_WORDS_H

#include <QWidget>
#include <QTableWidget>
#include "wordmanager.h"

class PageWords : public QWidget
{
    Q_OBJECT
public:
    explicit PageWords(int userId, const QString &apiKey, QWidget *parent = nullptr);
    void refreshWordsPage();  // 刷新显示

private slots:
    void onWordsTableCellClicked(int row, int column);

private:
    QTableWidget *m_wordsTable;
    int m_userId;
    QString m_apiKey;
};

#endif
