#ifndef PAGE_REVIEW_H
#define PAGE_REVIEW_H

#include <QWidget>
#include "wordmanager.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class PageReview;
}
QT_END_NAMESPACE

class PageReview : public QWidget
{
    Q_OBJECT

public:
    explicit PageReview(int userId, const QString &apiKey, QWidget *parent = nullptr);
    ~PageReview() override;

private slots:
    void onStartReview();
    void onWordClicked(int wordId);

private:
    Ui::PageReview *ui;
    int m_userId;
    QString m_apiKey;
};

#endif // PAGE_REVIEW_H
