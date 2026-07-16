#include "page_words.h"
#include "usermanager.h"
#include "worddetaildialog.h"
#include <QVBoxLayout>
#include <QHeaderView>
#include <QPushButton>
#include <QLabel>

PageWords::PageWords(int userId, const QString &apiKey, QWidget *parent)
    : QWidget(parent)
    , m_userId(userId)
    , m_apiKey(apiKey)
{
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 18, 18, 14);
    layout->setSpacing(12);

    // 标题
    QLabel *title = new QLabel("收藏词书");
    title->setStyleSheet("font-size: 20px; font-weight: 700; color: #1f2937;");
    layout->addWidget(title);

    QLabel *tip = new QLabel("点击单词行查看详情，点击「取消收藏」移除单词。");
    tip->setStyleSheet("font-size: 13px; color: #6b7280;");
    layout->addWidget(tip);

    // 创建表格
    m_wordsTable = new QTableWidget();
    m_wordsTable->setObjectName("wordsTable");
    m_wordsTable->setColumnCount(5);
    m_wordsTable->setHorizontalHeaderLabels(
        QStringList() << "ID" << "英文单词" << "音标" << "中文释义" << "操作");
    m_wordsTable->setColumnWidth(0, 60);
    m_wordsTable->setColumnWidth(1, 140);
    m_wordsTable->setColumnWidth(2, 120);
    m_wordsTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_wordsTable->setColumnWidth(4, 100);
    m_wordsTable->horizontalHeader()->setStretchLastSection(false);
    m_wordsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_wordsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_wordsTable->setAlternatingRowColors(true);
    m_wordsTable->setShowGrid(false);
    m_wordsTable->verticalHeader()->setVisible(false);
    m_wordsTable->verticalHeader()->setDefaultSectionSize(38);
    m_wordsTable->horizontalHeader()->setObjectName("wordsHeader");
    m_wordsTable->horizontalHeader()->setFixedHeight(40);
    m_wordsTable->horizontalHeader()->setDefaultAlignment(Qt::AlignCenter);

    connect(m_wordsTable, &QTableWidget::cellClicked,
            this, &PageWords::onWordsTableCellClicked);

    layout->addWidget(m_wordsTable);
}

void PageWords::refreshWordsPage()
{
    if (!m_wordsTable) return;
    m_wordsTable->setRowCount(0);

    UserManager um;
    QVector<Word> favorites = um.getFavoriteWords(m_userId);

    for (int i = 0; i < favorites.size(); ++i) {
        const Word &w = favorites[i];
        m_wordsTable->insertRow(i);

        m_wordsTable->setItem(i, 0, new QTableWidgetItem(QString::number(w.id)));
        m_wordsTable->setItem(i, 1, new QTableWidgetItem(w.word));
        m_wordsTable->setItem(i, 2, new QTableWidgetItem(w.phonetic.isEmpty() ? "-" : w.phonetic));
        m_wordsTable->setItem(i, 3, new QTableWidgetItem(w.meaning));

        // 创建"取消收藏"按钮
        QPushButton *removeBtn = new QPushButton("取消收藏");
        removeBtn->setStyleSheet(
            "QPushButton { background-color: #fee2e2; color: #dc2626; border-radius: 6px; "
            "padding: 4px 10px; font-size: 12px; font-weight: 600; }"
            "QPushButton:hover { background-color: #fecaca; }");

        connect(removeBtn, &QPushButton::clicked, this, [this, w]() {
            UserManager um2;
            um2.removeFavorite(m_userId, w.id);
            refreshWordsPage();
        });

        m_wordsTable->setCellWidget(i, 4, removeBtn);

        m_wordsTable->item(i, 0)->setTextAlignment(Qt::AlignCenter);
        m_wordsTable->item(i, 1)->setTextAlignment(Qt::AlignCenter);
        m_wordsTable->item(i, 2)->setTextAlignment(Qt::AlignCenter);
        m_wordsTable->item(i, 3)->setTextAlignment(Qt::AlignCenter);
    }
}

void PageWords::onWordsTableCellClicked(int row, int column)
{
    if (column == 4) return;

    QTableWidgetItem *idItem = m_wordsTable->item(row, 0);
    if (!idItem) return;

    // 构建当前列表中所有单词 ID 的列表，传入选中的位置
    QVector<int> wordIds;
    int rowCount = m_wordsTable->rowCount();
    for (int i = 0; i < rowCount; ++i) {
        QTableWidgetItem *item = m_wordsTable->item(i, 0);
        if (item) wordIds.append(item->text().toInt());
    }

    WordDetailDialog dlg(wordIds, row, m_userId, m_apiKey, this);
    dlg.exec();
    refreshWordsPage();
}
