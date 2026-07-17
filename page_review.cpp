// ============================================================================
// 文件名：page_review.cpp
// 功能概述：生词复习页面实现 —— 以 QTableWidget 表格展示用户不认识的所有单词，
//          包括单词 ID、英文、中文释义、不认识次数、不认识时间列。
//          点击"开始复习"按钮启动 ReviewDialog 逐词复习；
//          点击表格行调用 WordDetailDialog 查看/编辑单词详情。
// ============================================================================

#include "page_review.h"
#include "ui_page_review.h"
#include "usermanager.h"         // 用户数据管理（获取生词列表）
#include "worddetaildialog.h"    // 单词详情弹窗
#include "reviewdialog.h"        // 复习弹窗（逐词交互式复习）
#include <QVBoxLayout>
#include <QHeaderView>
#include <QMessageBox>

// ============================================================================
// 构造函数
// 【功能】初始化复习页面：设置表格列头与样式、绑定信号槽、配置"开始复习"按钮逻辑
// 【参数】parent — 父级 Widget（默认 nullptr）
// ============================================================================
PageReview::PageReview(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::PageReview),
    m_userId(-1)               // 初始化为 -1，表示尚未设置用户
{
    ui->setupUi(this);

    // ===================== 表格基本配置 =====================
    ui->reviewTable->setColumnCount(5);                                      // 5 列数据
    ui->reviewTable->setHorizontalHeaderLabels({"单词ID", "英文单词", "中文释义", "不认识次数", "不认识时间"});
    ui->reviewTable->verticalHeader()->setVisible(false);                    // 隐藏行号
    ui->reviewTable->setSelectionBehavior(QAbstractItemView::SelectRows);    // 整行选中
    ui->reviewTable->setEditTriggers(QAbstractItemView::NoEditTriggers);     // 禁止编辑
    ui->reviewTable->setShowGrid(false);                                     // 不显示网格线
    ui->reviewTable->horizontalHeader()->setFixedHeight(40);                 // 表头固定高度
    ui->reviewTable->horizontalHeader()->setDefaultAlignment(Qt::AlignCenter); // 表头居中对齐

    // 各列宽度设置
    ui->reviewTable->setColumnWidth(0, 80);                                  // 单词 ID 列
    ui->reviewTable->setColumnWidth(1, 150);                                 // 英文单词列
    ui->reviewTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch); // 中文释义列自适应拉伸
    ui->reviewTable->setColumnWidth(3, 100);                                 // 不认识次数列
    ui->reviewTable->setColumnWidth(4, 130);                                 // 不认识时间列

    // 让表格占满剩余空间（拉伸因子设为 1）
    QVBoxLayout *mainLayout = qobject_cast<QVBoxLayout*>(layout());
    if (mainLayout) {
        mainLayout->setStretchFactor(ui->reviewTable, 1);
    }

    // ===================== 信号槽绑定 =====================
    // 点击表格单元格 → 打开单词详情对话框
    connect(ui->reviewTable, &QTableWidget::cellClicked, this, &PageReview::onReviewTableCellClicked);

    // 点击"开始复习"按钮 → 获取生词列表并启动复习弹窗
    connect(ui->startReviewBtn, &QPushButton::clicked, [this]() {
        UserManager userManager;
        // 从数据库加载当前用户的所有不认识单词
        QVector<UserManager::UnknownWord> unknownWords = userManager.getUnknownWords(m_userId);
        if (unknownWords.isEmpty()) {
            // 无复习单词时给出提示，不打开弹窗
            QMessageBox::information(this, "提示", "暂无需要复习的单词，请先在单词详情中标记不认识的单词");
            return;
        }

        // 创建模态复习对话框，按队列逐词复习
        ReviewDialog *dialog = new ReviewDialog(m_userId, this);
        // 复习结束后自动刷新列表（无论正常关闭还是完成）
        connect(dialog, &ReviewDialog::finished, [this]() {
            refreshReviewPage();
        });
        dialog->exec();  // 模态执行
    });
}

// ============================================================================
// 析构函数
// ============================================================================
PageReview::~PageReview()
{
    delete ui;
}

// ============================================================================
// setUserId — 设置当前用户 ID
// 【功能】外部（如 MainWindow）切换用户后调用，更新 m_userId 并刷新表格
// 【参数】userId — 用户主键 ID
// ============================================================================
void PageReview::setUserId(int userId)
{
    m_userId = userId;
    refreshReviewPage();
}

// ============================================================================
// refreshReviewPage — 刷新复习页面表格
// 【功能】清空现有表格行，从数据库重新加载不认识单词列表并逐行填充
// 【核心逻辑】
//   1. 调用 UserManager::getUnknownWords 获取 {@link UnknownWord} 结构列表
//   2. 遍历列表，依次填入：单词 ID、英文、释义、不认识次数、最后不认识时间
//   3. 每行固定高度 40px，各单元格居中对齐
// ============================================================================
void PageReview::refreshReviewPage()
{
    if (m_userId <= 0) {
        return;  // 无效用户 ID，跳过
    }

    ui->reviewTable->setRowCount(0);  // 清空所有行

    UserManager userManager;
    QVector<UserManager::UnknownWord> unknownWords = userManager.getUnknownWords(m_userId);

    // 逐行填充表格
    for (const auto &uw : unknownWords) {
        int row = ui->reviewTable->rowCount();
        ui->reviewTable->insertRow(row);

        // 第 0 列：单词 ID
        QTableWidgetItem *idItem = new QTableWidgetItem(QString::number(uw.id));
        idItem->setTextAlignment(Qt::AlignCenter);
        ui->reviewTable->setItem(row, 0, idItem);

        // 第 1 列：英文单词
        QTableWidgetItem *wordItem = new QTableWidgetItem(uw.word);
        ui->reviewTable->setItem(row, 1, wordItem);

        // 第 2 列：中文释义
        QTableWidgetItem *meaningItem = new QTableWidgetItem(uw.meaning);
        ui->reviewTable->setItem(row, 2, meaningItem);

        // 第 3 列：不认识次数
        QTableWidgetItem *countItem = new QTableWidgetItem(QString::number(uw.unknownCount));
        countItem->setTextAlignment(Qt::AlignCenter);
        ui->reviewTable->setItem(row, 3, countItem);

        // 第 4 列：最后标记"不认识"的日期
        QTableWidgetItem *timeItem = new QTableWidgetItem(uw.lastUnknownDate);
        timeItem->setTextAlignment(Qt::AlignCenter);
        ui->reviewTable->setItem(row, 4, timeItem);

        ui->reviewTable->setRowHeight(row, 40);  // 固定行高
    }
}

// ============================================================================
// onReviewTableCellClicked — 表格行点击处理
// 【功能】用户点击表格某行时，打开 WordDetailDialog 查看该单词的详细信息
// 【参数】
//   row    — 被点击的行索引
//   column — 被点击的列索引（未使用）
// 【核心逻辑】
//   1. 读取被点击行的单词 ID
//   2. 构建当前表格中所有单词 ID 的列表（用于详情弹窗内部导航）
//   3. 以模态方式打开 WordDetailDialog，传入 ID 列表和当前选中索引
// ============================================================================
void PageReview::onReviewTableCellClicked(int row, int column)
{
    Q_UNUSED(column);  // 不关心点击的是哪一列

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

    // 打开模态详情对话框，传入全量 ID 列表和当前选中行位置
    WordDetailDialog *dialog = new WordDetailDialog(wordIds, row, m_userId, QString(), this);
    dialog->exec();
}
