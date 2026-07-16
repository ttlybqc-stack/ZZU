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

PageHome::PageHome(int userId, const QString &userRole, const QString &apiKey, QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::PageHome)
    , m_currentPage(1)
    , m_pageSize(10)
    , m_userId(userId)
    , m_userRole(userRole)
    , m_viewMode(ViewMode::Table)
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
    ui->tableWidget->horizontalHeader()->setStretchLastSection(true);
    ui->tableWidget->setSelectionBehavior(QAbstractItemView::SelectRows);
    ui->tableWidget->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ui->tableWidget->setAlternatingRowColors(true);
    ui->tableWidget->setShowGrid(false);
    ui->tableWidget->verticalHeader()->setVisible(false);
    ui->tableWidget->verticalHeader()->setDefaultSectionSize(34);
    ui->tableWidget->horizontalHeader()->setFixedHeight(34);
    ui->tableWidget->horizontalHeader()->setDefaultAlignment(Qt::AlignCenter);

    // ===== 布局自适应设置 =====
    QVBoxLayout *mainLayout = qobject_cast<QVBoxLayout*>(layout());
    if (mainLayout) {
        mainLayout->setStretchFactor(ui->tableWidget, 1);
        mainLayout->setStretchFactor(ui->cardScrollArea, 0);
    }
    ui->cardScrollArea->setVisible(false);
    ui->cardScrollArea->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);

    // ===== 信号槽绑定 =====
    connect(ui->searchEdit, &QLineEdit::textChanged, this, &PageHome::onSearchTextChanged);
    connect(ui->prevBtn, &QPushButton::clicked, this, &PageHome::onPrevClicked);
    connect(ui->nextBtn, &QPushButton::clicked, this, &PageHome::onNextClicked);
    connect(ui->pageSizeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &PageHome::onPageSizeChanged);
    connect(ui->checkInBtn, &QPushButton::clicked, this, &PageHome::onCheckInClicked);
    connect(ui->tableWidget, &QTableWidget::cellClicked, this, &PageHome::onTableCellClicked);
    connect(ui->importWordsBtn, &QPushButton::clicked, this, &PageHome::onImportWordsClicked);
    ui->importWordsBtn->hide();
    connect(ui->viewToggleBtn, &QPushButton::clicked, this, &PageHome::onToggleView);

    // ===== 卡片视图初始化 =====
    m_cardFlowLayout = new FlowLayout(ui->cardContainer, 16, 16, 16);
    ui->cardContainer->setLayout(m_cardFlowLayout);

    // ===== API Key 设置 =====
    if (!apiKey.isEmpty()) {
        ui->apiKeyEdit->setText(apiKey);
    } else {
        QSettings settings("EnglishVocabularyHelper", "xiaoxueqi791");
        ui->apiKeyEdit->setText(settings.value("deepseek/apiKey").toString());
    }
    connect(ui->apiKeyEdit, &QLineEdit::editingFinished, this, [this]() {
        QSettings settings("EnglishVocabularyHelper", "xiaoxueqi791");
        settings.setValue("deepseek/apiKey", ui->apiKeyEdit->text().trimmed());
    });

    // ===== 页码跳转 =====
    connect(ui->jumpSpin, &QSpinBox::editingFinished, this, &PageHome::onJumpToPage);

    // ===== 管理员按钮 =====
    // 非管理员隐藏重置密码按钮
    ui->resetPwdBtn->setVisible(m_userRole == "admin");
    connect(ui->resetPwdBtn, &QPushButton::clicked, this, &PageHome::onResetPasswordClicked);

    // ===== 刷新数据 =====
    refreshAll();

    // ===== 词库分类下拉框 =====
    initCategoryCombo();
    connect(ui->categoryCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &PageHome::onCategoryChanged);
}

PageHome::~PageHome()
{
    delete ui;
}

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
    int meaningWidth = totalWidth - idWidth - wordWidth - levelWidth;

    ui->tableWidget->setColumnWidth(0, idWidth);
    ui->tableWidget->setColumnWidth(1, wordWidth);
    ui->tableWidget->setColumnWidth(2, qMax(meaningWidth, 300));
    ui->tableWidget->setColumnWidth(3, levelWidth);
}

QString PageHome::getApiKey() const
{
    return ui->apiKeyEdit->text().trimmed();
}

void PageHome::refreshAll()
{
    refreshTable();
    refreshCheckinCount();
    refreshStudyStats();
    updateDateCard();
}

void PageHome::populateTable(const QVector<Word> &words)
{
    ui->tableWidget->setRowCount(words.size());
    for (int i = 0; i < words.size(); ++i) {
        const Word& w = words[i];
        ui->tableWidget->setItem(i, 0, new QTableWidgetItem(QString::number(w.id)));
        ui->tableWidget->setItem(i, 1, new QTableWidgetItem(w.word));
        ui->tableWidget->setItem(i, 2, new QTableWidgetItem(w.meaning));
        ui->tableWidget->setItem(i, 3, new QTableWidgetItem(w.tag));
        ui->tableWidget->item(i, 0)->setTextAlignment(Qt::AlignCenter);
        ui->tableWidget->item(i, 1)->setTextAlignment(Qt::AlignCenter);
        ui->tableWidget->item(i, 2)->setTextAlignment(Qt::AlignVCenter | Qt::AlignLeft);
        ui->tableWidget->item(i, 3)->setTextAlignment(Qt::AlignCenter);
    }
}

void PageHome::refreshTable()
{
    int total = 0;
    QVector<Word> page;
    int offset = (m_currentPage - 1) * m_pageSize;

    if (m_searchKeyword.isEmpty()) {
        total = m_wm.getWordCount();
        page  = m_wm.getWordsPaged(offset, m_pageSize);
    } else {
        total = m_wm.getSearchCount(m_searchKeyword);
        page  = m_wm.searchWordsPaged(m_searchKeyword, offset, m_pageSize);
    }

    int totalPages = qMax(1, (total + m_pageSize - 1) / m_pageSize);
    if (m_currentPage > totalPages) m_currentPage = totalPages;
    if (m_currentPage < 1)          m_currentPage = 1;

    if (m_viewMode == ViewMode::Table) {
        m_currentPageWords = page;
        populateTable(page);
    } else {
        m_currentPageWords = page;
        populateCards(page);
    }

    ui->totalPageValue->setText(QString::number(totalPages));
    ui->currentPagelValue->setText(QString::number(m_currentPage));
    ui->totalWordValue->setText(QString::number(total));
    ui->statTotalWordsValue->setText(QString("%1 个单词").arg(total));
    ui->statPageValue->setText(QString("第 %1 / %2 页").arg(m_currentPage).arg(totalPages));
    ui->statSearchValue->setText(m_searchKeyword.isEmpty()
                                     ? "显示全部单词"
                                     : QString("搜索：%1").arg(m_searchKeyword));
    ui->jumpSpin->blockSignals(true);
    ui->jumpSpin->setMaximum(totalPages);
    ui->jumpSpin->setValue(m_currentPage);
    ui->jumpSpin->blockSignals(false);
    ui->prevBtn->setEnabled(m_currentPage > 1);
    ui->nextBtn->setEnabled(m_currentPage < totalPages);
}

void PageHome::refreshCheckinCount()
{
    int count = m_wm.getCheckinCount(m_userId);
    ui->checkinCountLabel->setText(QString("累计打卡：%1 天").arg(count));
}

void PageHome::refreshStudyStats()
{
    UserManager um;
    int todayCount = m_wm.getTodayStudyCount(m_userId);
    int knownCount = um.getKnownCount(m_userId);
    ui->statStudyTodayValue->setText(QString("%1 个单词").arg(todayCount));
    ui->statKnownValue->setText(QString("%1 个单词").arg(knownCount));
}

void PageHome::updateDateCard()
{
    QDate today = QDate::currentDate();
    static const QString weekdays[] = {"星期一", "星期二", "星期三", "星期四", "星期五", "星期六", "星期日"};
    int dow = today.dayOfWeek();
    ui->dateDayLabel->setText(QString::number(today.day()));
    ui->dateWeekdayLabel->setText(weekdays[dow - 1]);
    ui->dateFullLabel->setText(today.toString("yyyy年M月d日"));
}

void PageHome::onSearchTextChanged(const QString &text)
{
    m_searchKeyword = text.trimmed();
    m_currentPage = 1;
    refreshTable();
}

void PageHome::onPrevClicked()
{
    if (m_currentPage > 1) {
        --m_currentPage;
        refreshTable();
    }
}

void PageHome::onNextClicked()
{
    ++m_currentPage;
    refreshTable();
}

void PageHome::onPageSizeChanged(int index)
{
    static const int sizes[] = {10, 20, 50};
    if (index >= 0 && index < 3) m_pageSize = sizes[index];
    m_currentPage = 1;
    refreshTable();
}

void PageHome::onJumpToPage()
{
    int target = ui->jumpSpin->value();
    if (target != m_currentPage && target >= 1) {
        m_currentPage = target;
        refreshTable();
    }
}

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

void PageHome::onTableCellClicked(int row, int column)
{
    Q_UNUSED(column);

    // 构建当前页所有单词 ID 列表
    QVector<int> wordIds;
    for (const Word &w : m_currentPageWords) {
        wordIds.append(w.id);
    }

    WordDetailDialog dlg(wordIds, row, m_userId, ui->apiKeyEdit->text(), this);
    dlg.exec();
    refreshStudyStats();
}

void PageHome::showWordDetail(int wordId)
{
    WordDetailDialog dlg(wordId, m_userId, ui->apiKeyEdit->text(), this);
    dlg.exec();
    refreshStudyStats();
}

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
        count = m_wm.replaceWordsFromTxt(filePath);
    } else {
        count = m_wm.replaceWordsFromJson(filePath);
    }

    if (count < 0) {
        QMessageBox::warning(this, "导入失败", "文件格式不正确，或导入过程中出现错误。");
        return;
    }

    m_searchKeyword.clear();
    m_currentPage = 1;
    ui->searchEdit->clear();
    initCategoryCombo();  // 刷新词库下拉框
    refreshTable();
    QMessageBox::information(this, "导入成功", QString("已成功导入 %1 个单词。").arg(count));
}

void PageHome::onToggleView()
{
    QVBoxLayout *mainLayout = qobject_cast<QVBoxLayout*>(layout());
    if (m_viewMode == ViewMode::Table) {
        m_viewMode = ViewMode::Card;
        ui->tableWidget->setVisible(false);
        ui->tableWidget->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
        ui->cardScrollArea->setVisible(true);
        ui->cardScrollArea->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        ui->viewToggleBtn->setText("切换表格视图");
        if (mainLayout) {
            mainLayout->setStretchFactor(ui->tableWidget, 0);
            mainLayout->setStretchFactor(ui->cardScrollArea, 1);
        }
        refreshTable();
    } else {
        m_viewMode = ViewMode::Table;
        ui->cardScrollArea->setVisible(false);
        ui->cardScrollArea->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Ignored);
        ui->tableWidget->setVisible(true);
        ui->tableWidget->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
        ui->viewToggleBtn->setText("切换卡片视图");
        if (mainLayout) {
            mainLayout->setStretchFactor(ui->cardScrollArea, 0);
            mainLayout->setStretchFactor(ui->tableWidget, 1);
        }
        refreshTable();
    }
}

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

void PageHome::populateCards(const QVector<Word> &words)
{
    m_cardFlowLayout->clear();
    for (const Word &word : words) {
        FlashCard *card = new FlashCard(word, ui->cardContainer);
        connect(card, &FlashCard::doubleClicked, this, &PageHome::onCardDoubleClicked);
        m_cardFlowLayout->addWidget(card);
    }
}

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
    pwdEdit->setEchoMode(QLineEdit::Password);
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

void PageHome::initCategoryCombo()
{
    // 获取所有词库标签
    QStringList tags = m_wm.getDistinctTags();

    ui->categoryCombo->blockSignals(true);
    ui->categoryCombo->clear();
    ui->categoryCombo->addItem("全部词库", "");  // 空字符串表示不筛选
    for (const QString &tag : tags) {
        ui->categoryCombo->addItem(tag, tag);
    }
    ui->categoryCombo->blockSignals(false);
}

void PageHome::onCategoryChanged(int index)
{
    if (index < 0) return;
    QString tag = ui->categoryCombo->itemData(index).toString();
    m_wm.setTag(tag);
    m_currentPage = 1;
    refreshTable();

    // 更新「当前词库」卡片显示
    ui->statTotalWordsTitle->setText(tag.isEmpty() ? "全部词库" : "当前词库");
}
