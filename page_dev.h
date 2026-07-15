#ifndef PAGE_DEV_H
#define PAGE_DEV_H

#include <QWidget>

QT_BEGIN_NAMESPACE
namespace Ui {
class PageDev1;
class PageDev2;
class PageDev3;
class PageDev4;
}
QT_END_NAMESPACE

class PageDev1 : public QWidget {
    Q_OBJECT
public:
    explicit PageDev1(QWidget *parent = nullptr);
    ~PageDev1() override;
private:
    Ui::PageDev1 *ui;
};

class PageDev2 : public QWidget {
    Q_OBJECT
public:
    explicit PageDev2(QWidget *parent = nullptr);
    ~PageDev2() override;
private:
    Ui::PageDev2 *ui;
};

class PageDev3 : public QWidget {
    Q_OBJECT
public:
    explicit PageDev3(QWidget *parent = nullptr);
    ~PageDev3() override;
private:
    Ui::PageDev3 *ui;
};

class PageDev4 : public QWidget {
    Q_OBJECT
public:
    explicit PageDev4(QWidget *parent = nullptr);
    ~PageDev4() override;
private:
    Ui::PageDev4 *ui;
};

#endif // PAGE_DEV_H
