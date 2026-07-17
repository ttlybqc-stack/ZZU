// ===================================================================
// page_quiz.cpp — 单词测试页实现
// 功能：
//   1. 选题模式（四选一）与拼写题模式（输入英文拼写）
//   2. 每轮 10 题，优先出不认识的词，支持词库标签过滤
//   3. QTimer 15 秒倒计时，超时自动判错，进度条蓝→红渐变
//   4. 实时反馈（正确绿色/错误红色高亮）+ 连击计数
//   5. 结果页：CircularProgress 环形正确率图 + 得分/用时 + 成就评价
//   6. 交互式错题回顾表格，点击打开 WordDetailDialog
//   7. 键盘快捷键：A/B/C/D 选择，Enter/Space 确认/下一题，S 跳过
//   8. 结束测试按钮 + 结果持久化到 quiz_history 表
// ===================================================================
#include "page_quiz.h"
#include "ui_page_quiz.h"
#include "usermanager.h"
#include "wordmanager.h"
#include "worddetaildialog.h"
#include "circularprogress.h"
#include "flowlayout.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QSqlQuery>
#include <QSqlError>
#include <QDebug>
#include <QRandomGenerator>
#include <QSet>
#include <QDateTime>
#include <QHeaderView>
#include <QKeyEvent>
#include <QGraphicsDropShadowEffect>
#include <QSettings>
#include <algorithm>
#include <QMessageBox>

// ===================================================================
// 构造函数 — 初始化测试页面、收集 UI 子控件、绑定信号、配置词库选择卡
// 【核心流程】
//   1. 加载 .ui 文件
//   2. setupUI() 收集所有子控件指针、替换正确率卡片为 CircularProgress
//   3. 创建 QTimer（每秒触发），连接 onTimerTick
//   4. 绑定选择题按钮、底部按钮、结果页按钮信号
//   5. 创建词库选择卡片（FlowLayout 流式布局 + 全选/取消全选按钮）
//   6. 添加阴影效果和结束测试按钮
//   7. 设置键盘焦点策略
// ===================================================================
PageQuiz::PageQuiz(int userId, QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::PageQuiz)
    , m_userId(userId)
{
    ui->setupUi(this);

    // ===== 初始化 UI 成员指针 =====
    setupUI();

    // ===== 计时器：每秒触发一次 =====
    m_timer = new QTimer(this);
    m_timer->setInterval(1000);
    connect(m_timer, &QTimer::timeout, this, &PageQuiz::onTimerTick);

    // ===== 收集选择题的 4 个选项按钮（来自 .ui 文件）=====
    m_optBtns[0] = ui->optBtn0;
    m_optBtns[1] = ui->optBtn1;
    m_optBtns[2] = ui->optBtn2;
    m_optBtns[3] = ui->optBtn3;

    // ===== 连接信号 =====
    // 4 个选择题选项按钮的点击信号
    for (int i = 0; i < 4; ++i) {
        connect(m_optBtns[i], &QPushButton::clicked, this, [this, i]() {
            onOptionClicked(i);
        });
    }

    // 开始按钮
    connect(ui->startBtn, &QPushButton::clicked, this, &PageQuiz::onStartClicked);
    // 操作按钮（根据题型变化：确认答案 / 提交答案）
    connect(ui->actionBtn, &QPushButton::clicked, this, [this]() {
        if (m_isChoice) {
            onConfirmClicked();   // 选择题 → 确认答案
        } else {
            onSubmitClicked();    // 拼写题 → 提交答案
        }
    });
    connect(ui->skipBtn, &QPushButton::clicked, this, &PageQuiz::onSkipClicked);
    connect(ui->nextBtn, &QPushButton::clicked, this, &PageQuiz::onNextClicked);

    // 结果页按钮
    connect(ui->viewMistakesBtn, &QPushButton::clicked, this, &PageQuiz::onViewMistakesClicked);
    connect(ui->retryBtn, &QPushButton::clicked, this, &PageQuiz::onRetryClicked);
    connect(ui->homeBtn, &QPushButton::clicked, this, &PageQuiz::onHomeClicked);

    // 错题表格行点击 → 打开 WordDetailDialog
    connect(ui->mistakeTable, &QTableWidget::cellClicked, this, &PageQuiz::onMistakeCellClicked);

    // 拼写输入框按回车提交（仅限未作答时）
    connect(ui->spellingInput, &QLineEdit::returnPressed, this, [this]() {
        if (!m_isAnswered) {
            onSubmitClicked();
        }
    });

    // 启用键盘焦点（响应 keyPressEvent）
    setFocusPolicy(Qt::StrongFocus);
}

PageQuiz::~PageQuiz()
{
    delete ui;
}

// ===================================================================
// setupUI — 收集所有 UI 子控件指针、配置界面细节
// 【核心逻辑】
//   1. 从 .ui 文件获取各个子控件的指针
//   2. 将正确率卡片（accuracyCard）中的默认内容替换为 CircularProgress 环形图
//   3. 添加阴影效果（QGraphicsDropShadowEffect）提升层次感
//   4. 构建词库选择卡片：FlowLayout 流式布局 + 全选/取消全选按钮
//   5. 添加结束测试按钮到答题页底部
//   6. 设置所有按钮的手型光标
//   7. 初始化可见状态：仅开始页可见
// ===================================================================
void PageQuiz::setupUI()
{
    // ===== 开始页 =====
    m_modeCombo = ui->modeCombo;
    m_startBtn = ui->startBtn;

    // ===== 答题页头部 =====
    m_quizTypeLabel = ui->quizTypeLabel;
    m_progressBar = ui->progressBar;
    m_progressLabel = ui->progressLabel;
    m_streakLabel = ui->streakLabel;
    m_timerBar = ui->timerBar;

    // ===== 单词卡片 =====
    m_wordLabel = ui->wordLabel;
    m_phoneticLabel = ui->phoneticLabel;
    m_tagLabel = ui->tagLabel;

    // ===== 选择题区域 =====
    m_choiceArea = ui->choiceArea;
    m_optBtns[0] = ui->optBtn0;
    m_optBtns[1] = ui->optBtn1;
    m_optBtns[2] = ui->optBtn2;
    m_optBtns[3] = ui->optBtn3;

    // ===== 拼写题区域 =====
    m_spellingArea = ui->spellingArea;
    m_spellingInput = ui->spellingInput;

    // ===== 反馈区 =====
    m_feedbackArea = ui->feedbackArea;
    m_feedbackLabel = ui->feedbackLabel;

    // ===== 底部按钮 =====
    m_skipBtn = ui->skipBtn;
    m_actionBtn = ui->actionBtn;
    m_nextBtn = ui->nextBtn;

    // ===== 结果页 — 替换默认 QWidget 为 CircularProgress 环形图 =====
    QWidget *accuracyCard = ui->accuracyCard;
    QVBoxLayout *oldLayout = qobject_cast<QVBoxLayout*>(accuracyCard->layout());
    if (oldLayout) {
        // 清空旧卡片中的默认子控件
        QLayoutItem *item;
        while ((item = oldLayout->takeAt(0)) != nullptr) {
            delete item->widget();
            delete item;
        }
        // 创建自定义 CircularProgress 环形进度图
        m_circularProgress = new CircularProgress(accuracyCard);
        m_circularProgress->setMinimumSize(130, 130);
        oldLayout->addWidget(m_circularProgress, 0, Qt::AlignCenter);
    }

    // ===== 添加阴影效果（提升 UI 层次感）=====
    // Lambda：为指定 Widget 添加 QGraphicsDropShadowEffect
    auto addShadow = [](QWidget *w, int blur = 12, QColor color = QColor(0, 0, 0, 25)) {
        auto *shadow = new QGraphicsDropShadowEffect(w);
        shadow->setBlurRadius(blur);
        shadow->setOffset(0, 2);
        shadow->setColor(color);
        w->setGraphicsEffect(shadow);
    };
    addShadow(ui->modeCard, 10);

    // ===== 词库选择卡片（带 FlowLayout 流式布局的可多选标签）=====
    {
        WordManager wm;
        QStringList allTags = wm.getDistinctTags();
        if (allTags.isEmpty()) {
            // 如果数据库中没有标签，使用默认列表
            allTags = {"基础", "四级", "六级", "考研", "高考", "托福", "雅思",
                       "GRE", "SAT", "GMAT", "专四", "专八", "中考",
                       "人教版初中", "人教版小学", "人教版高中",
                       "北师大高中", "外研社初中", "BEC商务英语"};
        }

        auto *startLayout = qobject_cast<QVBoxLayout*>(ui->startPage->layout());
        if (startLayout) {
            // 查找开始按钮在布局中的位置，将词库卡片插入到按钮上方
            int insertPos = -1;
            for (int i = 0; i < startLayout->count(); ++i) {
                if (startLayout->itemAt(i)->widget() == ui->startBtn) {
                    insertPos = i;
                    break;
                }
            }

            m_tagCard = new QWidget();
            m_tagCard->setObjectName("tagCard");
            m_tagCard->setStyleSheet(
                "QWidget#tagCard {"
                "  background-color: #ffffff;"
                "  border: 1.5px solid #e2e8f0;"
                "  border-radius: 14px;"
                "}"
            );
            auto *cardLayout = new QVBoxLayout(m_tagCard);
            cardLayout->setSpacing(10);
            cardLayout->setContentsMargins(16, 12, 16, 12);

            // 标题行：📚 选择词库 + 全选按钮
            auto *headerLayout = new QHBoxLayout();
            auto *tagTitleLabel = new QLabel("📚 选择词库");
            tagTitleLabel->setStyleSheet("font-size: 14px; font-weight: 700; color: #1e293b;");
            auto *selectAllBtn = new QPushButton("全选");
            selectAllBtn->setFixedHeight(28);
            selectAllBtn->setCursor(Qt::PointingHandCursor);
            selectAllBtn->setStyleSheet(
                "QPushButton {"
                "  background-color: #eef2ff;"
                "  color: #4f46e5;"
                "  border: 1px solid #c7d2fe;"
                "  border-radius: 8px;"
                "  font-size: 12px;"
                "  font-weight: 600;"
                "  padding: 0 16px;"
                "}"
                "QPushButton:hover { background-color: #e0e7ff; }"
            );
            headerLayout->addWidget(tagTitleLabel);
            headerLayout->addStretch();
            headerLayout->addWidget(selectAllBtn);
            cardLayout->addLayout(headerLayout);

            // 标签流式布局区域
            auto *flowWidget = new QWidget();
            auto *flow = new FlowLayout(flowWidget, 0, 6, 6);
            m_tagBtns.clear();
            for (const QString &tag : allTags) {
                auto *btn = new QPushButton(tag);
                btn->setCheckable(true);    // 可选中/取消选中
                btn->setChecked(false);     // 默认未选中
                btn->setCursor(Qt::PointingHandCursor);
                btn->setStyleSheet(
                    "QPushButton {"
                    "  background-color: #f8fafc;"
                    "  color: #475569;"
                    "  border: 1.5px solid #e2e8f0;"
                    "  border-radius: 10px;"
                    "  font-size: 12px;"
                    "  font-weight: 600;"
                    "  padding: 6px 14px;"
                    "}"
                    "QPushButton:hover { border-color: #6366f1; color: #4f46e5; }"
                    "QPushButton:checked {"
                    "  background-color: #eef2ff;"
                    "  border-color: #6366f1;"
                    "  color: #4338ca;"
                    "}"
                );
                m_tagBtns.append(btn);
                flow->addWidget(btn);

                // 每个标签按钮切换时更新全选按钮文字
                connect(btn, &QPushButton::toggled, this, [this, selectAllBtn]() {
                    int checked = 0;
                    for (auto *b : m_tagBtns) {
                        if (b->isChecked()) checked++;
                    }
                    selectAllBtn->setText(checked == m_tagBtns.size() ? "取消全选" : "全选");
                    // 同步更新内存中的选择状态
                    syncSelectedTags();
                });
            }
            cardLayout->addWidget(flowWidget);
            addShadow(m_tagCard, 10);

            // 全选/取消全选逻辑
            connect(selectAllBtn, &QPushButton::clicked, this, [this]() {
                bool allChecked = true;
                for (auto *b : m_tagBtns) {
                    if (!b->isChecked()) { allChecked = false; break; }
                }
                // 全选时全部取消，非全选时全部选中
                for (auto *b : m_tagBtns) {
                    b->setChecked(!allChecked);
                }
                syncSelectedTags();
            });

            // 将词库卡片插入到开始按钮之前
            if (insertPos >= 0) {
                startLayout->insertWidget(insertPos, m_tagCard);
            }
        }
    }

    // 为答题卡和结果卡添加阴影
    addShadow(ui->wordCard, 14, QColor(100, 100, 140, 20));
    addShadow(ui->scoreCard, 10);
    addShadow(ui->accuracyCard, 10);
    addShadow(ui->timeCard, 10);
    addShadow(ui->mistakeArea, 10);

    // ===== 结束测试按钮（答题页底部，红色警告样式）=====
    m_endTestBtn = new QPushButton("结束测试");
    m_endTestBtn->setMinimumSize(100, 44);
    m_endTestBtn->setCursor(Qt::PointingHandCursor);
    m_endTestBtn->setStyleSheet(
        "QPushButton {"
        "  background-color: #fef2f2;"
        "  color: #dc2626;"
        "  border: 1.5px solid #fca5a5;"
        "  border-radius: 10px;"
        "  font-size: 13px;"
        "  font-weight: 600;"
        "  padding: 0 16px;"
        "}"
        "QPushButton:hover {"
        "  background-color: #fee2e2;"
        "  border-color: #ef4444;"
        "}"
    );
    // 插入到答题页底部布局的最左侧
    auto *footerLayout = qobject_cast<QHBoxLayout*>(ui->quizFooter->layout());
    if (footerLayout) {
        footerLayout->insertWidget(0, m_endTestBtn);
    }
    connect(m_endTestBtn, &QPushButton::clicked, this, &PageQuiz::onEndTestClicked);

    // 为所有交互按钮设置手型光标
    ui->skipBtn->setCursor(Qt::PointingHandCursor);
    ui->actionBtn->setCursor(Qt::PointingHandCursor);
    ui->nextBtn->setCursor(Qt::PointingHandCursor);
    for (int i = 0; i < 4; ++i) {
        m_optBtns[i]->setCursor(Qt::PointingHandCursor);
    }

    // ===== 收集结果页控件指针 =====
    m_resultTitleLabel = ui->resultTitleLabel;
    m_resultEmojiLabel = ui->resultEmojiLabel;
    m_scoreValueLabel = ui->scoreValueLabel;
    m_timeValueLabel = ui->timeValueLabel;
    m_mistakeTable = ui->mistakeTable;
    m_mistakeTitleLabel = ui->mistakeTitleLabel;
    m_viewMistakesBtn = ui->viewMistakesBtn;
    m_retryBtn = ui->retryBtn;
    m_homeBtn = ui->homeBtn;

    // 初始状态：仅开始页（索引 0）可见，隐藏连击和计时器
    ui->stackedWidget->setCurrentIndex(0);
    m_streakLabel->setVisible(false);
    m_timerBar->setVisible(false);
}

// ===================================================================
// refresh — 当切换到测试页面时调用，刷新状态
// 【核心逻辑】
//   如果正在答题（页面索引 1）→ 保持进度，恢复计时器/连击显示
//   如果正在结果页（页面索引 2）→ 保持不动
//   否则 → 停止计时器、回到开始页、恢复词库选择状态
// ===================================================================
void PageQuiz::refresh()
{
    // 如果答题已进行中（答题页或结果页），保持进度不重置
    int cur = ui->stackedWidget->currentIndex();
    if (cur == 1 || cur == 2) {
        if (cur == 1) {
            // 恢复计时器和连击的可见状态
            m_timerBar->setVisible(m_timer->isActive());
            m_streakLabel->setVisible(true);
        }
        return;
    }

    stopTimer();
    m_timerBar->setVisible(false);
    m_streakLabel->setVisible(false);

    // 返回开始页时恢复词库选择状态（从 m_selectedTags 恢复到按钮）
    if (!m_tagBtns.isEmpty()) {
        for (auto *btn : m_tagBtns) {
            btn->setChecked(m_selectedTags.contains(btn->text()));
        }
    }

    ui->stackedWidget->setCurrentIndex(0);
}

// ===================================================================
// keyPressEvent — 键盘事件处理，实现快捷键答题
// 【快捷键映射】
//   选择题未作答：A/B/C/D 或 1/2/3/4 → 选中选项；S → 跳过；Enter → 确认
//   拼写题：Escape → 跳过（输入已有焦点处理）
//   已作答：Enter/Space → 下一题
// ===================================================================
void PageQuiz::keyPressEvent(QKeyEvent *event)
{
    int currentPage = ui->stackedWidget->currentIndex();

    if (currentPage == 1) {  // 仅在答题页响应键盘事件
        // 未作答时的快捷键
        if (!m_isAnswered) {
            if (m_isChoice) {
                // 选择题：A/B/C/D 或 1/2/3/4 映射到选项 0/1/2/3
                switch (event->key()) {
                case Qt::Key_A: case Qt::Key_1: onOptionClicked(0); return;
                case Qt::Key_B: case Qt::Key_2: onOptionClicked(1); return;
                case Qt::Key_C: case Qt::Key_3: onOptionClicked(2); return;
                case Qt::Key_D: case Qt::Key_4: onOptionClicked(3); return;
                case Qt::Key_S: onSkipClicked(); return;  // S → 跳过
                default: break;
                }
            } else {
                // 拼写题：Escape → 跳过（输入焦点在 QLineEdit 上）
                if (event->key() == Qt::Key_Escape) { onSkipClicked(); return; }
            }

            // Enter → 确认/提交（选择题需有选项选中才有效）
            if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
                if (m_isChoice && m_selectedOption >= 0) {
                    onConfirmClicked();
                }
                return;
            }
        } else {
            // 已作答：Enter/Space → 进入下一题
            if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter ||
                event->key() == Qt::Key_Space) {
                onNextClicked();
                return;
            }
        }
    }

    QWidget::keyPressEvent(event);
}

// ===================================================================
// syncSelectedTags — 将词库标签按钮的选中状态同步到 m_selectedTags
// ===================================================================
void PageQuiz::syncSelectedTags()
{
    m_selectedTags.clear();
    for (const auto *btn : m_tagBtns) {
        if (btn->isChecked()) {
            m_selectedTags.append(btn->text());
        }
    }
}

// ===================================================================
// loadQuestions — 加载题目列表（10 道题）
// 【核心逻辑】支持两种模式：
//   A. 全选/无筛选：
//      1. 优先获取用户不认识的单词（getUnknownWords）
//      2. 不够 10 道则从全部词库随机补足（排除已有 ID）
//      3. 打乱顺序
//   B. 按标签筛选：
//      1. 遍历每个选中标签的不认识单词，去重收集
//      2. 不够 10 道则从选中标签中随机补足
//      3. 打乱顺序
//   最后清空每道题的选项缓存（m_choiceOptions/m_correctOption）
// ===================================================================
void PageQuiz::loadQuestions()
{
    m_questions.clear();
    m_wrongWords.clear();

    WordManager wm;

    // 判断是否全选（无过滤）：空或全选 = 不设标签限制
    bool allSelected = (m_selectedTags.isEmpty() || m_selectedTags.size() == m_tagBtns.size());

    if (allSelected) {
        // ==== 模式 A：全局词库（优先不认识词）====
        QVector<Word> unknownWords = wm.getUnknownWords(m_userId, m_totalQuestions);

        // 如果不够，从全部词库随机补足（排除已有单词 ID）
        if (unknownWords.size() < m_totalQuestions) {
            QVector<int> existingIds;
            for (const Word &w : unknownWords) {
                existingIds.append(w.id);
            }
            int needCount = m_totalQuestions - unknownWords.size();
            QVector<Word> extraWords = wm.getRandomWordsExclude(needCount, existingIds);
            unknownWords.append(extraWords);
        }

        // 打乱顺序，避免固定出题顺序
        std::shuffle(unknownWords.begin(), unknownWords.end(),
                     *QRandomGenerator::global());

        m_questions = unknownWords.mid(0, m_totalQuestions);
    } else {
        // ==== 模式 B：按选中词库标签过滤 =====
        QSet<int> usedIds;
        QVector<Word> pooled;

        // 从各选中词库收集不认识的单词（去重）
        for (const QString &tag : m_selectedTags) {
            wm.setTag(tag);
            QVector<Word> tagWords = wm.getUnknownWords(m_userId, m_totalQuestions);
            for (const Word &w : tagWords) {
                if (!usedIds.contains(w.id)) {
                    pooled.append(w);
                    usedIds.insert(w.id);
                }
            }
        }

        // 如果不够，从选中词库随机补足
        if (pooled.size() < m_totalQuestions) {
            QVector<int> excludeIds;
            for (int id : usedIds) excludeIds.append(id);
            int need = m_totalQuestions - pooled.size();

            for (const QString &tag : m_selectedTags) {
                if (pooled.size() >= m_totalQuestions) break;
                wm.setTag(tag);
                QVector<Word> fillWords = wm.getRandomWordsExclude(need + 5, excludeIds);
                for (const Word &w : fillWords) {
                    if (!usedIds.contains(w.id)) {
                        pooled.append(w);
                        usedIds.insert(w.id);
                        if (pooled.size() >= m_totalQuestions) break;
                    }
                }
            }
        }

        std::shuffle(pooled.begin(), pooled.end(), *QRandomGenerator::global());
        m_questions = pooled.mid(0, m_totalQuestions);
    }

    // 预清空每道题的选项缓存（首次显示时按需生成）
    for (int i = 0; i < m_questions.size(); ++i) {
        m_choiceOptions[i].clear();
        m_correctOption[i].clear();
    }
}

// ===================================================================
// showQuestion — 显示第 index 题（通用入口）
// 【功能】更新进度条、设置单词卡片、切换题型区域、重置反馈和按钮状态
// 【核心流程】
//   1. 检查 index 是否越界 → 越界则调用 finishQuiz
//   2. 重置答题状态（m_isAnswered, m_selectedOption 等）
//   3. 更新进度条和进度文字
//   4. 设置单词卡片：选择题显示英文，拼写题显示中文
//   5. 切换选择/拼写区域可见性
//   6. 隐藏反馈区，重置按钮文字和状态
//   7. 调用具体题型渲染函数 + 启动计时器
// ===================================================================
void PageQuiz::showQuestion(int index)
{
    if (index >= m_questions.size()) {
        finishQuiz();
        return;
    }

    // 重置答题状态
    m_isAnswered = false;
    m_selectedOption = -1;
    m_correctOptIndex = -1;

    // 更新进度
    m_progressBar->setValue(index);
    m_progressLabel->setText(QString("%1/%2").arg(index + 1).arg(m_questions.size()));

    // 设置单词卡片：选择题显示英文 + 音标，拼写题显示中文 + 提示
    const Word &word = m_questions[index];
    m_wordLabel->setText(m_isChoice ? word.word : word.meaning);
    m_phoneticLabel->setText(m_isChoice ? word.phonetic : "请输入对应的英文单词");
    m_tagLabel->setText(word.tag.isEmpty() ? "" : word.tag);

    // 切换题型区域可见性
    m_choiceArea->setVisible(m_isChoice);
    m_spellingArea->setVisible(!m_isChoice);

    // 隐藏反馈区
    m_feedbackArea->setVisible(false);

    // 重置底部按钮状态
    m_actionBtn->setEnabled(false);  // 未选中选项时禁用
    m_actionBtn->setText(m_isChoice ? "确认答案" : "提交答案");
    m_actionBtn->setVisible(true);
    m_skipBtn->setEnabled(true);
    m_nextBtn->setVisible(false);

    // 渲染具体题型
    if (m_isChoice) {
        showChoiceQuestion(index);
    } else {
        showSpellingQuestion(index);
    }

    // 启动每题 15 秒倒计时
    startTimer();
}

// ===================================================================
// showChoiceQuestion — 渲染选择题（四选一）
// 【核心逻辑】
//   1. 如果该题选项未缓存 → 生成：
//      a. 获取 3 个随机干扰词（排除当前词 ID）
//      b. 构建 4 个中文释义选项（含正确答案）
//      c. 不足 4 个时继续补足
//      d. 打乱选项顺序，记录正确选项的索引
//      e. 缓存到 m_choiceOptions[index] 和 m_correctOption[index]
//   2. 设置 4 个按钮文字（A. xxx ~ D. xxx）和默认样式
//   3. m_correctOptIndex = 缓存中的正确索引
// ===================================================================
void PageQuiz::showChoiceQuestion(int index)
{
    const Word &currentWord = m_questions[index];

    // 如果该题还没生成过选项，则按需生成（缓存机制）
    if (m_choiceOptions[index].isEmpty()) {
        WordManager wm;
        QVector<int> excludeIds = {currentWord.id};
        QVector<Word> distractors = wm.getRandomWordsExclude(3, excludeIds);

        // 构建选项列表：第一个是正确答案（当前词的释义）
        QStringList options;
        options << currentWord.meaning;
        QSet<QString> usedMeanings;
        usedMeanings.insert(currentWord.meaning);

        // 从干扰词中取释义加入选项（去重）
        for (const Word &d : distractors) {
            if (!usedMeanings.contains(d.meaning)) {
                options << d.meaning;
                usedMeanings.insert(d.meaning);
            }
        }

        // 补充不足的选项
        if (options.size() < 4) {
            QVector<Word> moreWords = wm.getRandomWordsExclude(6, excludeIds);
            for (const Word &d : moreWords) {
                if (!usedMeanings.contains(d.meaning) && options.size() < 4) {
                    options << d.meaning;
                    usedMeanings.insert(d.meaning);
                }
            }
        }

        while (options.size() < 4) options << "（暂无）";  // 保底
        options = options.mid(0, 4);

        // 打乱选项顺序并记录正确选项的索引
        QVector<int> indices = {0, 1, 2, 3};
        std::shuffle(indices.begin(), indices.end(), *QRandomGenerator::global());
        int correctIdx = 0;
        for (int i = 0; i < 4; ++i) {
            if (indices[i] == 0) { correctIdx = i; break; }
        }

        // 按打乱后的顺序重组选项
        QStringList shuffled;
        for (int i = 0; i < 4; ++i) shuffled << options[indices[i]];

        // 缓存
        m_choiceOptions[index] = shuffled;
        m_correctOption[index] = {correctIdx};
    }

    // 从缓存读取正确选项索引
    m_correctOptIndex = m_correctOption[index][0];

    // 设置 4 个选项按钮的文字和默认样式
    const QString letters = "ABCD";
    for (int i = 0; i < 4; ++i) {
        m_optBtns[i]->setText(QString("%1. %2").arg(letters[i]).arg(m_choiceOptions[index][i]));
        m_optBtns[i]->setChecked(false);
        m_optBtns[i]->setEnabled(true);
        m_optBtns[i]->setStyleSheet(
            "QPushButton {"
            "  background-color: #ffffff;"
            "  border: 1.5px solid #e2e8f0;"
            "  border-radius: 12px;"
            "  font-size: 15px;"
            "  font-weight: 500;"
            "  color: #334155;"
            "  text-align: left;"
            "  padding: 0 20px;"
            "}"
            "QPushButton:hover {"
            "  border-color: #6366f1;"
            "  background-color: #f8faff;"
            "}"
            "QPushButton:checked {"
            "  border: 2px solid #6366f1;"
            "  background-color: #eef2ff;"
            "  color: #4338ca;"
            "  font-weight: 700;"
            "}"
        );
    }
}

// ===================================================================
// showSpellingQuestion — 渲染拼写题
// 【功能】清空输入框、启用输入、设置焦点、设置样式
// ===================================================================
void PageQuiz::showSpellingQuestion(int /*index*/)
{
    m_spellingInput->clear();
    m_spellingInput->setEnabled(true);
    m_spellingInput->setStyleSheet(
        "QLineEdit {"
        "  background-color: #ffffff;"
        "  border: 2px solid #e2e8f0;"
        "  border-radius: 14px;"
        "  font-size: 22px;"
        "  font-weight: 600;"
        "  color: #0f172a;"
        "  padding: 0 20px;"
        "  letter-spacing: 4px;"
        "}"
        "QLineEdit:focus {"
        "  border-color: #6366f1;"
        "  background-color: #f8faff;"
        "}"
    );
    m_spellingInput->setFocus();  // 自动聚焦，方便键盘输入
}

// ===================================================================
// onOptionClicked — 选择题选项点击处理
// 【功能】记录选中选项索引、更新按钮选中状态、启用确认按钮
// ===================================================================
void PageQuiz::onOptionClicked(int index)
{
    if (m_isAnswered) return;  // 已作答不可改选
    m_selectedOption = index;

    // 高亮选中按钮，取消其他按钮
    for (int i = 0; i < 4; ++i) {
        m_optBtns[i]->setChecked(i == index);
    }
    m_actionBtn->setEnabled(true);  // 启用「确认答案」
}

// ===================================================================
// onConfirmClicked — 选择题确认答案
// 【核心逻辑】
//   1. 停止计时器，标记已作答
//   2. 判断对错，禁用所有选项按钮
//   3. 高亮：正确选项绿色、错误选择红色、其他灰色
//   4. 显示反馈（含标签/音标等拓展信息）
//   5. 更新连击计数：正确 +1，错误归零
//   6. 记录学习日志（UserManager::addStudyLog）
//   7. 切换按钮：隐藏「确认」→ 显示「下一题」
// ===================================================================
void PageQuiz::onConfirmClicked()
{
    if (m_selectedOption < 0 || m_isAnswered) return;
    m_isAnswered = true;
    stopTimer();

    const Word &currentWord = m_questions[m_currentIndex];
    bool correct = (m_selectedOption == m_correctOptIndex);

    // 禁用所有选项按钮（不允许再改选）
    for (int i = 0; i < 4; ++i) {
        m_optBtns[i]->setEnabled(false);
    }
    m_actionBtn->setEnabled(false);
    m_skipBtn->setEnabled(false);

    // 高亮正确/错误选项（绿色/红色/灰色）
    for (int i = 0; i < 4; ++i) {
        QString style;
        if (i == m_correctOptIndex) {
            // 正确选项：绿色背景 + 粗体
            style = "QPushButton {"
                    "  background-color: #d1fae5;"
                    "  border: 2.5px solid #059669;"
                    "  border-radius: 12px;"
                    "  font-size: 15px;"
                    "  color: #065f46;"
                    "  text-align: left;"
                    "  padding: 0 20px;"
                    "  font-weight: 700;"
                    "}";
        } else if (i == m_selectedOption && !correct) {
            // 选错的按钮：红色背景
            style = "QPushButton {"
                    "  background-color: #fef2f2;"
                    "  border: 2.5px solid #ef4444;"
                    "  border-radius: 12px;"
                    "  font-size: 15px;"
                    "  color: #991b1b;"
                    "  text-align: left;"
                    "  padding: 0 20px;"
                    "  font-weight: 700;"
                    "}";
        } else {
            // 其他按钮：灰色淡化
            style = "QPushButton {"
                    "  background-color: #f8fafc;"
                    "  border: 1.5px solid #e2e8f0;"
                    "  border-radius: 12px;"
                    "  font-size: 15px;"
                    "  color: #94a3b8;"
                    "  text-align: left;"
                    "  padding: 0 20px;"
                    "}";
        }
        m_optBtns[i]->setStyleSheet(style);
    }

    // 构造反馈消息（含标签和音标等拓展信息）
    QString detail = QString("【%1】%2").arg(currentWord.tag.isEmpty() ? "基础" : currentWord.tag,
                                              currentWord.phonetic);
    if (correct) {
        m_streakCount++;  // 连击 +1
        if (m_streakCount > m_maxStreak) m_maxStreak = m_streakCount;
    } else {
        m_wrongWords.append(currentWord);  // 加入错题列表
        m_streakCount = 0;                 // 连击归零
    }
    showFeedback(correct, detail);

    // 切换按钮：隐藏「确认答案」→ 显示「下一题」
    m_actionBtn->setVisible(false);
    m_nextBtn->setVisible(true);
    m_nextBtn->setText(m_currentIndex < m_questions.size() - 1 ? "下一题 →" : "查看结果 →");

    // 更新连击标签
    updateStreakLabel();

    // 记录学习日志到 study_log 表
    UserManager um;
    um.addStudyLog(m_userId, currentWord.id, correct);
}

// ===================================================================
// onSubmitClicked — 拼写题提交答案
// 【核心逻辑】与 onConfirmClicked 类似，但答题方式是输入框文字与 correctWord 比较（忽略大小写）
// ===================================================================
void PageQuiz::onSubmitClicked()
{
    if (m_isAnswered) return;
    m_isAnswered = true;
    stopTimer();

    const Word &currentWord = m_questions[m_currentIndex];
    QString userInput = m_spellingInput->text().trimmed();

    // 禁用输入框和按钮
    m_spellingInput->setEnabled(false);
    m_actionBtn->setEnabled(false);
    m_skipBtn->setEnabled(false);

    // 比较用户输入与正确答案（忽略大小写）
    bool correct = (userInput.compare(currentWord.word, Qt::CaseInsensitive) == 0);

    // 构造反馈消息
    QString detail = QString("【%1】%2").arg(currentWord.tag.isEmpty() ? "基础" : currentWord.tag,
                                              currentWord.phonetic);
    if (correct) {
        m_streakCount++;
        if (m_streakCount > m_maxStreak) m_maxStreak = m_streakCount;
    } else {
        m_spellingInput->setText(currentWord.word);  // 显示正确答案
        m_wrongWords.append(currentWord);
        m_streakCount = 0;
    }
    showFeedback(correct, detail);

    // 输入框背景色反馈（绿色/红色）
    m_spellingInput->setStyleSheet(
        QString("QLineEdit {"
                "  background-color: %1;"
                "  border: 2px solid %2;"
                "  border-radius: 10px;"
                "  font-size: 20px;"
                "  color: #111827;"
                "  padding: 0 16px;"
                "  letter-spacing: 2px;"
                "}")
            .arg(correct ? "#d1fae5" : "#fee2e2")
            .arg(correct ? "#059669" : "#ef4444")
    );

    m_actionBtn->setVisible(false);
    m_nextBtn->setVisible(true);
    m_nextBtn->setText(m_currentIndex < m_questions.size() - 1 ? "下一题 →" : "查看结果 →");

    updateStreakLabel();

    UserManager um;
    um.addStudyLog(m_userId, currentWord.id, correct);
}

// ===================================================================
// onSkipClicked — 跳过当前题（视同答错）
// 【核心逻辑】停止计时 → 将当前词加入错题 → 连击归零 → 记录错误日志 → 进入下一题
// ===================================================================
void PageQuiz::onSkipClicked()
{
    if (m_isAnswered) return;
    m_isAnswered = true;
    stopTimer();

    const Word &currentWord = m_questions[m_currentIndex];
    m_wrongWords.append(currentWord);  // 视同答错
    m_streakCount = 0;
    updateStreakLabel();

    UserManager um;
    um.addStudyLog(m_userId, currentWord.id, false);  // correct=false

    // 直接进入下一题（跳过不显示反馈）
    m_currentIndex++;
    m_isAnswered = false;  // 重置标记以便下一题
    if (m_currentIndex >= m_questions.size()) {
        finishQuiz();
    } else {
        showQuestion(m_currentIndex);
    }
}

// ===================================================================
// onNextClicked — 下一题按钮
// ===================================================================
void PageQuiz::onNextClicked()
{
    m_currentIndex++;
    m_isAnswered = false;
    if (m_currentIndex >= m_questions.size()) {
        finishQuiz();
    } else {
        showQuestion(m_currentIndex);
    }
}

// ===================================================================
// onEndTestClicked — 结束测试按钮
// 【核心逻辑】确认对话框 → 停止计时 → 清除所有答题状态 → 回到开始页 → 恢复词库选择
// ===================================================================
void PageQuiz::onEndTestClicked()
{
    QMessageBox::StandardButton reply = QMessageBox::question(
        this,
        "结束测试",
        "确定要结束测试吗？\n当前进度将不会保存。",
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No
    );
    if (reply != QMessageBox::Yes) return;

    stopTimer();

    // 清除所有答题状态
    m_questions.clear();
    m_wrongWords.clear();
    m_currentIndex = 0;
    m_correctCount = 0;
    m_streakCount = 0;
    m_maxStreak = 0;
    m_totalElapsedSeconds = 0;
    m_isAnswered = false;
    m_selectedOption = -1;

    m_timerBar->setVisible(false);
    m_streakLabel->setVisible(false);
    m_feedbackArea->setVisible(false);

    ui->stackedWidget->setCurrentIndex(0);

    // 恢复词库选择状态
    if (!m_tagBtns.isEmpty()) {
        for (auto *btn : m_tagBtns) {
            btn->setChecked(m_selectedTags.contains(btn->text()));
        }
    }
}

// ===================================================================
// showFeedback — 显示答题反馈
// 【功能】根据正确/错误设置反馈区的文字、颜色、样式
// 【参数】correct — 是否回答正确; message — 反馈文字内容
// ===================================================================
void PageQuiz::showFeedback(bool correct, const QString &message)
{
    m_feedbackArea->setVisible(true);
    m_feedbackLabel->setText(message);

    // 根据正确/错误选择颜色方案
    QString borderColor = correct ? "#059669" : "#ef4444";   // 绿色 / 红色
    QString bgColor = correct ? "#ecfdf5" : "#fef2f2";
    QString textColor = correct ? "#065f46" : "#991b1b";
    QString icon = correct ? "✅" : "❌";
    m_feedbackLabel->setStyleSheet(
        QString("font-size: 14px; font-weight: 600; color: %1;"
                "padding: 14px 18px; border-radius: 12px;"
                "background-color: %2;"
                "border: 1.5px solid %3;")
            .arg(textColor, bgColor, borderColor)
    );
}

// ===================================================================
// updateStreakLabel — 根据当前连击数更新连击标签
// 【分级显示】
//   ≥5: 🔥🔥 超级连击 xN（红色，醒目）
//   ≥3: 🔥 连击 xN（橙黄色）
//   1-2: 💪 xN（紫色，低调）
//   0:   隐藏
// ===================================================================
void PageQuiz::updateStreakLabel()
{
    if (m_streakCount >= 5) {
        m_streakLabel->setVisible(true);
        m_streakLabel->setText(QString("🔥🔥 超级连击 x%1").arg(m_streakCount));
        m_streakLabel->setStyleSheet(
            "font-size: 15px; font-weight: 800; color: #dc2626;"
            "background-color: #fef2f2;"
            "border: 1.5px solid #fca5a5;"
            "border-radius: 8px; padding: 4px 12px;"
        );
    } else if (m_streakCount >= 3) {
        m_streakLabel->setVisible(true);
        m_streakLabel->setText(QString("🔥 连击 x%1").arg(m_streakCount));
        m_streakLabel->setStyleSheet(
            "font-size: 14px; font-weight: 700; color: #f59e0b;"
            "background-color: #fffbeb;"
            "border: 1.5px solid #fcd34d;"
            "border-radius: 8px; padding: 4px 10px;"
        );
    } else if (m_streakCount > 0) {
        m_streakLabel->setVisible(true);
        m_streakLabel->setText(QString("💪 x%1").arg(m_streakCount));
        m_streakLabel->setStyleSheet(
            "font-size: 13px; font-weight: 600; color: #6366f1;"
            "background-color: #eef2ff;"
            "border: 1.5px solid #a5b4fc;"
            "border-radius: 8px; padding: 4px 10px;"
        );
    } else {
        m_streakLabel->setText("");
        m_streakLabel->setVisible(false);
    }
}

// ===================================================================
// startTimer — 启动每题 15 秒倒计时
// 【功能】重置剩余时间 → 显示进度条（蓝色渐变样式）→ 启动 QTimer
// ===================================================================
void PageQuiz::startTimer()
{
    m_timeRemaining = m_timerSeconds;
    m_timerBar->setVisible(true);
    m_timerBar->setValue(100);  // 满进度
    m_timerBar->setStyleSheet(
        "QProgressBar {"
        "  background-color: #e2e8f0;"
        "  border: none;"
        "  border-radius: 2px;"
        "}"
        "QProgressBar::chunk {"
        "  background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #6366f1, stop:1 #818cf8);"
        "  border-radius: 2px;"
        "}"
    );
    m_timer->start();
}

// ===================================================================
// stopTimer — 停止倒计时
// ===================================================================
void PageQuiz::stopTimer()
{
    m_timer->stop();
    m_timerBar->setVisible(false);
}

// ===================================================================
// onTimerTick — 每秒触发一次，处理倒计时逻辑
// 【核心逻辑】
//   1. 剩余时间 -1，总用时 +1
//   2. 时间到（≤0）：停止计时 → 自动判错 → 显示超时反馈 → 禁用作答 → 显示「下一题」
//   3. 时间 ≤5 秒：进度条颜色变红色渐变（警告效果）
//   4. 更新进度条百分比
// ===================================================================
void PageQuiz::onTimerTick()
{
    m_timeRemaining--;
    m_totalElapsedSeconds++;

    if (m_timeRemaining <= 0) {
        // 时间到 → 自动答错处理
        stopTimer();
        if (!m_isAnswered) {
            const Word &currentWord = m_questions[m_currentIndex];
            m_wrongWords.append(currentWord);
            m_streakCount = 0;
            updateStreakLabel();

            UserManager um;
            um.addStudyLog(m_userId, currentWord.id, false);

            m_isAnswered = true;

            // 显示超时反馈
            m_feedbackArea->setVisible(true);
            QString msg = QString("⏰ 时间到！\"%1\" = %2")
                              .arg(currentWord.word, currentWord.meaning);
            m_feedbackLabel->setText(msg);
            m_feedbackLabel->setStyleSheet(
                "font-size: 14px; font-weight: 600; color: #991b1b;"
                "padding: 14px 18px; border-radius: 12px;"
                "background-color: #fef2f2;"
                "border: 1.5px solid #ef4444;"
            );

            m_actionBtn->setVisible(false);
            m_skipBtn->setEnabled(false);

            // 禁用选项/输入框
            if (m_isChoice) {
                for (int i = 0; i < 4; ++i) {
                    m_optBtns[i]->setEnabled(false);
                }
            } else {
                m_spellingInput->setEnabled(false);
                m_spellingInput->setText(currentWord.word);  // 显示正确答案
            }

            m_nextBtn->setVisible(true);
            m_nextBtn->setText(m_currentIndex < m_questions.size() - 1 ? "下一题 →" : "查看结果 →");
        }
        return;
    }

    // 更新进度条百分比
    int percent = m_timeRemaining * 100 / m_timerSeconds;
    m_timerBar->setValue(percent);

    // 时间不足 5 秒时变红色（带渐变效果）
    if (m_timeRemaining <= 5) {
        m_timerBar->setStyleSheet(
            "QProgressBar {"
            "  background-color: #fef2f2;"
            "  border: none;"
            "  border-radius: 2px;"
            "}"
            "QProgressBar::chunk {"
            "  background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #ef4444, stop:1 #f87171);"
            "  border-radius: 2px;"
            "}"
        );
    }
}

// ===================================================================
// onStartClicked — 「开始测试」按钮点击
// 【核心逻辑】
//   1. 读取题型下拉框选择（0=选择题, 1=拼写题）
//   2. 收集选中的词库标签列表并持久化到 QSettings
//   3. 加载题目（loadQuestions）
//   4. 重置所有答题状态
//   5. 切换到答题页（stackedWidget index 1）
//   6. 显示第一题（showQuestion(0)）
// ===================================================================
void PageQuiz::onStartClicked()
{
    // 读取题型选择
    m_isChoice = (ui->modeCombo->currentIndex() == 0);

    // 更新题型标签
    ui->quizTypeLabel->setText(m_isChoice ? "📝 选择题" : "✏️ 拼写题");

    // 收集选中的词库标签
    m_selectedTags.clear();
    for (auto *btn : m_tagBtns) {
        if (btn->isChecked()) {
            m_selectedTags.append(btn->text());
        }
    }
    // 保存偏好到 QSettings
    QSettings settings("zzU", "PageQuiz");
    settings.setValue("selectedTags", m_selectedTags);

    // 加载题目
    loadQuestions();

    if (m_questions.isEmpty()) {
        m_feedbackLabel->setText("词库为空，请先导入单词！");
        m_feedbackArea->setVisible(true);
        return;
    }

    // 重置状态
    m_currentIndex = 0;
    m_correctCount = 0;
    m_streakCount = 0;
    m_maxStreak = 0;
    m_totalElapsedSeconds = 0;
    m_isAnswered = false;
    m_wrongWords.clear();

    // 切换到答题页
    ui->stackedWidget->setCurrentIndex(1);

    // 显示第一题
    showQuestion(0);
}

// ===================================================================
// finishQuiz — 完成测试，计算结果并渲染结果页
// 【核心逻辑】
//   1. 停止计时器
//   2. 计算正确题数：m_questions 中不在 m_wrongWords 里的题 = 正确
//   3. 设置 CircularProgress 环形正确率图（根据正确率变色：蓝≥90/绿≥70/黄≥50/红<50）
//   4. 显示得分（如 "8/10"）和总用时
//   5. 根据正确率 + 最大连击数生成成绩评价
//   6. 错题区默认隐藏
//   7. 结果持久化到 quiz_history 表
// ===================================================================
void PageQuiz::finishQuiz()
{
    stopTimer();
    m_timerBar->setVisible(false);
    m_streakLabel->setVisible(false);

    // 计算正确题数（总题数 - 错题数）
    int correctCount = 0;
    for (const Word &w : m_questions) {
        bool found = false;
        for (const Word &ww : m_wrongWords) {
            if (w.id == ww.id) { found = true; break; }
        }
        if (!found) correctCount++;
    }
    m_correctCount = correctCount;

    int totalCount = m_questions.size();
    int accuracy = totalCount > 0 ? (correctCount * 100 / totalCount) : 0;

    // 切换到结果页
    ui->stackedWidget->setCurrentIndex(2);

    // ===== CircularProgress 环形正确率图 =====
    m_circularProgress->setPercentage(accuracy);
    m_circularProgress->setInnerText(QString("%1%").arg(accuracy));
    // 根据正确率选择环形颜色
    QColor ringColor;
    if (accuracy >= 90)      ringColor = QColor("#2563eb");  // 蓝色：优秀
    else if (accuracy >= 70) ringColor = QColor("#059669");  // 绿色：良好
    else if (accuracy >= 50) ringColor = QColor("#d97706");  // 橙色：一般
    else                     ringColor = QColor("#dc2626");  // 红色：需努力
    m_circularProgress->setProgressColor(ringColor);

    // 正确题数显示
    m_scoreValueLabel->setText(QString("%1/%2").arg(correctCount).arg(totalCount));
    m_scoreValueLabel->setStyleSheet(
        QString("font-size: 32px; font-weight: 800; color: %1;").arg(ringColor.name())
    );

    // 总用时显示
    int mins = m_totalElapsedSeconds / 60;
    int secs = m_totalElapsedSeconds % 60;
    m_timeValueLabel->setText(QString("%1m %2s").arg(mins).arg(secs));

    // ===== 表情 + 成就标题（基础评价）=====
    QString emoji, title, subtitle;
    if (accuracy >= 90) {
        emoji = "🏆";
        title = "太棒了！";
        subtitle = "完美掌握，继续保持！";
    } else if (accuracy >= 80) {
        emoji = "🌟";
        title = "表现优秀！";
        subtitle = "离满分只差一步之遥";
    } else if (accuracy >= 70) {
        emoji = "😊";
        title = "良好！";
        subtitle = "再接再厉，继续加油";
    } else if (accuracy >= 60) {
        emoji = "💪";
        title = "还需努力";
        subtitle = "多复习巩固，下次会更好";
    } else if (accuracy >= 40) {
        emoji = "🤔";
        title = "要加油哦";
        subtitle = "这些单词还需要多练习";
    } else {
        emoji = "📚";
        title = "从头来过";
        subtitle = "温故而知新，重新开始吧";
    }

    // 连击成就加成（覆盖基础评价）
    if (m_maxStreak >= 8) {
        title = "🔥 势如破竹！";
        subtitle = QString("最高连击 %1 次，无人能挡！").arg(m_maxStreak);
    } else if (m_maxStreak >= 5) {
        title = "💪 手感火热！";
        subtitle = QString("最高连击 %1 次，状态不错！").arg(m_maxStreak);
    }

    m_resultEmojiLabel->setText(emoji);
    m_resultEmojiLabel->setStyleSheet(
        "font-size: 72px;"
        "background: qradialgradient(cx:0.5, cy:0.5, radius:0.5, "
        "  stop:0 #f8faff, stop:1 #eef2ff);"
        "border-radius: 50px;"
        "padding: 16px;"
        "min-width: 80px;"
        "min-height: 80px;"
        "max-width: 100px;"
        "max-height: 100px;"
    );
    m_resultTitleLabel->setText(title);

    // 显示副标题
    ui->resultSubtitleLabel->setText(subtitle);
    ui->resultSubtitleLabel->setVisible(!subtitle.isEmpty());

    // 错题区默认隐藏
    ui->mistakeArea->setVisible(false);

    // ===== 记录到 quiz_history 表 =====
    QSqlQuery query;
    query.prepare("INSERT INTO quiz_history (user_id, total_count, correct_count, quiz_type, duration_seconds) "
                  "VALUES (:uid, :total, :correct, :type, :duration)");
    query.bindValue(":uid", m_userId);
    query.bindValue(":total", totalCount);
    query.bindValue(":correct", correctCount);
    query.bindValue(":type", m_isChoice ? "choice" : "spelling");
    query.bindValue(":duration", m_totalElapsedSeconds);
    if (!query.exec()) {
        qDebug() << "记录测试结果失败：" << query.lastError().text();
    }
}

// ===================================================================
// onViewMistakesClicked — 展开/收起错题回顾区
// 【核心逻辑】
//   如果是展开状态 → 收起
//   如果是收起状态 → 填充错题表格（单词/释义/等级 三列）→ 显示
//   无错题时显示「全部正确」信息
// ===================================================================
void PageQuiz::onViewMistakesClicked()
{
    if (ui->mistakeArea->isVisible()) {
        // 已展开 → 收起
        ui->mistakeArea->setVisible(false);
        ui->viewMistakesBtn->setText("📋 查看错题");
        return;
    }

    if (m_wrongWords.isEmpty()) {
        m_mistakeTitleLabel->setText("🎉 全部正确，没有错题！");
        m_mistakeTable->setRowCount(0);
        ui->mistakeArea->setVisible(true);
        return;
    }

    m_mistakeTitleLabel->setText(QString("❌ 错题回顾（共 %1 题，点击可查看详情）").arg(m_wrongWords.size()));

    QTableWidget *table = m_mistakeTable;
    table->setRowCount(m_wrongWords.size());
    table->setColumnCount(3);
    table->setHorizontalHeaderLabels({"单词", "释义", "等级"});
    table->horizontalHeader()->setStretchLastSection(true);
    table->verticalHeader()->setVisible(false);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionMode(QAbstractItemView::NoSelection);

    // 设置手型光标表示可点击
    table->setCursor(Qt::PointingHandCursor);

    for (int i = 0; i < m_wrongWords.size(); ++i) {
        const Word &w = m_wrongWords[i];
        QTableWidgetItem *wordItem = new QTableWidgetItem(w.word);
        wordItem->setForeground(QColor("#4f46e5"));  // 紫色文字
        QFont font = wordItem->font();
        font.setBold(true);
        wordItem->setFont(font);
        table->setItem(i, 0, wordItem);
        table->setItem(i, 1, new QTableWidgetItem(w.meaning));
        table->setItem(i, 2, new QTableWidgetItem(w.tag.isEmpty() ? "基础" : w.tag));
    }

    table->resizeColumnsToContents();
    if (table->columnWidth(0) < 100) table->setColumnWidth(0, 100);

    ui->mistakeArea->setVisible(true);
    ui->viewMistakesBtn->setText("🔽 收起错题");
}

// ===================================================================
// onMistakeCellClicked — 错题表格行点击 → 打开 WordDetailDialog
// ===================================================================
void PageQuiz::onMistakeCellClicked(int row, int /*column*/)
{
    if (row < 0 || row >= m_wrongWords.size()) return;

    const Word &word = m_wrongWords[row];
    // API Key 为空时不影响基本信息展示
    WordDetailDialog dialog(word.id, m_userId, m_apiKey, this);
    dialog.exec();
}

// ===================================================================
// onRetryClicked — 「再来一次」按钮（刷新并立即开始新测试）
// ===================================================================
void PageQuiz::onRetryClicked()
{
    refresh();
    onStartClicked();
}

// ===================================================================
// onHomeClicked — 「返回首页」按钮（回到开始页）
// ===================================================================
void PageQuiz::onHomeClicked()
{
    refresh();
}
