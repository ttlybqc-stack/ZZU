#include "page_words.h"
#include "usermanager.h"
#include "worddetaildialog.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QPushButton>
#include <QLabel>
#include <QLineEdit>
#include <QButtonGroup>
#include <QSettings>

PageWords::PageWords(int userId, const QString &apiKey, QWidget *parent)
    : QWidget(parent)
    , m_userId(userId)
    , m_apiKey(apiKey)
{
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 18, 18, 14);
    layout->setSpacing(12);

    // 标题
    QLabel *title = new QLabel("生词本");
    title->setStyleSheet("font-size: 20px; font-weight: 700; color: #1f2937;");
    layout->addWidget(title);

    QLabel *tip = new QLabel("搜索或筛选后单击单词行查看详情，点「取消收藏」移除生词。");
    tip->setStyleSheet("font-size: 13px; color: #6b7280;");
    layout->addWidget(tip);

    // ===== 搜索 + 等级筛选工具栏（单击即筛选，无需下拉/确认）=====
    auto *toolbar = new QHBoxLayout();
    toolbar->setSpacing(10);

    m_searchEdit = new QLineEdit();
    m_searchEdit->setPlaceholderText("搜索单词或释义…");
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->setMinimumWidth(200);
    m_searchEdit->setStyleSheet(
        "QLineEdit { border:1px solid #cbd5e1; border-radius:8px; padding:6px 10px; font-size:13px; "
        "background:#ffffff; }"
        "QLineEdit:focus { border-color:#185fa5; }");
    connect(m_searchEdit, &QLineEdit::textChanged, this, &PageWords::onFilterChanged);
    toolbar->addWidget(m_searchEdit);

    auto *levelLabel = new QLabel("等级");
    levelLabel->setStyleSheet("font-size: 13px; color: #475569; font-weight: 600;");
    toolbar->addWidget(levelLabel);

    m_levelGroup = new QButtonGroup(this);
    m_levelGroup->setExclusive(true);
    QStringList levels;
    levels << "全部";
    for (const QString &t : WordManager().getDistinctTags()) {
        if (!t.isEmpty()) levels << t;
    }
    const QString segStyle =
        "QPushButton { background:#f1f5f9; color:#475569; border:1px solid #cbd5e1; "
        "border-radius:8px; padding:6px 14px; font-size:13px; }"
        "QPushButton:checked { background:#185fa5; color:#ffffff; border:1px solid #185fa5; }";
    for (int i = 0; i < levels.size(); ++i) {
        auto *b = new QPushButton(levels[i]);
        b->setCheckable(true);
        b->setStyleSheet(segStyle);
        m_levelGroup->addButton(b, i);
        toolbar->addWidget(b);
    }
    connect(m_levelGroup, QOverload<int>::of(&QButtonGroup::idClicked),
            this, &PageWords::onFilterChanged);

    // 恢复上次等级筛选
    QSettings s("ZhengXiaoAn", "SmartVocab");
    QString saved = s.value("wordsLevel", "全部").toString();
    bool found = false;
    for (int i = 0; i < m_levelGroup->buttons().size(); ++i) {
        if (m_levelGroup->button(i)->text() == saved) {
            m_levelGroup->button(i)->setChecked(true);
            found = true;
            break;
        }
    }
    if (!found) m_levelGroup->button(0)->setChecked(true);

    m_countLabel = new QLabel();
    m_countLabel->setStyleSheet("font-size: 13px; color: #6b7280;");
    toolbar->addStretch(1);
    toolbar->addWidget(m_countLabel);

    layout->addLayout(toolbar);

    // 创建表格
    m_wordsTable = new QTableWidget();
    m_wordsTable->setColumnCount(5);
    m_wordsTable->setHorizontalHeaderLabels(
        QStringList() << "ID" << "英文单词" << "音标" << "中文释义" << "操作");
    m_wordsTable->setColumnWidth(0, 60);
    m_wordsTable->setColumnWidth(1, 140);
    m_wordsTable->setColumnWidth(2, 120);
    m_wordsTable->setColumnWidth(3, 380);
    m_wordsTable->setColumnWidth(4, 100);
    m_wordsTable->horizontalHeader()->setStretchLastSection(false);
    m_wordsTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_wordsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_wordsTable->setAlternatingRowColors(true);
    m_wordsTable->setShowGrid(false);
    m_wordsTable->verticalHeader()->setVisible(false);
    m_wordsTable->verticalHeader()->setDefaultSectionSize(38);
    m_wordsTable->horizontalHeader()->setFixedHeight(40);
    m_wordsTable->horizontalHeader()->setDefaultAlignment(Qt::AlignCenter);

    connect(m_wordsTable, &QTableWidget::cellClicked,
            this, &PageWords::onWordsTableCellClicked);

    layout->addWidget(m_wordsTable);
}

void PageWords::refreshWordsPage()
{
    // 取收藏单词并按搜索词 + 等级筛选
    UserManager um;
    QVector<Word> favorites = um.getFavoriteWords(m_userId);

    QString kw = m_searchEdit ? m_searchEdit->text().trimmed().toLower() : QString();
    int li = m_levelGroup ? m_levelGroup->checkedId() : 0;
    if (li < 0) li = 0;
    QString lvl = m_levelGroup->button(li)->text();

    m_wordsTable->setRowCount(0);
    int shown = 0;
    for (const Word &w : favorites) {
        if (!kw.isEmpty() &&
            !(w.word.toLower().contains(kw) || w.meaning.toLower().contains(kw)))
            continue;
        if (lvl != "全部" && w.tag != lvl)
            continue;

        int row = m_wordsTable->rowCount();
        m_wordsTable->insertRow(row);
        m_wordsTable->setItem(row, 0, new QTableWidgetItem(QString::number(w.id)));
        m_wordsTable->setItem(row, 1, new QTableWidgetItem(w.word));
        m_wordsTable->setItem(row, 2, new QTableWidgetItem(w.phonetic.isEmpty() ? "-" : w.phonetic));
        m_wordsTable->setItem(row, 3, new QTableWidgetItem(w.meaning));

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
        m_wordsTable->setCellWidget(row, 4, removeBtn);

        m_wordsTable->item(row, 0)->setTextAlignment(Qt::AlignCenter);
        m_wordsTable->item(row, 1)->setTextAlignment(Qt::AlignCenter);
        m_wordsTable->item(row, 2)->setTextAlignment(Qt::AlignCenter);
        m_wordsTable->item(row, 3)->setTextAlignment(Qt::AlignVCenter | Qt::AlignLeft);
        ++shown;
    }

    if (m_countLabel)
        m_countLabel->setText(QString("共 %1 个生词").arg(shown));
}

void PageWords::onFilterChanged()
{
    // 记忆等级筛选
    if (m_levelGroup) {
        int li = m_levelGroup->checkedId();
        if (li >= 0)
            QSettings("ZhengXiaoAn", "SmartVocab")
                .setValue("wordsLevel", m_levelGroup->button(li)->text());
    }
    refreshWordsPage();
}

void PageWords::onWordsTableCellClicked(int row, int column)
{
    if (column == 4) return;

    QTableWidgetItem *idItem = m_wordsTable->item(row, 0);
    if (!idItem) return;

    int id = idItem->text().toInt();
    WordDetailDialog dlg(id, m_userId, m_apiKey, 0, this);
    dlg.exec();
    refreshWordsPage();
}
