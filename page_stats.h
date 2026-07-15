#ifndef PAGE_STATS_H
#define PAGE_STATS_H

#include <QWidget>

namespace Ui {
class PageStats;
}

class PageStats : public QWidget
{
    Q_OBJECT

public:
    explicit PageStats(QWidget *parent = nullptr);
    ~PageStats();

private:
    Ui::PageStats *ui;
};

#endif // PAGE_STATS_H