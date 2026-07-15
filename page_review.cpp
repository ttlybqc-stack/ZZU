#include "page_review.h"
#include "ui_page_review.h"
#include "usermanager.h"
#include "worddetaildialog.h"
#include "reviewdialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QPushButton>
#include <QMessageBox>

PageReview::PageReview(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::PageReview),
    m_userId(-1)
{
    ui->setupUi(this);

    QWidget *container = new QWidget(this);
    QVBoxLayout *mainLayout = new QVBoxLayout(container);
    mainLayout->setContentsMargins(24, 24, 24, 20);
    mainLayout->setSpacing(12);

    QLabel *titleLabel = new QLabel("🔄 复习巩固", this);
    titleLabel->setStyleSheet("font-size: 24px; font-weight: 700; color: #1f2937;");

    mainLayout->addWidget(titleLabel);

    QWidget *btnTableContainer = new QWidget(this);
    QVBoxLayout *btnTableLayout = new QVBoxLayout(btnTableContainer);
    btnTableLayout->setSpacing(0);

    QWidget *btnWidget = new QWidget(this);
    QHBoxLayout *btnLayout = new QHBoxLayout(btnWidget);
    btnLayout->setContentsMargins(0, 0, 0, 0);
    btnLayout->addStretch();

    QPushButton *startBtn = new QPushButton("开始复习", this);
    startBtn->setObjectName("startReviewBtn");
    startBtn->setFixedSize(120, 36);
    startBtn->setStyleSheet(
        "QPushButton#startReviewBtn {"
        "   background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #93c5fd, stop:1 #c4b5fd);"
        "   border: none;"
        "   border-radius: 8px;"
        "   color: white;"
        "   font-size: 14px;"
        "   font-weight: 600;"
        "}"
        "QPushButton#startReviewBtn:hover {"
        "   background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #60a5fa, stop:1 #a78bfa);"
        "}"
        "QPushButton#startReviewBtn:pressed {"
        "   background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #3b82f6, stop:1 #8b5cf6);"
        "}");

    connect(startBtn, &QPushButton::clicked, [this]() {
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

    btnLayout->addWidget(startBtn);
    btnWidget->setLayout(btnLayout);

    m_reviewTable = new QTableWidget(this);
    m_reviewTable->setObjectName("reviewTable");
    m_reviewTable->setColumnCount(5);
    m_reviewTable->setHorizontalHeaderLabels({"单词ID", "英文单词", "中文释义", "不认识次数", "不认识时间"});
    m_reviewTable->verticalHeader()->setVisible(false);
    m_reviewTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_reviewTable->setEditTriggers(QAbstractItemView::NoEditTriggers);

    m_reviewTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Fixed);
    m_reviewTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Fixed);
    m_reviewTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_reviewTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Fixed);
    m_reviewTable->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Fixed);

    m_reviewTable->setColumnWidth(0, 80);
    m_reviewTable->setColumnWidth(1, 150);
    m_reviewTable->setColumnWidth(3, 100);
    m_reviewTable->setColumnWidth(4, 130);

    m_reviewTable->horizontalHeader()->setObjectName("reviewHeader");

    connect(m_reviewTable, &QTableWidget::cellClicked, this, &PageReview::onReviewTableCellClicked);

    btnTableLayout->addWidget(btnWidget);
    btnTableLayout->addWidget(m_reviewTable);
    btnTableContainer->setLayout(btnTableLayout);

    mainLayout->addWidget(btnTableContainer);

    QLayout *oldLayout = layout();
    if (oldLayout) {
        delete oldLayout;
    }
    setLayout(mainLayout);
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
    if (m_userId <= 0 || !m_reviewTable) {
        return;
    }

    m_reviewTable->setRowCount(0);

    UserManager userManager;
    QVector<UserManager::UnknownWord> unknownWords = userManager.getUnknownWords(m_userId);

    for (const auto &uw : unknownWords) {
        int row = m_reviewTable->rowCount();
        m_reviewTable->insertRow(row);

        QTableWidgetItem *idItem = new QTableWidgetItem(QString::number(uw.id));
        idItem->setTextAlignment(Qt::AlignCenter);
        m_reviewTable->setItem(row, 0, idItem);

        QTableWidgetItem *wordItem = new QTableWidgetItem(uw.word);
        m_reviewTable->setItem(row, 1, wordItem);

        QTableWidgetItem *meaningItem = new QTableWidgetItem(uw.meaning);
        m_reviewTable->setItem(row, 2, meaningItem);

        QTableWidgetItem *countItem = new QTableWidgetItem(QString::number(uw.unknownCount));
        countItem->setTextAlignment(Qt::AlignCenter);
        m_reviewTable->setItem(row, 3, countItem);

        QTableWidgetItem *timeItem = new QTableWidgetItem(uw.lastUnknownDate);
        timeItem->setTextAlignment(Qt::AlignCenter);
        m_reviewTable->setItem(row, 4, timeItem);

        m_reviewTable->setRowHeight(row, 40);
    }
}

void PageReview::onReviewTableCellClicked(int row, int column)
{
    Q_UNUSED(column);

    QTableWidgetItem *idItem = m_reviewTable->item(row, 0);
    QTableWidgetItem *wordItem = m_reviewTable->item(row, 1);
    QTableWidgetItem *meaningItem = m_reviewTable->item(row, 2);

    if (!idItem || !wordItem || !meaningItem) {
        return;
    }

    int wordId = idItem->text().toInt();
    QString word = wordItem->text();
    QString meaning = meaningItem->text();

    WordDetailDialog *dialog = new WordDetailDialog(wordId, m_userId, QString(), this);
    dialog->exec();
}