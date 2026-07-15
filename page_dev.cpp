#include "page_dev.h"
#include "./ui_page_dev1.h"
#include "./ui_page_dev2.h"
#include "./ui_page_dev3.h"
#include "sentencemanager.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSplitter>
#include <QScrollArea>
#include <QListWidget>
#include <QLabel>
#include <QPushButton>
#include <QButtonGroup>
#include <QFrame>
#include <QSettings>
#include <QStringList>
#include <algorithm>

// ============================ 待开发功能 1~3（占位） ============================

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

// ============================ 待开发功能 4：长难句精读 ============================

PageDev4::PageDev4(QWidget *parent) : QWidget(parent)
{
    // ===== 根布局 =====
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 24, 24, 20);
    rootLayout->setSpacing(14);

    // ===== 标题 =====
    auto *title = new QLabel("📜 长难句精读");
    title->setStyleSheet("font-size: 24px; font-weight: 700; color: #1f2937;");
    auto *sub = new QLabel("从历年真题中抽取结构复杂的英文长句，逐句拆解翻译与语法，积累句型而不是死记单词。");
    sub->setStyleSheet("font-size: 13px; color: #6b7280;");
    rootLayout->addWidget(title);
    rootLayout->addWidget(sub);

    // ===== 筛选 / 排序工具栏（整合为分段按钮 + 排序开关，单击即生效）=====
    auto *toolbar = new QHBoxLayout();
    toolbar->setSpacing(10);

    auto *filterLabel = new QLabel("筛选");
    filterLabel->setStyleSheet("font-size: 13px; color: #475569; font-weight: 600;");
    toolbar->addWidget(filterLabel);

    m_filterGroup = new QButtonGroup(this);
    m_filterGroup->setExclusive(true);
    QStringList filters = {"全部考试", "CET-4", "CET-6", "考研"};
    const QString segStyle =
        "QPushButton { background:#f1f5f9; color:#475569; border:1px solid #cbd5e1; "
        "border-radius:8px; padding:6px 14px; font-size:13px; }"
        "QPushButton:checked { background:#0f6e56; color:#ffffff; border:1px solid #0f6e56; }";
    for (int i = 0; i < filters.size(); ++i) {
        auto *b = new QPushButton(filters[i]);
        b->setCheckable(true);
        b->setStyleSheet(segStyle);
        m_filterGroup->addButton(b, i);
        toolbar->addWidget(b);
    }

    auto *sortLabel = new QLabel("排序");
    sortLabel->setStyleSheet("font-size: 13px; color: #475569; font-weight: 600;");
    toolbar->addWidget(sortLabel);

    m_sortBtn = new QPushButton();
    m_sortBtn->setStyleSheet(
        "QPushButton { background:#dbeafe; color:#1e3a8a; border:1px solid #185fa5; "
        "border-radius:8px; padding:6px 14px; font-size:13px; font-weight:600; }");
    toolbar->addWidget(m_sortBtn);

    toolbar->addStretch(1);
    rootLayout->addLayout(toolbar);

    // ===== 主区域：左列表 + 右详情 =====
    auto *splitter = new QSplitter(Qt::Horizontal);

    // 左侧句子列表
    m_list = new QListWidget();
    m_list->setMinimumWidth(360);
    m_list->setStyleSheet(
        "QListWidget { background-color: #ffffff; border: 1px solid #e3e8f0; border-radius: 12px; "
        "color: #111827; font-size: 13px; padding: 6px; }"
        "QListWidget::item { padding: 12px 10px; border-bottom: 1px solid #f1f5f9; }"
        "QListWidget::item:selected { background-color: #dbeafe; color: #1e3a8a; border-radius: 6px; }"
        "QListWidget::item:hover { background-color: #eef4ff; }");
    splitter->addWidget(m_list);

    // 右侧详情面板（可滚动）
    auto *detailWidget = new QWidget();
    auto *dv = new QVBoxLayout(detailWidget);
    dv->setContentsMargins(20, 20, 20, 20);
    dv->setSpacing(14);

    m_metaLabel = new QLabel();
    m_metaLabel->setWordWrap(true);
    m_metaLabel->setStyleSheet("color: #475569; font-size: 13px; font-weight: 600;");

    m_detailEn = new QLabel();
    m_detailEn->setWordWrap(true);
    m_detailEn->setStyleSheet("font-size: 18px; font-weight: 600; color: #111827; line-height: 1.7;");

    m_detailCn = new QLabel();
    m_detailCn->setWordWrap(true);
    m_detailCn->setStyleSheet("font-size: 14px; color: #374151; line-height: 1.8;");

    auto *grammarTitle = new QLabel("🔍 语法解析");
    grammarTitle->setStyleSheet("font-size: 15px; font-weight: 700; color: #1d4ed8; margin-top: 6px;");

    m_detailGrammar = new QLabel();
    m_detailGrammar->setWordWrap(true);
    m_detailGrammar->setStyleSheet(
        "font-size: 13px; color: #374151; line-height: 1.9; background: #f8fafc; "
        "padding: 14px; border-radius: 10px; border: 1px solid #eef2f7;");

    dv->addWidget(m_metaLabel);
    dv->addWidget(m_detailEn);
    dv->addWidget(m_detailCn);
    dv->addWidget(grammarTitle);
    dv->addWidget(m_detailGrammar);
    dv->addStretch(1);

    auto *scroll = new QScrollArea();
    scroll->setWidgetResizable(true);
    scroll->setWidget(detailWidget);
    scroll->setStyleSheet(
        "QScrollArea { border: 1px solid #e3e8f0; border-radius: 12px; background: #ffffff; }");

    splitter->addWidget(scroll);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    rootLayout->addWidget(splitter, 1);

    // ===== 信号连接 =====
    connect(m_list, &QListWidget::itemClicked, this, &PageDev4::onSentenceSelected);
    connect(m_filterGroup, QOverload<int>::of(&QButtonGroup::idClicked),
            this, &PageDev4::onFilterChanged);
    connect(m_sortBtn, &QPushButton::clicked, this, [this]() {
        m_sortByYear = !m_sortByYear;   // 单击切换排序维度
        updateSortBtn();
        saveSentenceView();
        loadSentences();
    });

    // ===== 初次加载（恢复上次筛选/排序）=====
    loadSentenceView();
    loadSentences();
}

PageDev4::~PageDev4() = default;

void PageDev4::loadSentences()
{
    m_all = SentenceManager().getAllSentences();

    // 按考试类型过滤
    int fi = m_filterGroup->checkedId();
    if (fi < 0) fi = 0;
    QString filter = m_filterGroup->button(fi)->text();
    QVector<Sentence> list;
    for (const auto &s : m_all) {
        if (filter == "全部考试" || s.examType == filter) {
            list.append(s);
        }
    }

    // 排序：按词数降序（默认）或按年份降序
    bool byWords = !m_sortByYear;
    std::sort(list.begin(), list.end(), [byWords](const Sentence &a, const Sentence &b) {
        if (byWords) return a.wordCount > b.wordCount;
        return a.examYear > b.examYear;
    });

    m_list->clear();
    for (const auto &s : list) {
        auto *item = new QListWidgetItem();
        // 列表项展示：年份 + 套别 + 句中生僻词（含简要释义）
        QString rare = s.rareWord.isEmpty() ? "(未标注生僻词)" : s.rareWord;
        item->setText(QString("%1 %2 · %3").arg(s.examYear, s.examPaper, rare));
        item->setToolTip(QString("%1 %2 %3\n%4").arg(s.examYear, s.examType, s.examPaper, s.en));
        item->setData(Qt::UserRole, s.id);
        m_list->addItem(item);
    }

    if (m_list->count() > 0) {
        m_list->setCurrentRow(0);
        onSentenceSelected(m_list->item(0));
    } else {
        showPlaceholder();
    }
}

void PageDev4::onSentenceSelected(QListWidgetItem *item)
{
    if (!item) return;
    int id = item->data(Qt::UserRole).toInt();
    Sentence s = SentenceManager().getById(id);
    if (s.id == 0) {
        showPlaceholder();
        return;
    }
    showDetail(s);
}

void PageDev4::onFilterChanged(int /*index*/)
{
    saveSentenceView();
    loadSentences();
}

void PageDev4::updateSortBtn()
{
    m_sortBtn->setText(m_sortByYear ? "↓ 按年份（新→旧）" : "↓ 按词数（多→少）");
}

void PageDev4::saveSentenceView()
{
    QSettings s("ZhengXiaoAn", "SmartVocab");
    s.setValue("sentenceFilter", m_filterGroup->checkedId());
    s.setValue("sentenceSortByYear", m_sortByYear);
}

void PageDev4::loadSentenceView()
{
    QSettings s("ZhengXiaoAn", "SmartVocab");
    int f = s.value("sentenceFilter", 0).toInt();
    if (f < 0 || f >= m_filterGroup->buttons().size()) f = 0;
    m_filterGroup->button(f)->setChecked(true);
    m_sortByYear = s.value("sentenceSortByYear", false).toBool();
    updateSortBtn();
}

void PageDev4::showDetail(const Sentence &s)
{
    m_metaLabel->setText(QString("📌 %1 · %2 · %3 · %4 · 词数 %5")
                             .arg(s.examYear, s.examType, s.examPaper, s.examSection)
                             .arg(s.wordCount));
    m_detailEn->setText(s.en);
    m_detailCn->setText(s.cn);
    m_detailGrammar->setText(s.grammar);
    m_detailEn->setVisible(true);
    m_detailCn->setVisible(true);
    m_detailGrammar->setVisible(true);
}

void PageDev4::showPlaceholder()
{
    m_metaLabel->clear();
    m_detailEn->setText("暂无长难句数据。");
    m_detailEn->setVisible(true);
    m_detailCn->clear();
    m_detailGrammar->clear();
}
