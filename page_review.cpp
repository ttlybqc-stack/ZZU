#include "page_review.h"
#include "ui_page_review.h"
#include "usermanager.h"
#include "worddetaildialog.h"
#include "reviewdialog.h"
#include <QVBoxLayout>
#include <QHeaderView>
#include <QMessageBox>

PageReview::PageReview(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::PageReview),
    m_userId(-1)
{
    ui->setupUi(this);

    // 表格配置
    ui->reviewTable->setColumnCount(5);
    ui->reviewTable->setHorizontalHeaderLabels({"单词ID", "英文单词", "中文释义", "不认识次数", "不认识时间"});
    ui->reviewTable->verticalHeader()->setVisible(false);
    ui->reviewTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->reviewTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->reviewTable->setShowGrid(false);
    ui->reviewTable->horizontalHeader()->setFixedHeight(40);
    ui->reviewTable->horizontalHeader()->setDefaultAlignment(Qt::AlignCenter);

    ui->reviewTable->setColumnWidth(0, 80);
    ui->reviewTable->setColumnWidth(1, 150);
    ui->reviewTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    ui->reviewTable->setColumnWidth(3, 100);
    ui->reviewTable->setColumnWidth(4, 130);

    // 让表格占满剩余空间
    QVBoxLayout *mainLayout = qobject_cast<QVBoxLayout*>(layout());
    if (mainLayout) {
        mainLayout->setStretchFactor(ui->reviewTable, 1);
    }

    // 信号绑定
    connect(ui->reviewTable, &QTableWidget::cellClicked, this, &PageReview::onReviewTableCellClicked);

    connect(ui->startReviewBtn, &QPushButton::clicked, [this]() {
        UserManager userManager;
        QVector<UserManager::UnknownWord> unknownWords = userManager.getUnknownWords(m_userId);
        if (unknownWords.isEmpty()) {
            QMessageBox::information(this, "提示", "暂无需要复习的单词，请先在单词详情中标记不认识的单词");
            return;
        }

        ReviewDialog *dialog = new ReviewDialog(m_userId, this);
        connect(dialog, &ReviewDialog::finished, [this]() {
            refreshReviewPage();
        });
        dialog->exec();
    });
}

PageReview::~PageReview()
{
    delete ui;
}

void PageReview::setUserId(int userId)
{
    m_userId = userId;
    refreshReviewPage();
}

void PageReview::refreshReviewPage()
{
    if (m_userId <= 0) {
        return;
    }

    ui->reviewTable->setRowCount(0);

    UserManager userManager;
    QVector<UserManager::UnknownWord> unknownWords = userManager.getUnknownWords(m_userId);

    for (const auto &uw : unknownWords) {
        int row = ui->reviewTable->rowCount();
        ui->reviewTable->insertRow(row);

        QTableWidgetItem *idItem = new QTableWidgetItem(QString::number(uw.id));
        idItem->setTextAlignment(Qt::AlignCenter);
        ui->reviewTable->setItem(row, 0, idItem);

        QTableWidgetItem *wordItem = new QTableWidgetItem(uw.word);
        ui->reviewTable->setItem(row, 1, wordItem);

        QTableWidgetItem *meaningItem = new QTableWidgetItem(uw.meaning);
        ui->reviewTable->setItem(row, 2, meaningItem);

        QTableWidgetItem *countItem = new QTableWidgetItem(QString::number(uw.unknownCount));
        countItem->setTextAlignment(Qt::AlignCenter);
        ui->reviewTable->setItem(row, 3, countItem);

        QTableWidgetItem *timeItem = new QTableWidgetItem(uw.lastUnknownDate);
        timeItem->setTextAlignment(Qt::AlignCenter);
        ui->reviewTable->setItem(row, 4, timeItem);

        ui->reviewTable->setRowHeight(row, 40);
    }
}

void PageReview::onReviewTableCellClicked(int row, int column)
{
    Q_UNUSED(column);

    QTableWidgetItem *idItem = ui->reviewTable->item(row, 0);

    if (!idItem) {
        return;
    }

    // 构建当前列表中所有单词 ID 的列表，传入选中的位置
    QVector<int> wordIds;
    int rowCount = ui->reviewTable->rowCount();
    for (int i = 0; i < rowCount; ++i) {
        QTableWidgetItem *item = ui->reviewTable->item(i, 0);
        if (item) wordIds.append(item->text().toInt());
    }

    WordDetailDialog *dialog = new WordDetailDialog(wordIds, row, m_userId, QString(), this);
    dialog->exec();
}
