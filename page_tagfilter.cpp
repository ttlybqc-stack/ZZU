#include "page_tagfilter.h"
#include "worddetaildialog.h"
#include "flowlayout.h"
#include <QVBoxLayout>
#include <QHeaderView>

PageTagFilter::PageTagFilter(int userId, const QString &apiKey, QWidget *parent)
    : QWidget(parent)
    , m_userId(userId)
    , m_apiKey(apiKey)
    , m_currentTag(QString())
    , m_currentPage(1)
    , m_pageSize(20)
{
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 18, 18, 14);
    layout->setSpacing(12);

    // ===== 标题 =====
    QLabel *title = new QLabel("单词筛选");
    title->setStyleSheet("font-size: 20px; font-weight: 700; color: #1f2937;");
    layout->addWidget(title);

    QLabel *tip = new QLabel("按词库分类筛选单词，点击单词行查看详情。");
    tip->setStyleSheet("font-size: 13px; color: #6b7280;");
    layout->addWidget(tip);

    // ===== 等级筛选按钮组（流式布局，自动换行） =====
    FlowLayout *tagLayout = new FlowLayout(nullptr, 0, 8, 8);
    m_tagGroup = new QButtonGroup(this);
    m_tagGroup->setExclusive(true);

    struct TagInfo { QString text; QString tag; };
    TagInfo tags[] = {
        {"全部", ""},
        {"四级", "四级"},
        {"六级", "六级"},
        {"考研", "考研"},
        {"雅思", "雅思"},
        {"托福", "托福"},
        {"GRE", "GRE"},
        {"GMAT", "GMAT"},
        {"SAT", "SAT"},
        {"专四", "专四"},
        {"专八", "专八"},
        {"高考", "高考"},
        {"中考", "中考"},
        {"BEC商务英语", "BEC商务英语"},
        {"人教版初中", "人教版初中"},
        {"人教版高中", "人教版高中"},
        {"人教版小学", "人教版小学"},
        {"北师大高中", "北师大高中"},
        {"外研社初中", "外研社初中"}
    };

    for (int i = 0; i < 19; ++i) {
        QPushButton *btn = new QPushButton(tags[i].text);
        btn->setCheckable(true);
        btn->setProperty("tagValue", tags[i].tag);
        btn->setStyleSheet(
            "QPushButton { background-color: #eef4ff; color: #1d4ed8; border: 1px solid #bfdbfe; "
            "border-radius: 8px; padding: 6px 16px; font-size: 13px; font-weight: 600; }"
            "QPushButton:hover { background-color: #dbeafe; }"
            "QPushButton:checked { background-color: #2563eb; color: #ffffff; border-color: #2563eb; }");
        m_tagGroup->addButton(btn, i);
        tagLayout->addWidget(btn);
    }
    m_tagGroup->button(0)->setChecked(true);
    layout->addLayout(tagLayout);

    connect(m_tagGroup, QOverload<int>::of(&QButtonGroup::idClicked),
            this, &PageTagFilter::onTagClicked);

    // ===== 表格 =====
    m_table = new QTableWidget();
    m_table->setColumnCount(4);
    m_table->setHorizontalHeaderLabels(
        QStringList() << "ID" << "英文单词" << "中文释义" << "单词等级");
    m_table->setColumnWidth(0, 70);
    m_table->setColumnWidth(1, 180);
    m_table->setColumnWidth(2, 420);
    m_table->setColumnWidth(3, 120);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setAlternatingRowColors(true);
    m_table->setShowGrid(false);
    m_table->verticalHeader()->setVisible(false);
    m_table->verticalHeader()->setDefaultSectionSize(38);
    m_table->horizontalHeader()->setFixedHeight(40);
    m_table->horizontalHeader()->setDefaultAlignment(Qt::AlignCenter);

    connect(m_table, &QTableWidget::cellClicked,
            this, &PageTagFilter::onTableCellClicked);

    layout->addWidget(m_table);

    // ===== 底部信息栏 =====
    QHBoxLayout *bottomLayout = new QHBoxLayout();

    m_totalLabel = new QLabel();
    m_totalLabel->setStyleSheet("font-size: 13px; color: #6b7280; font-weight: 600;");
    bottomLayout->addWidget(m_totalLabel);

    bottomLayout->addStretch();

    m_prevBtn = new QPushButton("上一页");
    m_prevBtn->setStyleSheet(
        "QPushButton { background-color: #eef4ff; color: #1d4ed8; border: 1px solid #bfdbfe; "
        "border-radius: 6px; padding: 5px 12px; font-size: 12px; font-weight: 600; }"
        "QPushButton:hover { background-color: #dbeafe; }"
        "QPushButton:disabled { background-color: #f1f5f9; color: #94a3b8; border: 1px solid #e2e8f0; }");
    connect(m_prevBtn, &QPushButton::clicked, this, &PageTagFilter::onPrevClicked);
    bottomLayout->addWidget(m_prevBtn);

    m_pageLabel = new QLabel();
    m_pageLabel->setStyleSheet("font-size: 13px; color: #374151; padding: 0 8px;");
    m_pageLabel->setAlignment(Qt::AlignCenter);
    bottomLayout->addWidget(m_pageLabel);

    m_nextBtn = new QPushButton("下一页");
    m_nextBtn->setStyleSheet(m_prevBtn->styleSheet());
    connect(m_nextBtn, &QPushButton::clicked, this, &PageTagFilter::onNextClicked);
    bottomLayout->addWidget(m_nextBtn);

    layout->addLayout(bottomLayout);

    // ===== 初始加载 =====
    refreshTable();
}

void PageTagFilter::onTagClicked(int index)
{
    QPushButton *btn = qobject_cast<QPushButton *>(m_tagGroup->button(index));
    if (btn) {
        m_currentTag = btn->property("tagValue").toString();
    }
    m_currentPage = 1;
    refreshTable();
}

void PageTagFilter::refreshTable()
{
    WordManager wm;
    int total = wm.getWordsByTagCount(m_currentTag);
    int offset = (m_currentPage - 1) * m_pageSize;
    QVector<Word> page = wm.getWordsByTag(m_currentTag, offset, m_pageSize);

    int totalPages = qMax(1, (total + m_pageSize - 1) / m_pageSize);
    if (m_currentPage > totalPages) m_currentPage = totalPages;
    if (m_currentPage < 1)          m_currentPage = 1;

    populateTable(page);

    m_pageLabel->setText(QString("%1 / %2 页").arg(m_currentPage).arg(totalPages));
    m_totalLabel->setText(QString("共 %1 个单词").arg(total));
    m_prevBtn->setEnabled(m_currentPage > 1);
    m_nextBtn->setEnabled(m_currentPage < totalPages);
}

void PageTagFilter::populateTable(const QVector<Word> &words)
{
    m_table->setRowCount(words.size());
    for (int i = 0; i < words.size(); ++i) {
        const Word &w = words[i];
        m_table->setItem(i, 0, new QTableWidgetItem(QString::number(w.id)));
        m_table->setItem(i, 1, new QTableWidgetItem(w.word));
        m_table->setItem(i, 2, new QTableWidgetItem(w.meaning));
        m_table->setItem(i, 3, new QTableWidgetItem(w.tag));
        m_table->item(i, 0)->setTextAlignment(Qt::AlignCenter);
        m_table->item(i, 1)->setTextAlignment(Qt::AlignCenter);
        m_table->item(i, 2)->setTextAlignment(Qt::AlignVCenter | Qt::AlignLeft);
        m_table->item(i, 3)->setTextAlignment(Qt::AlignCenter);
    }
}

void PageTagFilter::onTableCellClicked(int row, int column)
{
    Q_UNUSED(column);
    QTableWidgetItem *idItem = m_table->item(row, 0);
    if (!idItem) return;

    // 构建当前页所有单词 ID 的列表，传入选中的位置
    QVector<int> wordIds;
    int rowCount = m_table->rowCount();
    for (int i = 0; i < rowCount; ++i) {
        QTableWidgetItem *item = m_table->item(i, 0);
        if (item) wordIds.append(item->text().toInt());
    }

    WordDetailDialog dlg(wordIds, row, m_userId, m_apiKey, this);
    dlg.exec();
}

void PageTagFilter::onPrevClicked()
{
    if (m_currentPage > 1) {
        --m_currentPage;
        refreshTable();
    }
}

void PageTagFilter::onNextClicked()
{
    ++m_currentPage;
    refreshTable();
}