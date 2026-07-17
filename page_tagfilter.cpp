// ============================================================================
// 文件名：page_tagfilter.cpp
// 功能概述：标签筛选页面实现 —— 提供按词库分类（如 CET-4、CET-6、考研、雅思等）
//          筛选单词的功能。顶部使用 FlowLayout（流式布局）排列标签按钮组
//         （QButtonGroup，互斥选中），下方以 QTableWidget 分页展示筛选结果，
//          底部提供页码信息及"上一页/下一页"翻页按钮。
// ============================================================================

#include "page_tagfilter.h"
#include "worddetaildialog.h"     // 单词详情弹窗
#include "flowlayout.h"            // 自定义流式布局（自动换行）
#include <QVBoxLayout>
#include <QHeaderView>

// ============================================================================
// 构造函数
// 【功能】纯代码构建标签筛选页面：标题、标签按钮组（FlowLayout 流式布局）、
//         QTableWidget 表格、底部分页控件
// 【参数】
//   userId  — 当前登录用户 ID
//   apiKey  — AI 服务 API 密钥（传递给 WordDetailDialog）
//   parent  — 父级 Widget
// ============================================================================
PageTagFilter::PageTagFilter(int userId, const QString &apiKey, QWidget *parent)
    : QWidget(parent)
    , m_userId(userId)
    , m_apiKey(apiKey)
    , m_currentTag(QString())    // 默认空字符串 = "全部"
    , m_currentPage(1)           // 默认第 1 页
    , m_pageSize(20)             // 每页 20 条
{
    // ===================== 整体布局 =====================
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 18, 18, 14);
    layout->setSpacing(12);

    // ===== 标题 =====
    QLabel *title = new QLabel("单词筛选");
    title->setStyleSheet("font-size: 20px; font-weight: 700; color: #1f2937;");
    layout->addWidget(title);

    // 操作提示
    QLabel *tip = new QLabel("按词库分类筛选单词，点击单词行查看详情。");
    tip->setStyleSheet("font-size: 13px; color: #6b7280;");
    layout->addWidget(tip);

    // ===== 等级筛选按钮组（流式布局，自动换行） =====
    // FlowLayout 为自定义流式布局类，按钮过多时自动换行而不产生水平滚动条
    FlowLayout *tagLayout = new FlowLayout(nullptr, 0, 8, 8);  // margin=0, hSpacing=8, vSpacing=8
    m_tagGroup = new QButtonGroup(this);
    m_tagGroup->setExclusive(true);  // 互斥选中模式（同一时间只有一个标签被选中）

    // 标签定义：{显示文本, 数据库 tag 字段值}
    struct TagInfo { QString text; QString tag; };
    TagInfo tags[] = {
        {"全部", ""},                // 空 tag 表示不筛选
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
        btn->setCheckable(true);                           // 可选中/取消（配合 QButtonGroup 互斥）
        btn->setProperty("tagValue", tags[i].tag);         // 将 tag 值存储为按钮动态属性
        btn->setStyleSheet(
            "QPushButton { background-color: #eef4ff; color: #1d4ed8; border: 1px solid #bfdbfe; "
            "border-radius: 8px; padding: 6px 16px; font-size: 13px; font-weight: 600; }"
            "QPushButton:hover { background-color: #dbeafe; }"
            "QPushButton:checked { background-color: #2563eb; color: #ffffff; border-color: #2563eb; }");
        m_tagGroup->addButton(btn, i);                    // 添加按钮到按钮组，ID 为循环索引
        tagLayout->addWidget(btn);                         // 放入流式布局
    }
    m_tagGroup->button(0)->setChecked(true);               // 默认选中"全部"
    layout->addLayout(tagLayout);

    // 信号槽：标签按钮点击 → 筛选切换
    connect(m_tagGroup, QOverload<int>::of(&QButtonGroup::idClicked),
            this, &PageTagFilter::onTagClicked);

    // ===== 表格 =====
    m_table = new QTableWidget();
    m_table->setColumnCount(4);                                              // 4 列
    m_table->setHorizontalHeaderLabels(
        QStringList() << "ID" << "英文单词" << "中文释义" << "单词等级");
    m_table->setColumnWidth(0, 70);                                          // ID 列
    m_table->setColumnWidth(1, 180);                                         // 英文单词列
    m_table->setColumnWidth(2, 420);                                         // 中文释义列
    m_table->setColumnWidth(3, 120);                                         // 单词等级列
    m_table->horizontalHeader()->setStretchLastSection(true);                // 最后一列自适应拉伸
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);            // 整行选中
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);             // 禁止编辑
    m_table->setAlternatingRowColors(true);                                  // 交替行背景色
    m_table->setShowGrid(false);                                             // 隐藏网格
    m_table->verticalHeader()->setVisible(false);                            // 隐藏行号
    m_table->verticalHeader()->setDefaultSectionSize(38);                    // 行高 38px
    m_table->horizontalHeader()->setFixedHeight(40);                         // 表头高 40px
    m_table->horizontalHeader()->setDefaultAlignment(Qt::AlignCenter);       // 表头居中

    // 信号槽：点击表格单元格 → 打开单词详情
    connect(m_table, &QTableWidget::cellClicked,
            this, &PageTagFilter::onTableCellClicked);

    layout->addWidget(m_table);

    // ===== 底部信息栏 =====
    QHBoxLayout *bottomLayout = new QHBoxLayout();

    // 左侧：总单词数标签
    m_totalLabel = new QLabel();
    m_totalLabel->setStyleSheet("font-size: 13px; color: #6b7280; font-weight: 600;");
    bottomLayout->addWidget(m_totalLabel);

    bottomLayout->addStretch();  // 弹性空间，将翻页按钮推到右侧

    // "上一页"按钮
    m_prevBtn = new QPushButton("上一页");
    m_prevBtn->setStyleSheet(
        "QPushButton { background-color: #eef4ff; color: #1d4ed8; border: 1px solid #bfdbfe; "
        "border-radius: 6px; padding: 5px 12px; font-size: 12px; font-weight: 600; }"
        "QPushButton:hover { background-color: #dbeafe; }"
        "QPushButton:disabled { background-color: #f1f5f9; color: #94a3b8; border: 1px solid #e2e8f0; }");
    connect(m_prevBtn, &QPushButton::clicked, this, &PageTagFilter::onPrevClicked);
    bottomLayout->addWidget(m_prevBtn);

    // 页码标签
    m_pageLabel = new QLabel();
    m_pageLabel->setStyleSheet("font-size: 13px; color: #374151; padding: 0 8px;");
    m_pageLabel->setAlignment(Qt::AlignCenter);
    bottomLayout->addWidget(m_pageLabel);

    // "下一页"按钮
    m_nextBtn = new QPushButton("下一页");
    m_nextBtn->setStyleSheet(m_prevBtn->styleSheet());  // 复用相同样式
    connect(m_nextBtn, &QPushButton::clicked, this, &PageTagFilter::onNextClicked);
    bottomLayout->addWidget(m_nextBtn);

    layout->addLayout(bottomLayout);

    // ===== 初始加载（默认显示"全部"） =====
    refreshTable();
}

// ============================================================================
// onTagClicked — 标签按钮点击处理
// 【功能】切换筛选标签，重置到第 1 页并刷新表格
// 【参数】index — QButtonGroup 中按钮的 ID（即标签数组索引）
// 【核心逻辑】
//   1. 通过 sender 按钮的 "tagValue" 动态属性获取实际的 tag 字符串
//   2. 重置 m_currentPage 为 1
//   3. 调用 refreshTable() 重新加载数据
// ============================================================================
void PageTagFilter::onTagClicked(int index)
{
    // 从按钮属性中读取实际 tag 值（如 "四级"、"六级" 或 ""）
    QPushButton *btn = qobject_cast<QPushButton *>(m_tagGroup->button(index));
    if (btn) {
        m_currentTag = btn->property("tagValue").toString();
    }
    m_currentPage = 1;    // 切换标签时重置到第 1 页
    refreshTable();        // 重新加载
}

// ============================================================================
// refreshTable — 刷新表格数据
// 【功能】根据当前标签、页码从数据库查询单词并填充表格，更新分页状态
// 【核心逻辑】
//   1. 调用 WordManager::getWordsByTagCount 获取该标签下总单词数
//   2. 计算总页数（ceil 向上取整），修正当前页越界
//   3. 调用 getWordsByTag(offset, limit) 分页查询单词
//   4. 调用 populateTable() 填充表格
//   5. 更新页码标签、总数字标签、翻页按钮启用状态
// ============================================================================
void PageTagFilter::refreshTable()
{
    WordManager wm;
    int total = wm.getWordsByTagCount(m_currentTag);            // 该标签下的单词总数
    int offset = (m_currentPage - 1) * m_pageSize;              // SQL OFFSET
    QVector<Word> page = wm.getWordsByTag(m_currentTag, offset, m_pageSize); // 分页查询

    // 计算总页数（ceil((total + pageSize - 1) / pageSize)）
    int totalPages = qMax(1, (total + m_pageSize - 1) / m_pageSize);
    // 修正越界的页码
    if (m_currentPage > totalPages) m_currentPage = totalPages;
    if (m_currentPage < 1)          m_currentPage = 1;

    populateTable(page);  // 填充表格

    // 更新底部状态
    m_pageLabel->setText(QString("%1 / %2 页").arg(m_currentPage).arg(totalPages));
    m_totalLabel->setText(QString("共 %1 个单词").arg(total));
    m_prevBtn->setEnabled(m_currentPage > 1);            // 第 1 页时禁用"上一页"
    m_nextBtn->setEnabled(m_currentPage < totalPages);    // 最后一页时禁用"下一页"
}

// ============================================================================
// populateTable — 填充表格数据
// 【功能】将传入的单词列表逐行填充到 QTableWidget 中
// 【参数】words — 当前页的单词列表
// 【核心逻辑】
//   每行 4 列：ID（居中）| 英文单词（居中）| 中文释义（左对齐垂直居中）| 单词等级（居中）
// ============================================================================
void PageTagFilter::populateTable(const QVector<Word> &words)
{
    m_table->setRowCount(words.size());
    for (int i = 0; i < words.size(); ++i) {
        const Word &w = words[i];
        m_table->setItem(i, 0, new QTableWidgetItem(QString::number(w.id)));     // ID
        m_table->setItem(i, 1, new QTableWidgetItem(w.word));                    // 英文单词
        m_table->setItem(i, 2, new QTableWidgetItem(w.meaning));                 // 中文释义
        m_table->setItem(i, 3, new QTableWidgetItem(w.tag));                     // 单词等级标签

        // 对齐方式
        m_table->item(i, 0)->setTextAlignment(Qt::AlignCenter);
        m_table->item(i, 1)->setTextAlignment(Qt::AlignCenter);
        m_table->item(i, 2)->setTextAlignment(Qt::AlignVCenter | Qt::AlignLeft); // 释义左对齐
        m_table->item(i, 3)->setTextAlignment(Qt::AlignCenter);
    }
}

// ============================================================================
// onTableCellClicked — 表格单元格点击处理
// 【功能】点击单词行时打开 WordDetailDialog 查看单词详情
// 【参数】
//   row    — 被点击的行索引
//   column — 被点击的列索引（未使用）
// 【核心逻辑】
//   构建当前页所有单词 ID 列表（供详情弹窗内部上下导航），以模态方式打开详情对话框
// ============================================================================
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

    // 打开模态详情对话框
    WordDetailDialog dlg(wordIds, row, m_userId, m_apiKey, this);
    dlg.exec();
}

// ============================================================================
// onPrevClicked — "上一页"按钮点击
// 【功能】页码减 1 并刷新表格（边界检查由 refreshTable 完成）
// ============================================================================
void PageTagFilter::onPrevClicked()
{
    if (m_currentPage > 1) {
        --m_currentPage;
        refreshTable();
    }
}

// ============================================================================
// onNextClicked — "下一页"按钮点击
// 【功能】页码加 1 并刷新表格（边界检查由 refreshTable 完成）
// ============================================================================
void PageTagFilter::onNextClicked()
{
    ++m_currentPage;
    refreshTable();
}
