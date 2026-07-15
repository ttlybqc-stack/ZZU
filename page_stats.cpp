#include "page_stats.h"
#include "./ui_page_stats.h"
#include "wordmanager.h"
#include "usermanager.h"

PageStats::PageStats(int userId, QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::PageStats)
    , m_userId(userId)
{
    ui->setupUi(this);
    refresh();
}

PageStats::~PageStats()
{
    delete ui;
}

void PageStats::refresh()
{
    WordManager wm;
    UserManager um;

    int totalWords = wm.getWordCount();
    int learnedWords = um.getKnownCount(m_userId);
    int checkinCount = wm.getCheckinCount(m_userId);
    int favoritesCount = um.getFavoriteWords(m_userId).size();

    ui->totalWordsValue->setText(QString::number(totalWords));
    ui->learnedValue->setText(QString::number(learnedWords));
    ui->checkinValue->setText(QString::number(checkinCount));
    ui->favoritesValue->setText(QString::number(favoritesCount));
}
