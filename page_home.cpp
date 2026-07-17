// ===================================================================
// page_home.cpp — 首页（主页面）实现
// 功能：
//   1. 表格/卡片双视图切换展示词库单词
//   2. 搜索实时过滤 + 分页浏览（10/20/50 条每页）
//   3. 每日签到打卡
//   4. 学习统计（今日学习数、已掌握数、总词数）
//   5. 日期卡片（当前日期/星期）
//   6. 词库分类筛选
//   7. 管理员重置用户密码
//   8. DeepSeek API Key 配置持久化
// ===================================================================
#include "page_home.h"
#include "./ui_page_home.h"
#include "flowlayout.h"
#include "flashcard.h"
#include "worddetaildialog.h"
#include "usermanager.h"
#include <QDebug>
#include <QSqlQuery>
#include <QSqlError>
#include <QMessageBox>
#include <QAbstractItemView>
#include <QHeaderView>
#include <QDialog>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QFileDialog>
#include <QSettings>
#include <QDate>
#include <QLineEdit>

// ===================================================================
// 构造函数 — 初始化首页 UI、信号槽、默认视图、数据
// 【核心流程】
//   1. 配置 QTableWidget（4 列：ID/英文/中文/等级）
//   2. 配置布局自适应策略（表格和卡片互斥显示）
//   3. 绑定所有信号槽（搜索/分页/签到/视图切换等）
//   4. 初始化 FlowLayout 卡片视图
//   5. 加载 API Key（从参数或 QSettings）
//   6. 管理员按钮权限控制
//   7. 调用 refreshAll() 初始加载数据
//   8. 初始化词库分类下拉框
// ===================================================================
PageHome::PageHome(int userId, const QString &userRole, const QString &apiKey, QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::PageHome)
    , m_currentPage(1)       // 默认第 1 页
    , m_pageSize(10)         // 默认每页 10 条
    , m_userId(userId)
    , m_userRole(userRole)
    , m_viewMode(ViewMode::Table)  // 默认表格视图
{
    ui->setupUi(this);

    // ===== 首页表格初始化 =====
    ui->tableWidget->setColumnCount(4);
    ui->tableWidget->setHorizontalHeaderLabels(
        QStringList() << "ID" << "英文单词" << "中文释义" << "单词等级");
    ui->tableWidget->setColumnWidth(0, 70);
    ui->tableWidget->setColumnWidth(1, 180);
    ui->tableWidget->setColumnWidth(2, 420);
    ui->tableWidget->setColumnWidth(3, 120);
    ui->tableWidget->horizontalHeader()->setStretchLastSection(true);    // 最后一列自动填满
    ui->tableWidget->setSelectionBehavior(QAbstractItemView::SelectRows); // 整行选中
    ui->tableWidget->setEditTriggers(QAbstractItemView::NoEditTriggers);  // 禁止编辑
    ui->tableWidget->setAlternatingRowColors(true);                      // 交替行颜色
    ui->tableWidget->setShowGrid(false);                                 // 不显示网格线
    ui->tableWidget->verticalHeader()->setVisible(false);                // 隐藏行号
    ui->tableWidget->verticalHeader()->setDefaultSectionSize(34);        // 行高 34px
    ui->tableWidget->horizontalHeader()->setFixedHeight(34);             // 表头高度
    ui->tableWidget->horizontalHeader()->setDefaultAlignment(Qt::AlignCenter); // 表头居中

    // ===== 布局自适应设置 =====
    // 默认表格可见、卡片隐藏（两者通过 stretchFactor 切换占位）
    QVBoxLayout *mainLayout = qobject_cast<QVBoxLayout*>(layout());
    if (mainLayout) {
        mainLayout->setStretchFactor(ui->tableWidget, 1);       // 表格占据全部空间
        mainLayout->setStretchFactor(ui->cardScrollArea, 0);    // 卡片不占空间
    }
    ui->cardScrollArea->setVisible(false);
    ui->cardScrollArea->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);

    // ===== 信号槽绑定 =====
    // 搜索：实时文本变化触发过滤
    connect(ui->searchEdit, &QLineEdit::textChanged, this, &PageHome::onSearchTextChanged);
    // 分页按钮
    connect(ui->prevBtn, &QPushButton::clicked, this, &PageHome::onPrevClicked);
    connect(ui->nextBtn, &QPushButton::clicked, this, &PageHome::onNextClicked);
    // 每页条数下拉框
    connect(ui->pageSizeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &PageHome::onPageSizeChanged);
    // 签到按钮
    connect(ui->checkInBtn, &QPushButton::clicked, this, &PageHome::onCheckInClicked);
    // 表格行点击 → 打开单词详情弹窗
    connect(ui->tableWidget, &QTableWidget::cellClicked, this, &PageHome::onTableCellClicked);
    // 导入按钮（隐藏，通过菜单触发）
    connect(ui->importWordsBtn, &QPushButton::clicked, this, &PageHome::onImportWordsClicked);
    ui->importWordsBtn->hide();
    // 视图切换按钮（表格 ↔ 卡片）
    connect(ui->viewToggleBtn, &QPushButton::clicked, this, &PageHome::onToggleView);

    // ===== 卡片视图初始化 =====
    // FlowLayout：流式布局，水平间距 16px，垂直间距 16px，外边距 16px
    m_cardFlowLayout = new FlowLayout(ui->cardContainer, 16, 16, 16);
    ui->cardContainer->setLayout(m_cardFlowLayout);

    // ===== API Key 设置 =====
    // 优先使用传入的 apiKey，否则从 QSettings 读取
    if (!apiKey.isEmpty()) {
        ui->apiKeyEdit->setText(apiKey);
    } else {
        QSettings settings("EnglishVocabularyHelper", "xiaoxueqi791");
        ui->apiKeyEdit->setText(settings.value("deepseek/apiKey").toString());
    }
    // 编辑完成时自动持久化 API Key
    connect(ui->apiKeyEdit, &QLineEdit::editingFinished, this, [this]() {
        QSettings settings("EnglishVocabularyHelper", "xiaoxueqi791");
        settings.setValue("deepseek/apiKey", ui->apiKeyEdit->text().trimmed());
    });

    // ===== 页码跳转 =====
    // 输入页码后按回车或失焦跳转
    connect(ui->jumpSpin, &QSpinBox::editingFinished, this, &PageHome::onJumpToPage);

    // ===== 管理员按钮 =====
    // 仅 admin 角色可见「重置密码」按钮
    ui->resetPwdBtn->setVisible(m_userRole == "admin");
    connect(ui->resetPwdBtn, &QPushButton::clicked, this, &PageHome::onResetPasswordClicked);

    // ===== 刷新数据 =====
    refreshAll();

    // ===== 词库分类下拉框 =====
    initCategoryCombo();
    connect(ui->categoryCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &PageHome::onCategoryChanged);
}

// ===================================================================
// 析构函数
// ===================================================================
PageHome::~PageHome()
{
    delete ui;
}

// ===================================================================
// resizeEvent — 窗口尺寸变化时重新按比例分配表格列宽
// 【核心逻辑】按 viewport 宽度比例分配：ID 5%、单词 22%、等级 13%、释义填满剩余
// ===================================================================
void PageHome::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);

    if (!ui->tableWidget) return;

    int totalWidth = ui->tableWidget->viewport()->width();
    if (totalWidth <= 0) return;

    // 按比例分配列宽，同时设置最小宽度
    int idWidth = qMax(static_cast<int>(totalWidth * 0.05), 60);
    int wordWidth = qMax(static_cast<int>(totalWidth * 0.22), 150);
    int levelWidth = qMax(static_cast<int>(totalWidth * 0.13), 80);
    int meaningWidth = totalWidth - idWidth - wordWidth - levelWidth;  // 释义列填满剩余空间

    ui->tableWidget->setColumnWidth(0, idWidth);
    ui->tableWidget->setColumnWidth(1, wordWidth);
    ui->tableWidget->setColumnWidth(2, qMax(meaningWidth, 300));
    ui->tableWidget->setColumnWidth(3, levelWidth);
}

// ===================================================================
// getApiKey — 获取当前配置的 DeepSeek API Key
// ===================================================================
QString PageHome::getApiKey() const
{
    return ui->apiKeyEdit->text().trimmed();
}

// ===================================================================
// refreshAll — 刷新首页全部数据
// 【功能】一次性刷新表格/卡片、签到天数、学习统计、日期卡片
// ===================================================================
void PageHome::refreshAll()
{
    refreshTable();         // 刷新单词列表（表格或卡片）
    refreshCheckinCount();  // 刷新累计打卡天数
    refreshStudyStats();    // 刷新学习统计
    updateDateCard();       // 更新日期卡片
}

// ===================================================================
// populateTable — 将单词数据填充到 QTableWidget
// 【功能】遍历 words 列表，为每个词创建一行 4 列数据
// 【参数】words — 要显示的单词列表
// ===================================================================
void PageHome::populateTable(const QVector<Word> &words)
{
    ui->tableWidget->setRowCount(words.size());
    for (int i = 0; i < words.size(); ++i) {
        const Word& w = words[i];
        // 创建 QTableWidgetItem 并设置文本
        ui->tableWidget->setItem(i, 0, new QTableWidgetItem(QString::number(w.id)));
        ui->tableWidget->setItem(i, 1, new QTableWidgetItem(w.word));
        ui->tableWidget->setItem(i, 2, new QTableWidgetItem(w.meaning));
        ui->tableWidget->setItem(i, 3, new QTableWidgetItem(w.tag));
        // 设置各列对齐方式
        ui->tableWidget->item(i, 0)->setTextAlignment(Qt::AlignCenter);
        ui->tableWidget->item(i, 1)->setTextAlignment(Qt::AlignCenter);
        ui->tableWidget->item(i, 2)->setTextAlignment(Qt::AlignVCenter | Qt::AlignLeft);
        ui->tableWidget->item(i, 3)->setTextAlignment(Qt::AlignCenter);
    }
}

// ===================================================================
// refreshTable — 根据当前搜索/分页/视图模式重新加载数据
// 【核心逻辑】
//   1. 判断是否有搜索关键词 → 决定调用 getWordsPaged 还是 searchWordsPaged
//   2. 计算总页数 → 修正异常页码
//   3. 根据 m_viewMode 分别调用 populateTable / populateCards
//   4. 更新底部状态栏：总页数、当前页码、总词数、统计信息
//   5. 同步页码跳转 SpinBox 的最大值和当前值
//   6. 启用/禁用前后翻页按钮
// ===================================================================
void PageHome::refreshTable()
{
    int total = 0;
    QVector<Word> page;
    int offset = (m_currentPage - 1) * m_pageSize;  // 计算 SQL OFFSET

    if (m_searchKeyword.isEmpty()) {
        // 无搜索关键词 → 全词库分页
        total = m_wm.getWordCount();
        page  = m_wm.getWordsPaged(offset, m_pageSize);
    } else {
        // 有搜索关键词 → 搜索分页
        total = m_wm.getSearchCount(m_searchKeyword);
        page  = m_wm.searchWordsPaged(m_searchKeyword, offset, m_pageSize);
    }

    // 计算总页数并修正异常页码
    int totalPages = qMax(1, (total + m_pageSize - 1) / m_pageSize);
    if (m_currentPage > totalPages) m_currentPage = totalPages;
    if (m_currentPage < 1)          m_currentPage = 1;

    // 根据当前视图模式加载数据
    if (m_viewMode == ViewMode::Table) {
        m_currentPageWords = page;  // 缓存当前页单词（供弹窗翻页）
        populateTable(page);
    } else {
        m_currentPageWords = page;
        populateCards(page);
    }

    // 更新底部状态栏信息
    ui->totalPageValue->setText(QString::number(totalPages));           // 总页数
    ui->currentPagelValue->setText(QString::number(m_currentPage));     // 当前页码
    ui->totalWordValue->setText(QString::number(total));                // 总词数
    ui->statTotalWordsValue->setText(QString("%1 个单词").arg(total));
    ui->statPageValue->setText(QString("第 %1 / %2 页").arg(m_currentPage).arg(totalPages));
    ui->statSearchValue->setText(m_searchKeyword.isEmpty()
                                     ? "显示全部单词"
                                     : QString("搜索：%1").arg(m_searchKeyword));
    // 同步页码跳转 SpinBox（阻塞信号避免递归）
    ui->jumpSpin->blockSignals(true);
    ui->jumpSpin->setMaximum(totalPages);
    ui->jumpSpin->setValue(m_currentPage);
    ui->jumpSpin->blockSignals(false);
    // 翻页按钮启用/禁用
    ui->prevBtn->setEnabled(m_currentPage > 1);
    ui->nextBtn->setEnabled(m_currentPage < totalPages);
}

// ===================================================================
// refreshCheckinCount — 刷新累计打卡天数显示
// ===================================================================
void PageHome::refreshCheckinCount()
{
    int count = m_wm.getCheckinCount(m_userId);
    ui->checkinCountLabel->setText(QString("累计打卡：%1 天").arg(count));
}

// ===================================================================
// refreshStudyStats — 刷新学习统计（今日学习数、已掌握数）
// ===================================================================
void PageHome::refreshStudyStats()
{
    UserManager um;
    int todayCount = m_wm.getTodayStudyCount(m_userId);  // 今日学习的单词数
    int knownCount = um.getKnownCount(m_userId);          // 已掌握的单词数
    ui->statStudyTodayValue->setText(QString("%1 个单词").arg(todayCount));
    ui->statKnownValue->setText(QString("%1 个单词").arg(knownCount));
}

// ===================================================================
// updateDateCard — 更新日期卡片（日/星期/完整日期）
// 【功能】从系统获取当前日期，更新三个标签显示
// ===================================================================
void PageHome::updateDateCard()
{
    QDate today = QDate::currentDate();
    static const QString weekdays[] = {"星期一", "星期二", "星期三", "星期四", "星期五", "星期六", "星期日"};
    int dow = today.dayOfWeek();  // Qt: 1=周一, 7=周日
    ui->dateDayLabel->setText(QString::number(today.day()));         // 日（数字）
    ui->dateWeekdayLabel->setText(weekdays[dow - 1]);                // 星期几
    ui->dateFullLabel->setText(today.toString("yyyy年M月d日"));      // 完整日期
}

// ===================================================================
// onSearchTextChanged — 搜索文本框内容变化时实时过滤
// 【核心逻辑】更新 m_searchKeyword → 重置到第 1 页 → 刷新表格
// ===================================================================
void PageHome::onSearchTextChanged(const QString &text)
{
    m_searchKeyword = text.trimmed();
    m_currentPage = 1;        // 搜索时回到第一页
    refreshTable();
}

// ===================================================================
// onPrevClicked — 上一页按钮
// ===================================================================
void PageHome::onPrevClicked()
{
    if (m_currentPage > 1) {
        --m_currentPage;
        refreshTable();
    }
}

// ===================================================================
// onNextClicked — 下一页按钮
// ===================================================================
void PageHome::onNextClicked()
{
    ++m_currentPage;
    refreshTable();
}

// ===================================================================
// onPageSizeChanged — 切换每页条数
// 【核心逻辑】根据下拉框索引映射到 10/20/50 → 重置第 1 页 → 刷新
// ===================================================================
void PageHome::onPageSizeChanged(int index)
{
    static const int sizes[] = {10, 20, 50};
    if (index >= 0 && index < 3) m_pageSize = sizes[index];
    m_currentPage = 1;  // 改每页条数时回到第一页
    refreshTable();
}

// ===================================================================
// onJumpToPage — 输入页码直接跳转
// ===================================================================
void PageHome::onJumpToPage()
{
    int target = ui->jumpSpin->value();
    if (target != m_currentPage && target >= 1) {
        m_currentPage = target;
        refreshTable();
    }
}

// ===================================================================
// onCheckInClicked — 每日签到打卡
// 【核心逻辑】调用 WordManager::checkInToday → 弹提示框 → 刷新打卡天数
// ===================================================================
void PageHome::onCheckInClicked()
{
    bool ok = m_wm.checkInToday(m_userId);
    if (ok) {
        QMessageBox::information(this, "提示", "打卡成功！");
    } else {
        QMessageBox::information(this, "提示", "今天已经打过卡了！");
    }
    refreshCheckinCount();
}

// ===================================================================
// onTableCellClicked — 表格行点击处理
// 【功能】构建当前页所有单词的 ID 列表 → 打开 WordDetailDialog 弹窗（支持左右翻页）
// 【参数】row — 被点击的行号（作为初始选中索引传入弹窗）
// ===================================================================
void PageHome::onTableCellClicked(int row, int column)
{
    Q_UNUSED(column);

    // 构建当前页所有单词 ID 列表（供弹窗左右翻页导航）
    QVector<int> wordIds;
    for (const Word &w : m_currentPageWords) {
        wordIds.append(w.id);
    }

    WordDetailDialog dlg(wordIds, row, m_userId, ui->apiKeyEdit->text(), this);
    dlg.exec();
    refreshStudyStats();  // 弹窗关闭后刷新学习统计（可能添加了收藏/标记已知）
}

// ===================================================================
// showWordDetail — 打开指定单词的详细信息弹窗
// 【参数】wordId — 要查看的单词 ID
// ===================================================================
void PageHome::showWordDetail(int wordId)
{
    WordDetailDialog dlg(wordId, m_userId, ui->apiKeyEdit->text(), this);
    dlg.exec();
    refreshStudyStats();
}

// ===================================================================
// onImportWordsClicked — 导入 JSON/TXT 词库文件（替换模式）
// 【核心逻辑】与 page_import.cpp 中逻辑相同：选择文件 → 确认 → 替换 → 刷新
// ===================================================================
void PageHome::onImportWordsClicked()
{
    QString filePath = QFileDialog::getOpenFileName(this, "选择词汇文件（JSON 或 TXT）",
        QString(), "词汇文件 (*.json *.txt);;JSON文件 (*.json);;TXT文件 (*.txt);;所有文件 (*.*)");
    if (filePath.isEmpty()) return;

    int ret = QMessageBox::question(this, "确认导入",
        "导入后会清空当前词库，并使用所选文件中的单词重新生成词库。\n确定继续吗？",
        QMessageBox::Yes | QMessageBox::No);
    if (ret != QMessageBox::Yes) return;

    int count = -1;
    if (filePath.endsWith(".txt", Qt::CaseInsensitive)) {
        count = m_wm.replaceWordsFromTxt(filePath);  // TXT 格式导入
    } else {
        count = m_wm.replaceWordsFromJson(filePath); // JSON 格式导入
    }

    if (count < 0) {
        QMessageBox::warning(this, "导入失败", "文件格式不正确，或导入过程中出现错误。");
        return;
    }

    // 导入成功后重置搜索状态并刷新
    m_searchKeyword.clear();
    m_currentPage = 1;
    ui->searchEdit->clear();
    initCategoryCombo();  // 刷新词库下拉框（可能有新标签）
    refreshTable();
    QMessageBox::information(this, "导入成功", QString("已成功导入 %1 个单词。").arg(count));
}

// ===================================================================
// onToggleView — 表格视图 ↔ 卡片视图切换
// 【核心逻辑】
//   1. 通过 setVisible + setSizePolicy + setStretchFactor 实现视图切换
//   2. Table → Card: 隐藏表格、显示 cardScrollArea、重新设置拉伸因子
//   3. Card → Table: 隐藏卡片、显示表格、重新设置拉伸因子
//   4. 切换后调用 refreshTable() 重新渲染
// ===================================================================
void PageHome::onToggleView()
{
    QVBoxLayout *mainLayout = qobject_cast<QVBoxLayout*>(layout());
    if (m_viewMode == ViewMode::Table) {
        // --- 切换到卡片视图 ---
        m_viewMode = ViewMode::Card;
        ui->tableWidget->setVisible(false);
        ui->tableWidget->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
        ui->cardScrollArea->setVisible(true);
        ui->cardScrollArea->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        ui->viewToggleBtn->setText("切换表格视图");
        if (mainLayout) {
            mainLayout->setStretchFactor(ui->tableWidget, 0);
            mainLayout->setStretchFactor(ui->cardScrollArea, 1);  // 卡片占据全部空间
        }
        refreshTable();
    } else {
        // --- 切换到表格视图 ---
        m_viewMode = ViewMode::Table;
        ui->cardScrollArea->setVisible(false);
        ui->cardScrollArea->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
        ui->tableWidget->setVisible(true);
        ui->tableWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        ui->viewToggleBtn->setText("切换卡片视图");
        if (mainLayout) {
            mainLayout->setStretchFactor(ui->cardScrollArea, 0);
            mainLayout->setStretchFactor(ui->tableWidget, 1);  // 表格占据全部空间
        }
        refreshTable();
    }
}

// ===================================================================
// onCardDoubleClicked — 卡片双击处理
// 【功能】找到被双击卡片对应的单词在当前页的索引 → 打开详情弹窗
// 【参数】wordId — 被双击的单词 ID
// ===================================================================
void PageHome::onCardDoubleClicked(int wordId)
{
    // 构建当前页所有单词 ID 列表，找到当前单词的索引
    QVector<int> wordIds;
    int index = 0;
    for (int i = 0; i < m_currentPageWords.size(); ++i) {
        wordIds.append(m_currentPageWords[i].id);
        if (m_currentPageWords[i].id == wordId) {
            index = i;
        }
    }

    WordDetailDialog dlg(wordIds, index, m_userId, ui->apiKeyEdit->text(), this);
    dlg.exec();
    refreshStudyStats();
}

// ===================================================================
// populateCards — 将单词数据生成为 FlashCard 卡片
// 【功能】清空 FlowLayout → 为每个单词创建 FlashCard → 连接双击信号
// 【参数】words — 要显示的单词列表
// ===================================================================
void PageHome::populateCards(const QVector<Word> &words)
{
    m_cardFlowLayout->clear();  // 清空现有卡片
    for (const Word &word : words) {
        FlashCard *card = new FlashCard(word, ui->cardContainer);
        // FlashCard 发出 doubleClicked(wordId) 信号时转发到 onCardDoubleClicked
        connect(card, &FlashCard::doubleClicked, this, &PageHome::onCardDoubleClicked);
        m_cardFlowLayout->addWidget(card);
    }
}

// ===================================================================
// onResetPasswordClicked — 管理员重置用户密码
// 【功能】弹出对话框 → 输入用户名和新密码 → 验证 → 调用 UserManager::resetPassword
// 【核心逻辑】
//   1. 创建 QDialog，布局包含用户名输入框 + 新密码输入框（密文模式）
//   2. 确认按钮：验证输入非空且密码 ≥ 4 位 → 二次确认 → 调用 API
//   3. 成功/失败弹出对应提示
// ===================================================================
void PageHome::onResetPasswordClicked()
{
    QDialog dlg(this);
    dlg.setWindowTitle("重置用户密码");
    dlg.setFixedSize(420, 260);

    QVBoxLayout *layout = new QVBoxLayout(&dlg);
    layout->setSpacing(12);

    QLabel *infoLabel = new QLabel("请输入要重置密码的<strong>用户名</strong>和<strong>新密码</strong>：");
    infoLabel->setWordWrap(true);
    layout->addWidget(infoLabel);

    QHBoxLayout *userLayout = new QHBoxLayout();
    QLabel *userLabel = new QLabel("用户名：");
    userLabel->setFixedWidth(60);
    QLineEdit *userEdit = new QLineEdit();
    userEdit->setPlaceholderText("输入要重置的用户名");
    userLayout->addWidget(userLabel);
    userLayout->addWidget(userEdit);
    layout->addLayout(userLayout);

    QHBoxLayout *pwdLayout = new QHBoxLayout();
    QLabel *pwdLabel = new QLabel("新密码：");
    pwdLabel->setFixedWidth(60);
    QLineEdit *pwdEdit = new QLineEdit();
    pwdEdit->setPlaceholderText("输入新密码（至少4位）");
    pwdEdit->setEchoMode(QLineEdit::Password);  // 密文输入模式
    pwdLayout->addWidget(pwdLabel);
    pwdLayout->addWidget(pwdEdit);
    layout->addLayout(pwdLayout);

    layout->addStretch();

    QHBoxLayout *btnLayout = new QHBoxLayout();
    btnLayout->addStretch();
    QPushButton *cancelBtn = new QPushButton("取消");
    QPushButton *confirmBtn = new QPushButton("确认重置");
    confirmBtn->setStyleSheet(
        "QPushButton { background-color: #dc2626; color: #ffffff; border-radius: 6px; "
        "padding: 6px 16px; font-weight: 600; }"
        "QPushButton:hover { background-color: #b91c1c; }");
    btnLayout->addWidget(cancelBtn);
    btnLayout->addWidget(confirmBtn);
    layout->addLayout(btnLayout);

    connect(cancelBtn, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(confirmBtn, &QPushButton::clicked, &dlg, [&]() {
        QString username = userEdit->text().trimmed();
        QString newPwd = pwdEdit->text();
        if (username.isEmpty() || newPwd.isEmpty()) {
            QMessageBox::warning(&dlg, "提示", "用户名和新密码不能为空。");
            return;
        }
        if (newPwd.length() < 4) {
            QMessageBox::warning(&dlg, "提示", "密码长度不能少于4位。");
            return;
        }
        // 二次确认防止误操作
        QMessageBox::StandardButton reply = QMessageBox::question(
            &dlg, "确认操作",
            QString("确定要重置用户 <b>%1</b> 的密码吗？\n\n"
                    "重置后该用户需使用新密码登录。\n"
                    "用户的学习数据和签到记录将保持不变。").arg(username),
            QMessageBox::Yes | QMessageBox::No);
        if (reply != QMessageBox::Yes) return;

        UserManager um;
        if (um.resetPassword(username, newPwd)) {
            QMessageBox::information(&dlg, "成功",
                QString("用户 <b>%1</b> 的密码已重置成功。").arg(username));
            dlg.accept();
        } else {
            QMessageBox::warning(&dlg, "失败",
                QString("用户 <b>%1</b> 不存在，密码重置失败。").arg(username));
        }
    });
    dlg.exec();
}

// ===================================================================
// initCategoryCombo — 初始化词库分类下拉框
// 【功能】从 WordManager 获取所有不重复的标签 → 添加「全部词库」+ 各标签选项
// 【核心逻辑】每个选项的显示文本 = tag 名称，data = tag 字符串（空串 = 全部）
// ===================================================================
void PageHome::initCategoryCombo()
{
    // 获取所有词库标签（如：四级、六级、考研、托福等）
    QStringList tags = m_wm.getDistinctTags();

    ui->categoryCombo->blockSignals(true);  // 阻止信号避免触发 onCategoryChanged
    ui->categoryCombo->clear();
    ui->categoryCombo->addItem("全部词库", "");  // 空字符串 → m_wm.setTag("") 表示不筛选
    for (const QString &tag : tags) {
        ui->categoryCombo->addItem(tag, tag);
    }
    ui->categoryCombo->blockSignals(false);
}

// ===================================================================
// onCategoryChanged — 切换词库分类下拉框
// 【功能】设置 WordManager 的 tag 过滤 → 重置第 1 页 → 刷新表格
// ===================================================================
void PageHome::onCategoryChanged(int index)
{
    if (index < 0) return;
    QString tag = ui->categoryCombo->itemData(index).toString();
    m_wm.setTag(tag);  // 设置 WordManager 的标签过滤条件
    m_currentPage = 1;
    refreshTable();

    // 更新统计区「当前词库」标题
    ui->statTotalWordsTitle->setText(tag.isEmpty() ? "全部词库" : "当前词库");
}
