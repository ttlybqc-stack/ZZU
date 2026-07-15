#ifndef PAGE_DEV_H
#define PAGE_DEV_H

#include <QWidget>

class PageDev : public QWidget
{
    Q_OBJECT

public:
    explicit PageDev(const QString &title, QWidget *parent = nullptr);

private:
    QString m_title;
};

#endif // PAGE_DEV_H