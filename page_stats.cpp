#include "page_stats.h"
#include "./ui_page_stats.h"

PageStats::PageStats(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::PageStats)
{
    ui->setupUi(this);
}

PageStats::~PageStats()
{
    delete ui;
}