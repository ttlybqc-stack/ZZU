#ifndef PAGE_STATS_H
#define PAGE_STATS_H

#include <QWidget>

QT_BEGIN_NAMESPACE
namespace Ui {
class PageStats;
}
QT_END_NAMESPACE

class PageStats : public QWidget
{
    Q_OBJECT

public:
    explicit PageStats(int userId, QWidget *parent = nullptr);
    ~PageStats() override;

    void refresh();

private:
    Ui::PageStats *ui;
    int m_userId;
};

#endif // PAGE_STATS_H
