// ============================================================================
// 文件名：page_words.cpp
// 功能概述：收藏词书页面实现 —— 纯代码构建 QTableWidget 表格视图，
//          展示用户收藏的所有单词（ID、英文、音标、中文释义、操作），
//          每行有"取消收藏"按钮可移除单词，点击单词行打开 WordDetailDialog 查看详情。
// ============================================================================

#include "page_words.h"
#include "usermanager.h"          // 用户数据管理（获取/移除收藏）
#include "worddetaildialog.h"     // 单词详情弹窗
#include <QVBoxLayout>
#include <QHeaderView>
#include <QPushButton>
#include <QLabel>

// ============================================================================
// 构造函数
// 【功能】纯代码构建收藏词书页面：标题、提示文字、QTableWidget 表格及其列配置
// 【参数】
//   userId  — 当前登录用户 ID
//   apiKey  — AI 服务 API 密钥（传递给 WordDetailDialog）
//   parent  — 父级 Widget
// ============================================================================
PageWords::PageWords(int userId, const QString &apiKey, QWidget *parent)
    : QWidget(parent)
    , m_userId(userId)
    , m_apiKey(apiKey)
{
    // ===================== 整体布局 =====================
    QVBoxLayout *layout = new QVBoxLayout(this);
    layout->setContentsMargins(18, 18, 18, 14);
    layout->setSpacing(12);

    // 页面标题
    QLabel *title = new QLabel("收藏词书");
    title->setStyleSheet("font-size: 20px; font-weight: 700; color: #1f2937;");
    layout->addWidget(title);

    // 操作提示
    QLabel *tip = new QLabel("点击单词行查看详情，点击「取消收藏」移除单词。");
    tip->setStyleSheet("font-size: 13px; color: #6b7280;");
    layout->addWidget(tip);

    // ===================== 创建表格 =====================
    m_wordsTable = new QTableWidget();
    m_wordsTable->setObjectName("wordsTable");
    m_wordsTable->setColumnCount(5);                                          // 5 列
    m_wordsTable->setHorizontalHeaderLabels(
        QStringList() << "ID" << "英文单词" << "音标" << "中文释义" << "操作");

    // 各列宽度
    m_wordsTable->setColumnWidth(0, 60);                                      // ID 列
    m_wordsTable->setColumnWidth(1, 140);                                     // 英文单词列
    m_wordsTable->setColumnWidth(2, 120);                                     // 音标列
    m_wordsTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch); // 中文释义列自适应
    m_wordsTable->setColumnWidth(4, 100);                                     // 操作列

    // 表格行为设置
    m_wordsTable->horizontalHeader()->setStretchLastSection(false);           // 最后一列不自动拉伸（操作列固定宽度）
    m_wordsTable->setSelectionBehavior(QAbstractItemView::SelectRows);        // 整行选中
    m_wordsTable->setEditTriggers(QAbstractItemView::NoEditTriggers);         // 禁止编辑
    m_wordsTable->setAlternatingRowColors(true);                              // 交替行背景色
    m_wordsTable->setShowGrid(false);                                         // 隐藏网格线
    m_wordsTable->verticalHeader()->setVisible(false);                        // 隐藏行号
    m_wordsTable->verticalHeader()->setDefaultSectionSize(38);                // 默认行高 38px
    m_wordsTable->horizontalHeader()->setObjectName("wordsHeader");
    m_wordsTable->horizontalHeader()->setFixedHeight(40);                     // 表头固定高度
    m_wordsTable->horizontalHeader()->setDefaultAlignment(Qt::AlignCenter);   // 表头居中

    // 信号槽：点击单元格 → 打开单词详情
    connect(m_wordsTable, &QTableWidget::cellClicked,
            this, &PageWords::onWordsTableCellClicked);

    layout->addWidget(m_wordsTable);
}

// ============================================================================
// refreshWordsPage — 刷新收藏词书页面
// 【功能】从数据库重新加载当前用户的收藏单词列表并填充表格
// 【核心逻辑】
//   1. 调用 UserManager::getFavoriteWords 获取收藏的 Word 列表
//   2. 逐行构建：ID | 英文 | 音标（无则显示"-"） | 中文释义
//   3. 每行第 5 列嵌入"取消收藏"按钮，点击后调用 removeFavorite 并刷新
//   4. 所有文本单元格居中对齐
// ============================================================================
void PageWords::refreshWordsPage()
{
    if (!m_wordsTable) return;
    m_wordsTable->setRowCount(0);  // 清空所有行

    UserManager um;
    QVector<Word> favorites = um.getFavoriteWords(m_userId);  // 获取收藏列表

    // 逐行填充表格
    for (int i = 0; i < favorites.size(); ++i) {
        const Word &w = favorites[i];
        m_wordsTable->insertRow(i);

        // 第 0 列：单词 ID
        m_wordsTable->setItem(i, 0, new QTableWidgetItem(QString::number(w.id)));
        // 第 1 列：英文单词
        m_wordsTable->setItem(i, 1, new QTableWidgetItem(w.word));
        // 第 2 列：音标（若无则显示 "-"）
        m_wordsTable->setItem(i, 2, new QTableWidgetItem(w.phonetic.isEmpty() ? "-" : w.phonetic));
        // 第 3 列：中文释义
        m_wordsTable->setItem(i, 3, new QTableWidgetItem(w.meaning));

        // ===== 第 4 列：创建"取消收藏"按钮 =====
        QPushButton *removeBtn = new QPushButton("取消收藏");
        removeBtn->setStyleSheet(
            "QPushButton { background-color: #fee2e2; color: #dc2626; border-radius: 6px; "
            "padding: 4px 10px; font-size: 12px; font-weight: 600; }"
            "QPushButton:hover { background-color: #fecaca; }");

        // 捕获当前单词 w 的值副本，点击后执行移除操作
        connect(removeBtn, &QPushButton::clicked, this, [this, w]() {
            UserManager um2;
            um2.removeFavorite(m_userId, w.id);  // 从数据库中移除收藏
            refreshWordsPage();                    // 重新刷新表格
        });

        // 将按钮嵌入到表格单元格中（使用 setCellWidget 而非 setItem）
        m_wordsTable->setCellWidget(i, 4, removeBtn);

        // 所有文本单元格居中对齐
        m_wordsTable->item(i, 0)->setTextAlignment(Qt::AlignCenter);
        m_wordsTable->item(i, 1)->setTextAlignment(Qt::AlignCenter);
        m_wordsTable->item(i, 2)->setTextAlignment(Qt::AlignCenter);
        m_wordsTable->item(i, 3)->setTextAlignment(Qt::AlignCenter);
    }
}

// ============================================================================
// onWordsTableCellClicked — 表格单元格点击处理
// 【功能】点击单词行（非操作列）时打开 WordDetailDialog 查看单词详情
// 【参数】
//   row    — 被点击的行索引
//   column — 被点击的列索引
// 【核心逻辑】
//   1. 忽略操作列（第 4 列）的点击
//   2. 构建当前表格中所有单词 ID 列表（用于详情弹窗内上下导航）
//   3. 以模态方式打开 WordDetailDialog，关闭后自动刷新页面
// ============================================================================
void PageWords::onWordsTableCellClicked(int row, int column)
{
    if (column == 4) return;  // 忽略"操作"列点击（由按钮自己处理）

    QTableWidgetItem *idItem = m_wordsTable->item(row, 0);
    if (!idItem) return;

    // 构建当前列表中所有单词 ID 的列表，传入选中的位置
    QVector<int> wordIds;
    int rowCount = m_wordsTable->rowCount();
    for (int i = 0; i < rowCount; ++i) {
        QTableWidgetItem *item = m_wordsTable->item(i, 0);
        if (item) wordIds.append(item->text().toInt());
    }

    // 打开模态详情对话框
    WordDetailDialog dlg(wordIds, row, m_userId, m_apiKey, this);
    dlg.exec();            // 模态阻塞执行
    refreshWordsPage();    // 关闭后刷新（可能收藏状态已变化）
}
