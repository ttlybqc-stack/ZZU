// ===================================================================
// page_sentences.cpp — 长难句精读页实现
// 功能：
//   1. 纯 C++ 构建 UI（无 .ui 文件）
//   2. QSplitter 左右分栏：左侧 QListWidget 列表，右侧 QScrollArea 详情面板
//   3. 按考试类型（CET-4/CET-6/考研/全部）过滤句子
//   4. 两种排序：按词数降序 / 按年份降序（按钮切换）
//   5. 过滤/排序偏好通过 QSettings 持久化
// ===================================================================
#include "page_sentences.h"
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

// ===================================================================
// 构造函数 — 纯 C++ 构建整个页面 UI
// 【功能】创建标题、工具栏（过滤+排序）、QSplitter 主区域、绑定信号
// 【核心布局】
//   1. 根布局（QVBoxLayout）: 标题 + 副标题 + 工具栏 + QSplitter
//   2. 工具栏: QButtonGroup（4 个考试类型过滤按钮）+ 排序按钮
//   3. QSplitter 左侧: QListWidget（句子预览列表）
//   4. QSplitter 右侧: QScrollArea 内含 QLabel×4（元信息/英文/中文/语法）
// ===================================================================
PageSentences::PageSentences(QWidget *parent) : QWidget(parent)
{
    // ===== 根布局 =====
    auto *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(24, 24, 24, 20);
    rootLayout->setSpacing(14);

    // ===== 标题区域 =====
    auto *title = new QLabel("📒 长难句精读");
    title->setStyleSheet("font-size: 24px; font-weight: 700; color: #1f2937;");
    auto *sub = new QLabel("从历年真题中抽取结构复杂的英文长句，逐句拆解翻译与语法，积累句型而不是死记单词。");
    sub->setStyleSheet("font-size: 13px; color: #6b7280;");
    rootLayout->addWidget(title);
    rootLayout->addWidget(sub);

    // ===== 筛选 / 排序工具栏 =====
    // 分段按钮样式 + 排序开关，单击即生效
    auto *toolbar = new QHBoxLayout();
    toolbar->setSpacing(10);

    auto *filterLabel = new QLabel("筛选");
    filterLabel->setStyleSheet("font-size: 13px; color: #475569; font-weight: 600;");
    toolbar->addWidget(filterLabel);

    // 创建互斥的 ButtonGroup 作为考试类型过滤器
    m_filterGroup = new QButtonGroup(this);
    m_filterGroup->setExclusive(true);  // 互斥：同一时间只有一个被选中
    QStringList filters = {"全部考试", "CET-4", "CET-6", "考研"};
    const QString segStyle =
        "QPushButton { background:#f1f5f9; color:#475569; border:1px solid #cbd5e1; "
        "border-radius:8px; padding:6px 14px; font-size:13px; }"
        "QPushButton:checked { background:#0f6e56; color:#ffffff; border:1px solid #0f6e56; }";
    for (int i = 0; i < filters.size(); ++i) {
        auto *b = new QPushButton(filters[i]);
        b->setCheckable(true);
        b->setStyleSheet(segStyle);
        m_filterGroup->addButton(b, i);  // ID = 索引
        toolbar->addWidget(b);
    }

    auto *sortLabel = new QLabel("排序");
    sortLabel->setStyleSheet("font-size: 13px; color: #475569; font-weight: 600;");
    toolbar->addWidget(sortLabel);

    // 排序切换按钮
    m_sortBtn = new QPushButton();
    m_sortBtn->setStyleSheet(
        "QPushButton { background:#dbeafe; color:#1e3a8a; border:1px solid #185fa5; "
        "border-radius:8px; padding:6px 14px; font-size:13px; font-weight:600; }");
    toolbar->addWidget(m_sortBtn);

    toolbar->addStretch(1);
    rootLayout->addLayout(toolbar);

    // ===== 主区域：QSplitter 左右分栏 =====
    auto *splitter = new QSplitter(Qt::Horizontal);

    // ------ 左侧：句子列表 ------
    m_list = new QListWidget();
    m_list->setMinimumWidth(360);
    m_list->setStyleSheet(
        "QListWidget { background-color: #ffffff; border: 1px solid #e3e8f0; border-radius: 12px; "
        "color: #111827; font-size: 13px; padding: 6px; }"
        "QListWidget::item { padding: 12px 10px; border-bottom: 1px solid #f1f5f9; }"
        "QListWidget::item:selected { background-color: #dbeafe; color: #1e3a8a; border-radius: 6px; }"
        "QListWidget::item:hover { background-color: #eef4ff; }");
    splitter->addWidget(m_list);

    // ------ 右侧：详情面板（包在 QScrollArea 中可滚动）------
    auto *detailWidget = new QWidget();
    auto *dv = new QVBoxLayout(detailWidget);
    dv->setContentsMargins(20, 20, 20, 20);
    dv->setSpacing(14);

    // 元信息标签：考试年份、类型、卷别、词数
    m_metaLabel = new QLabel();
    m_metaLabel->setWordWrap(true);
    m_metaLabel->setStyleSheet("color: #475569; font-size: 13px; font-weight: 600;");

    // 英语原文标签
    m_detailEn = new QLabel();
    m_detailEn->setWordWrap(true);
    m_detailEn->setStyleSheet("font-size: 18px; font-weight: 600; color: #111827; line-height: 1.7;");

    // 中文翻译标签
    m_detailCn = new QLabel();
    m_detailCn->setWordWrap(true);
    m_detailCn->setStyleSheet("font-size: 14px; color: #374151; line-height: 1.8;");

    // 语法解析标题
    auto *grammarTitle = new QLabel("📘 语法解析");
    grammarTitle->setStyleSheet("font-size: 15px; font-weight: 700; color: #1d4ed8; margin-top: 6px;");

    // 语法解析内容标签（带浅蓝背景框）
    m_detailGrammar = new QLabel();
    m_detailGrammar->setWordWrap(true);
    m_detailGrammar->setStyleSheet(
        "font-size: 13px; color: #374151; line-height: 1.9; background: #f8fafc; "
        "padding: 14px; border-radius: 10px; border: 1px solid #eef2f7;");

    // 按顺序添加到右侧面板
    dv->addWidget(m_metaLabel);
    dv->addWidget(m_detailEn);
    dv->addWidget(m_detailCn);
    dv->addWidget(grammarTitle);
    dv->addWidget(m_detailGrammar);
    dv->addStretch(1);

    // 将详情面板包在滚动区域中
    auto *scroll = new QScrollArea();
    scroll->setWidgetResizable(true);
    scroll->setWidget(detailWidget);
    scroll->setStyleSheet(
        "QScrollArea { border: 1px solid #e3e8f0; border-radius: 12px; background: #ffffff; }");

    splitter->addWidget(scroll);
    splitter->setStretchFactor(0, 0);  // 左侧不随窗口拉伸
    splitter->setStretchFactor(1, 1);  // 右侧随窗口拉伸
    rootLayout->addWidget(splitter, 1);

    // ===== 信号连接 =====
    // 列表项点击 → 右侧显示详情
    connect(m_list, &QListWidget::itemClicked, this, &PageSentences::onSentenceSelected);
    // 过滤按钮组点击 → 重新过滤 + 加载列表
    connect(m_filterGroup, QOverload<int>::of(&QButtonGroup::idClicked),
            this, &PageSentences::onFilterChanged);
    // 排序按钮点击 → 切换排序维度 + 重新加载
    connect(m_sortBtn, &QPushButton::clicked, this, [this]() {
        m_sortByYear = !m_sortByYear;   // 单击切换排序维度
        updateSortBtn();
        saveView();
        loadSentences();
    });

    // ===== 初次加载 =====
    // 先恢复上次的过滤/排序偏好，再加载句子数据
    loadView();
    loadSentences();
}

PageSentences::~PageSentences() = default;

// ===================================================================
// loadSentences — 加载句子数据并构建左侧列表
// 【功能】从 SentenceManager 获取全部句子 → 按考试类型过滤 → 排序 → 填充 QListWidget
// 【核心逻辑】
//   1. 获取当前选中的过滤类型（从 m_filterGroup 取 checkedId）
//   2. 过滤：匹配 examType 或「全部考试」不过滤
//   3. 排序：按词数降序（默认）或按年份降序
//   4. 每个列表项显示：[年份·类型·词数] 关键词
//   5. 将句子 ID 存入 item->data(Qt::UserRole) 供点击时查询
//   6. 自动选中第一项并显示详情
// ===================================================================
void PageSentences::loadSentences()
{
    // 获取全部句子（从数据库/SentenceManager）
    m_all = SentenceManager().getAllSentences();

    // 按考试类型过滤
    int fi = m_filterGroup->checkedId();
    if (fi < 0) fi = 0;  // 默认选中第一个（全部考试）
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
        if (byWords) return a.wordCount > b.wordCount;  // 词数多的在前
        return a.examYear > b.examYear;                 // 年份新的在前
    });

    // 清空并重新填充列表
    m_list->clear();
    for (const auto &s : list) {
        auto *item = new QListWidgetItem();
        // 列表项显示格式：[年份·类型·词数词] 核心词汇
        QString preview = QString("[%1·%2·%3词] %4")
                              .arg(s.examYear, s.examType)
                              .arg(s.wordCount)
                              .arg(s.hardWord.isEmpty() ? "-" : s.hardWord);
        item->setText(preview);
        item->setToolTip(s.en);              // 悬停提示显示英文原文
        item->setData(Qt::UserRole, s.id);   // 存储句子 ID 方便查询
        m_list->addItem(item);
    }

    // 自动选中第一项并展示详情
    if (m_list->count() > 0) {
        m_list->setCurrentRow(0);
        onSentenceSelected(m_list->item(0));
    } else {
        showPlaceholder();
    }
}

// ===================================================================
// onSentenceSelected — 列表项点击处理
// 【功能】从 item 的 UserRole 获取句子 ID → 查询 SentenceManager → 显示详情
// ===================================================================
void PageSentences::onSentenceSelected(QListWidgetItem *item)
{
    if (!item) return;
    int id = item->data(Qt::UserRole).toInt();
    Sentence s = SentenceManager().getById(id);
    if (s.id == 0) {
        showPlaceholder();  // 查询失败时显示占位提示
        return;
    }
    showDetail(s);
}

// ===================================================================
// onFilterChanged — 过滤按钮点击处理
// 【功能】保存当前偏好 → 重新加载列表
// ===================================================================
void PageSentences::onFilterChanged(int /*index*/)
{
    saveView();
    loadSentences();
}

// ===================================================================
// updateSortBtn — 更新排序按钮文字
// ===================================================================
void PageSentences::updateSortBtn()
{
    m_sortBtn->setText(m_sortByYear ? "↓ 按年份（新→旧）" : "↓ 按词数（多→少）");
}

// ===================================================================
// saveView — 保存当前过滤/排序状态到 QSettings（Windows 注册表）
// ===================================================================
void PageSentences::saveView()
{
    QSettings s("ZhengXiaoAn", "SmartVocab");
    s.setValue("sentenceFilter", m_filterGroup->checkedId());
    s.setValue("sentenceSortByYear", m_sortByYear);
}

// ===================================================================
// loadView — 从 QSettings 恢复上次的过滤/排序状态
// 【核心逻辑】读取上次保存的按钮 ID 和排序模式 → 设置 UI → 更新按钮文字
// ===================================================================
void PageSentences::loadView()
{
    QSettings s("ZhengXiaoAn", "SmartVocab");
    int f = s.value("sentenceFilter", 0).toInt();
    if (f < 0 || f >= m_filterGroup->buttons().size()) f = 0;
    m_filterGroup->button(f)->setChecked(true);
    m_sortByYear = s.value("sentenceSortByYear", false).toBool();
    updateSortBtn();
}

// ===================================================================
// showDetail — 在右侧面板展示句子的完整信息
// 【功能】设置元信息、英语原文、中文翻译、语法解析四个标签的文本
// 【参数】s — 要展示的 Sentence 对象
// ===================================================================
void PageSentences::showDetail(const Sentence &s)
{
    // 元信息：年份 · 考试类型 · 试卷 · 题型 · 词数
    m_metaLabel->setText(QString("📚 %1 · %2 · %3 · %4 · 词数 %5")
                             .arg(s.examYear, s.examType, s.examPaper, s.examSection)
                             .arg(s.wordCount));
    m_detailEn->setText(s.en);         // 英语原文
    m_detailCn->setText(s.cn);         // 中文翻译
    m_detailGrammar->setText(s.grammar); // 语法解析
    m_detailEn->setVisible(true);
    m_detailCn->setVisible(true);
    m_detailGrammar->setVisible(true);
}

// ===================================================================
// showPlaceholder — 无数据时的占位显示
// ===================================================================
void PageSentences::showPlaceholder()
{
    m_metaLabel->clear();
    m_detailEn->setText("暂无长难句数据。");
    m_detailEn->setVisible(true);
    m_detailCn->clear();
    m_detailGrammar->clear();
}
