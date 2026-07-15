#ifndef PAGEREVIEW_H
#define PAGEREVIEW_H

#include <QWidget>
#include <QTableWidget>
#include <QLabel>

namespace Ui {
class PageReview;
}

class PageReview : public QWidget
{
    Q_OBJECT

public:
    explicit PageReview(QWidget *parent = nullptr);
    ~PageReview();

    void setUserId(int userId);
    void refreshReviewPage();

private slots:
    void onReviewTableCellClicked(int row, int column);

private:
    Ui::PageReview *ui;
    int m_userId;
    QTableWidget *m_reviewTable;
};

#endif // PAGEREVIEW_H