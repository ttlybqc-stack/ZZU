#include "page_review.h"
#include "./ui_page_review.h"
#include "worddetaildialog.h"
#include "usermanager.h"
#include <QMessageBox>

PageReview::PageReview(int userId, const QString &apiKey, QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::PageReview)
    , m_userId(userId)
    , m_apiKey(apiKey)
{
    ui->setupUi(this);

    connect(ui->startReviewBtn, &QPushButton::clicked,
            this, &PageReview::onStartReview);
}

PageReview::~PageReview()
{
    delete ui;
}

void PageReview::onStartReview()
{
    QMessageBox::information(this, "提示", "复习功能开发中，敬请期待！");
}

void PageReview::onWordClicked(int wordId)
{
    WordDetailDialog dlg(wordId, m_userId, m_apiKey, 1, this);
    dlg.exec();
}
