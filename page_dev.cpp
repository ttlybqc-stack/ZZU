#include "page_dev.h"
#include "./ui_page_dev1.h"
#include "./ui_page_dev2.h"
#include "./ui_page_dev3.h"
#include "./ui_page_dev4.h"

PageDev1::PageDev1(QWidget *parent) : QWidget(parent), ui(new Ui::PageDev1) {
    ui->setupUi(this);
}

PageDev1::~PageDev1() { delete ui; }

PageDev2::PageDev2(QWidget *parent) : QWidget(parent), ui(new Ui::PageDev2) {
    ui->setupUi(this);
}

PageDev2::~PageDev2() { delete ui; }

PageDev3::PageDev3(QWidget *parent) : QWidget(parent), ui(new Ui::PageDev3) {
    ui->setupUi(this);
}

PageDev3::~PageDev3() { delete ui; }

PageDev4::PageDev4(QWidget *parent) : QWidget(parent), ui(new Ui::PageDev4) {
    ui->setupUi(this);
}

PageDev4::~PageDev4() { delete ui; }
