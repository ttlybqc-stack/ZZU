#include "page_quiz.h"
#include "ui_page_quiz.h"
#include "usermanager.h"
#include "wordmanager.h"
#include "worddetaildialog.h"
#include "circularprogress.h"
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
#include <algorithm>

// ================================================================================
// PageQuiz — 单词测试页面
// ================================================================================

PageQuiz::PageQuiz(int userId, QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::PageQuiz)
    , m_userId(userId)
{
    ui->setupUi(this);

    // ===== 初始化 UI 成员指针 =====
    setupUI();

    // ===== 计时器 =====
    m_timer = new QTimer(this);
    m_timer->setInterval(1000);  // 每秒触发一次
    connect(m_timer, &QTimer::timeout, this, &PageQuiz::onTimerTick);

    // ===== 收集选择题的 4 个选项按钮 =====
    m_optBtns[0] = ui->optBtn0;
    m_optBtns[1] = ui->optBtn1;
    m_optBtns[2] = ui->optBtn2;
    m_optBtns[3] = ui->optBtn3;

    // ===== 连接信号 =====
    // 选择题选项点击
    for (int i = 0; i < 4; ++i) {
        connect(m_optBtns[i], &QPushButton::clicked, this, [this, i]() {
            onOptionClicked(i);
        });
    }

    // 按钮
    connect(ui->startBtn, &QPushButton::clicked, this, &PageQuiz::onStartClicked);
    connect(ui->actionBtn, &QPushButton::clicked, this, [this]() {
        if (m_isChoice) {
            onConfirmClicked();
        } else {
            onSubmitClicked();
        }
    });
    connect(ui->skipBtn, &QPushButton::clicked, this, &PageQuiz::onSkipClicked);
    connect(ui->nextBtn, &QPushButton::clicked, this, &PageQuiz::onNextClicked);

    // 结果页按钮
    connect(ui->viewMistakesBtn, &QPushButton::clicked, this, &PageQuiz::onViewMistakesClicked);
    connect(ui->retryBtn, &QPushButton::clicked, this, &PageQuiz::onRetryClicked);
    connect(ui->homeBtn, &QPushButton::clicked, this, &PageQuiz::onHomeClicked);

    // 错题表格点击（交互式回顾）
    connect(ui->mistakeTable, &QTableWidget::cellClicked, this, &PageQuiz::onMistakeCellClicked);

    // 拼写输入框按回车提交
    connect(ui->spellingInput, &QLineEdit::returnPressed, this, [this]() {
        if (!m_isAnswered) {
            onSubmitClicked();
        }
    });

    setFocusPolicy(Qt::StrongFocus);
}

PageQuiz::~PageQuiz()
{
    delete ui;
}

// 收集 UI 子控件指针
void PageQuiz::setupUI()
{
    // 开始页
    m_modeCombo = ui->modeCombo;
    m_startBtn = ui->startBtn;

    // 答题页头部
    m_quizTypeLabel = ui->quizTypeLabel;
    m_progressBar = ui->progressBar;
    m_progressLabel = ui->progressLabel;
    m_streakLabel = ui->streakLabel;
    m_timerBar = ui->timerBar;

    // 单词卡片
    m_wordLabel = ui->wordLabel;
    m_phoneticLabel = ui->phoneticLabel;
    m_tagLabel = ui->tagLabel;

    // 选择题区域
    m_choiceArea = ui->choiceArea;
    m_optBtns[0] = ui->optBtn0;
    m_optBtns[1] = ui->optBtn1;
    m_optBtns[2] = ui->optBtn2;
    m_optBtns[3] = ui->optBtn3;

    // 拼写题区域
    m_spellingArea = ui->spellingArea;
    m_spellingInput = ui->spellingInput;

    // 反馈区
    m_feedbackArea = ui->feedbackArea;
    m_feedbackLabel = ui->feedbackLabel;

    // 底部按钮
    m_skipBtn = ui->skipBtn;
    m_actionBtn = ui->actionBtn;
    m_nextBtn = ui->nextBtn;

    // 结果页 — 替换正确率卡片的 QWidget 为 CircularProgress
    QWidget *accuracyCard = ui->accuracyCard;
    QVBoxLayout *oldLayout = qobject_cast<QVBoxLayout*>(accuracyCard->layout());
    if (oldLayout) {
        // 清空旧卡片
        QLayoutItem *item;
        while ((item = oldLayout->takeAt(0)) != nullptr) {
            delete item->widget();
            delete item;
        }
        // 替换为 CircularProgress
        m_circularProgress = new CircularProgress(accuracyCard);
        m_circularProgress->setMinimumSize(130, 130);
        oldLayout->addWidget(m_circularProgress, 0, Qt::AlignCenter);
    }

    m_resultTitleLabel = ui->resultTitleLabel;
    m_resultEmojiLabel = ui->resultEmojiLabel;
    m_scoreValueLabel = ui->scoreValueLabel;
    m_timeValueLabel = ui->timeValueLabel;
    m_mistakeTable = ui->mistakeTable;
    m_mistakeTitleLabel = ui->mistakeTitleLabel;
    m_viewMistakesBtn = ui->viewMistakesBtn;
    m_retryBtn = ui->retryBtn;
    m_homeBtn = ui->homeBtn;

    // 初始状态：仅开始页可见
    ui->stackedWidget->setCurrentIndex(0);
    m_streakLabel->setVisible(false);
    m_timerBar->setVisible(false);
}

// ================================================================================
// 公共接口
// ================================================================================

void PageQuiz::refresh()
{
    stopTimer();
    m_timerBar->setVisible(false);
    m_streakLabel->setVisible(false);
    ui->stackedWidget->setCurrentIndex(0);
}

// ================================================================================
// 键盘快捷键
// ================================================================================

void PageQuiz::keyPressEvent(QKeyEvent *event)
{
    int currentPage = ui->stackedWidget->currentIndex();

    if (currentPage == 1) {
        // 答题页
        if (!m_isAnswered) {
            if (m_isChoice) {
                // 选择题：A/B/C/D 或 1/2/3/4 选择
                switch (event->key()) {
                case Qt::Key_A: case Qt::Key_1: onOptionClicked(0); return;
                case Qt::Key_B: case Qt::Key_2: onOptionClicked(1); return;
                case Qt::Key_C: case Qt::Key_3: onOptionClicked(2); return;
                case Qt::Key_D: case Qt::Key_4: onOptionClicked(3); return;
                case Qt::Key_S: onSkipClicked(); return;
                default: break;
                }
            } else {
                // 拼写题：输入框已有焦点处理
                if (event->key() == Qt::Key_Escape) { onSkipClicked(); return; }
            }

            // Enter 确认（选择题有选项时才有效，拼写题已有 returnPressed）
            if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter) {
                if (m_isChoice && m_selectedOption >= 0) {
                    onConfirmClicked();
                }
                return;
            }
        } else {
            // 已作答：回车进入下一题
            if (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter ||
                event->key() == Qt::Key_Space) {
                onNextClicked();
                return;
            }
        }
    }

    QWidget::keyPressEvent(event);
}

// ================================================================================
// 加载题目（优先出不认识的词，不够再从全部词库补）
// ================================================================================

void PageQuiz::loadQuestions()
{
    m_questions.clear();
    m_wrongWords.clear();

    WordManager wm;

    // 优先获取用户不认识的单词
    QVector<Word> unknownWords = wm.getUnknownWords(m_userId, m_totalQuestions);

    // 如果不够，从全部词库随机补足
    if (unknownWords.size() < m_totalQuestions) {
        QVector<int> existingIds;
        for (const Word &w : unknownWords) {
            existingIds.append(w.id);
        }
        int needCount = m_totalQuestions - unknownWords.size();
        QVector<Word> extraWords = wm.getRandomWordsExclude(needCount, existingIds);
        unknownWords.append(extraWords);
    }

    // 打乱顺序
    std::shuffle(unknownWords.begin(), unknownWords.end(),
                 *QRandomGenerator::global());

    m_questions = unknownWords.mid(0, m_totalQuestions);

    // 预生成每道题的选项
    for (int i = 0; i < m_questions.size(); ++i) {
        m_choiceOptions[i].clear();
        m_correctOption[i].clear();
    }
}

// ================================================================================
// 显示题目
// ================================================================================

void PageQuiz::showQuestion(int index)
{
    if (index >= m_questions.size()) {
        finishQuiz();
        return;
    }

    m_isAnswered = false;
    m_selectedOption = -1;
    m_correctOptIndex = -1;

    // 更新进度
    m_progressBar->setValue(index);
    m_progressLabel->setText(QString("%1/%2").arg(index + 1).arg(m_questions.size()));

    // 设置单词卡片
    const Word &word = m_questions[index];
    m_wordLabel->setText(m_isChoice ? word.word : word.meaning);
    m_phoneticLabel->setText(m_isChoice ? word.phonetic : "请输入对应的英文单词");
    m_tagLabel->setText(word.tag.isEmpty() ? "" : word.tag);

    // 切换区域可见性
    m_choiceArea->setVisible(m_isChoice);
    m_spellingArea->setVisible(!m_isChoice);

    // 隐藏反馈区
    m_feedbackArea->setVisible(false);

    // 重置按钮状态
    m_actionBtn->setEnabled(false);
    m_actionBtn->setText(m_isChoice ? "确认答案" : "提交答案");
    m_actionBtn->setVisible(true);
    m_skipBtn->setEnabled(true);
    m_nextBtn->setVisible(false);

    // 显示对应题型
    if (m_isChoice) {
        showChoiceQuestion(index);
    } else {
        showSpellingQuestion(index);
    }

    // 启动每题计时
    startTimer();
}

// 显示选择题（带预生成选项缓存）
void PageQuiz::showChoiceQuestion(int index)
{
    const Word &currentWord = m_questions[index];

    // 如果该题还没生成过选项，则生成
    if (m_choiceOptions[index].isEmpty()) {
        WordManager wm;
        QVector<int> excludeIds = {currentWord.id};
        QVector<Word> distractors = wm.getRandomWordsExclude(3, excludeIds);

        // 构建选项
        QStringList options;
        options << currentWord.meaning;
        QSet<QString> usedMeanings;
        usedMeanings.insert(currentWord.meaning);

        for (const Word &d : distractors) {
            if (!usedMeanings.contains(d.meaning)) {
                options << d.meaning;
                usedMeanings.insert(d.meaning);
            }
        }

        // 补充不足的
        if (options.size() < 4) {
            QVector<Word> moreWords = wm.getRandomWordsExclude(6, excludeIds);
            for (const Word &d : moreWords) {
                if (!usedMeanings.contains(d.meaning) && options.size() < 4) {
                    options << d.meaning;
                    usedMeanings.insert(d.meaning);
                }
            }
        }

        while (options.size() < 4) options << "（暂无）";
        options = options.mid(0, 4);

        // 打乱顺序并记录正确答案位置
        QVector<int> indices = {0, 1, 2, 3};
        std::shuffle(indices.begin(), indices.end(), *QRandomGenerator::global());
        int correctIdx = 0;
        for (int i = 0; i < 4; ++i) {
            if (indices[i] == 0) { correctIdx = i; break; }
        }

        QStringList shuffled;
        for (int i = 0; i < 4; ++i) shuffled << options[indices[i]];

        m_choiceOptions[index] = shuffled;
        m_correctOption[index] = {correctIdx};
    }

    m_correctOptIndex = m_correctOption[index][0];

    // 设置按钮
    const QString letters = "ABCD";
    for (int i = 0; i < 4; ++i) {
        m_optBtns[i]->setText(QString("%1. %2").arg(letters[i]).arg(m_choiceOptions[index][i]));
        m_optBtns[i]->setChecked(false);
        m_optBtns[i]->setEnabled(true);
        m_optBtns[i]->setStyleSheet(
            "QPushButton {"
            "  background-color: #ffffff;"
            "  border: 1.5px solid #d1d5db;"
            "  border-radius: 10px;"
            "  font-size: 15px;"
            "  color: #374151;"
            "  text-align: left;"
            "  padding: 0 16px;"
            "}"
            "QPushButton:hover {"
            "  border-color: #2563eb;"
            "  background-color: #eef4ff;"
            "}"
            "QPushButton:checked {"
            "  border-color: #2563eb;"
            "  background-color: #dbeafe;"
            "  color: #1d4ed8;"
            "  font-weight: 700;"
            "}"
        );
    }
}

// 显示拼写题
void PageQuiz::showSpellingQuestion(int /*index*/)
{
    m_spellingInput->clear();
    m_spellingInput->setEnabled(true);
    m_spellingInput->setStyleSheet(
        "QLineEdit {"
        "  background-color: #ffffff;"
        "  border: 1.5px solid #d1d5db;"
        "  border-radius: 10px;"
        "  font-size: 20px;"
        "  color: #111827;"
        "  padding: 0 16px;"
        "  letter-spacing: 2px;"
        "}"
        "QLineEdit:focus { border-color: #2563eb; }"
    );
    m_spellingInput->setFocus();
}

// ================================================================================
// 答题交互
// ================================================================================

void PageQuiz::onOptionClicked(int index)
{
    if (m_isAnswered) return;
    m_selectedOption = index;

    for (int i = 0; i < 4; ++i) {
        m_optBtns[i]->setChecked(i == index);
    }
    m_actionBtn->setEnabled(true);
}

void PageQuiz::onConfirmClicked()
{
    if (m_selectedOption < 0 || m_isAnswered) return;
    m_isAnswered = true;
    stopTimer();

    const Word &currentWord = m_questions[m_currentIndex];
    bool correct = (m_selectedOption == m_correctOptIndex);

    // 禁用所有选项
    for (int i = 0; i < 4; ++i) {
        m_optBtns[i]->setEnabled(false);
    }
    m_actionBtn->setEnabled(false);
    m_skipBtn->setEnabled(false);

    // 高亮正确/错误
    for (int i = 0; i < 4; ++i) {
        QString style;
        if (i == m_correctOptIndex) {
            style = "QPushButton {"
                    "  background-color: #d1fae5;"
                    "  border: 2px solid #059669;"
                    "  border-radius: 10px;"
                    "  font-size: 15px;"
                    "  color: #065f46;"
                    "  text-align: left;"
                    "  padding: 0 16px;"
                    "  font-weight: 700;"
                    "}";
        } else if (i == m_selectedOption && !correct) {
            style = "QPushButton {"
                    "  background-color: #fee2e2;"
                    "  border: 2px solid #ef4444;"
                    "  border-radius: 10px;"
                    "  font-size: 15px;"
                    "  color: #991b1b;"
                    "  text-align: left;"
                    "  padding: 0 16px;"
                    "  font-weight: 700;"
                    "}";
        } else {
            style = "QPushButton {"
                    "  background-color: #f3f4f6;"
                    "  border: 1.5px solid #e5e7eb;"
                    "  border-radius: 10px;"
                    "  font-size: 15px;"
                    "  color: #9ca3af;"
                    "  text-align: left;"
                    "  padding: 0 16px;"
                    "}";
        }
        m_optBtns[i]->setStyleSheet(style);
    }

    // 显示反馈（带拓展信息）
    QString detail = QString("【%1】%2").arg(currentWord.tag.isEmpty() ? "基础" : currentWord.tag,
                                              currentWord.phonetic);
    QString msg;
    if (correct) {
        msg = QString("✅ 正确！\"%1\" = %2").arg(currentWord.word, currentWord.meaning);
        m_streakCount++;
        if (m_streakCount > m_maxStreak) m_maxStreak = m_streakCount;
    } else {
        msg = QString("❌ \"%1\" 的正确释义是：%2").arg(currentWord.word, currentWord.meaning);
        m_wrongWords.append(currentWord);
        m_streakCount = 0;
    }
    showFeedback(correct, msg + "\n" + detail);

    // 切换按钮
    m_actionBtn->setVisible(false);
    m_nextBtn->setVisible(true);
    m_nextBtn->setText(m_currentIndex < m_questions.size() - 1 ? "下一题 →" : "查看结果 →");

    // 更新连击
    updateStreakLabel();

    // 记录到 study_log
    UserManager um;
    um.addStudyLog(m_userId, currentWord.id, correct);
}

void PageQuiz::onSubmitClicked()
{
    if (m_isAnswered) return;
    m_isAnswered = true;
    stopTimer();

    const Word &currentWord = m_questions[m_currentIndex];
    QString userInput = m_spellingInput->text().trimmed();

    m_spellingInput->setEnabled(false);
    m_actionBtn->setEnabled(false);
    m_skipBtn->setEnabled(false);

    bool correct = (userInput.compare(currentWord.word, Qt::CaseInsensitive) == 0);

    // 显示反馈
    QString detail = QString("【%1】%2").arg(currentWord.tag.isEmpty() ? "基础" : currentWord.tag,
                                              currentWord.phonetic);
    QString msg;
    if (correct) {
        msg = QString("✅ 拼写正确！\"%1\" = %2").arg(currentWord.word, currentWord.meaning);
        m_streakCount++;
        if (m_streakCount > m_maxStreak) m_maxStreak = m_streakCount;
    } else {
        msg = QString("❌ 正确答案：\"%1\"（%2）").arg(currentWord.word, currentWord.meaning);
        m_spellingInput->setText(currentWord.word);
        m_wrongWords.append(currentWord);
        m_streakCount = 0;
    }
    showFeedback(correct, msg + "\n" + detail);

    // 输入框样式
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

void PageQuiz::onSkipClicked()
{
    if (m_isAnswered) return;
    m_isAnswered = true;
    stopTimer();

    const Word &currentWord = m_questions[m_currentIndex];
    m_wrongWords.append(currentWord);
    m_streakCount = 0;
    updateStreakLabel();

    UserManager um;
    um.addStudyLog(m_userId, currentWord.id, false);

    // 直接进入下一题
    m_currentIndex++;
    m_isAnswered = false;  // 重置标记以便下一题
    if (m_currentIndex >= m_questions.size()) {
        finishQuiz();
    } else {
        showQuestion(m_currentIndex);
    }
}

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

// ================================================================================
// 反馈和进度
// ================================================================================

void PageQuiz::showFeedback(bool correct, const QString &message)
{
    m_feedbackArea->setVisible(true);
    m_feedbackLabel->setText(message);

    QString color = correct ? "#059669" : "#dc2626";
    QString bgColor = correct ? "#ecfdf5" : "#fef2f2";
    m_feedbackLabel->setStyleSheet(
        QString("font-size: 14px; font-weight: 600; color: %1;"
                "padding: 12px; border-radius: 10px;"
                "background-color: %2;")
            .arg(color, bgColor)
    );
}

void PageQuiz::updateStreakLabel()
{
    if (m_streakCount >= 3) {
        m_streakLabel->setVisible(true);
        m_streakLabel->setText(QString("🔥 连击 x%1").arg(m_streakCount));
    } else if (m_streakCount > 0) {
        m_streakLabel->setVisible(true);
        m_streakLabel->setText(QString("💪 x%1").arg(m_streakCount));
    } else {
        m_streakLabel->setText("");
        m_streakLabel->setVisible(false);
    }
}

// ================================================================================
// 计时器
// ================================================================================

void PageQuiz::startTimer()
{
    m_timeRemaining = m_timerSeconds;
    m_timerBar->setVisible(true);
    m_timerBar->setValue(100);
    m_timerBar->setStyleSheet(
        "QProgressBar {"
        "  background-color: #e5e7eb;"
        "  border: none;"
        "  border-radius: 2px;"
        "}"
        "QProgressBar::chunk {"
        "  background-color: #2563eb;"
        "  border-radius: 2px;"
        "}"
    );
    m_timer->start();
}

void PageQuiz::stopTimer()
{
    m_timer->stop();
    m_timerBar->setVisible(false);
}

void PageQuiz::onTimerTick()
{
    m_timeRemaining--;
    m_totalElapsedSeconds++;

    if (m_timeRemaining <= 0) {
        // 时间到，自动答错（跳过）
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
                "font-size: 14px; font-weight: 600; color: #dc2626;"
                "padding: 12px; border-radius: 10px;"
                "background-color: #fef2f2;"
            );

            m_actionBtn->setVisible(false);
            m_skipBtn->setEnabled(false);

            if (m_isChoice) {
                for (int i = 0; i < 4; ++i) {
                    m_optBtns[i]->setEnabled(false);
                }
            } else {
                m_spellingInput->setEnabled(false);
                m_spellingInput->setText(currentWord.word);
            }

            m_nextBtn->setVisible(true);
            m_nextBtn->setText(m_currentIndex < m_questions.size() - 1 ? "下一题 →" : "查看结果 →");
        }
        return;
    }

    // 更新进度条
    int percent = m_timeRemaining * 100 / m_timerSeconds;
    m_timerBar->setValue(percent);

    // 时间不足 5 秒时变红色
    if (m_timeRemaining <= 5) {
        m_timerBar->setStyleSheet(
            "QProgressBar {"
            "  background-color: #e5e7eb;"
            "  border: none;"
            "  border-radius: 2px;"
            "}"
            "QProgressBar::chunk {"
            "  background-color: #ef4444;"
            "  border-radius: 2px;"
            "}"
        );
    }
}

// ================================================================================
// 开始 / 结束
// ================================================================================

void PageQuiz::onStartClicked()
{
    m_isChoice = (ui->modeCombo->currentIndex() == 0);

    // 更新题型标签
    ui->quizTypeLabel->setText(m_isChoice ? "📝 选择题" : "✏️ 拼写题");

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

    // 切换页面
    ui->stackedWidget->setCurrentIndex(1);

    // 显示第一题
    showQuestion(0);
}

void PageQuiz::finishQuiz()
{
    stopTimer();
    m_timerBar->setVisible(false);
    m_streakLabel->setVisible(false);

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

    // 切换结果页
    ui->stackedWidget->setCurrentIndex(2);

    // ===== 环状正确率图 =====
    m_circularProgress->setPercentage(accuracy);
    m_circularProgress->setInnerText(QString("%1%").arg(accuracy));
    QColor ringColor;
    if (accuracy >= 90)      ringColor = QColor("#2563eb");
    else if (accuracy >= 70) ringColor = QColor("#059669");
    else if (accuracy >= 50) ringColor = QColor("#d97706");
    else                     ringColor = QColor("#dc2626");
    m_circularProgress->setProgressColor(ringColor);

    // 正确题数
    m_scoreValueLabel->setText(QString("%1/%2").arg(correctCount).arg(totalCount));
    m_scoreValueLabel->setStyleSheet(
        QString("font-size: 32px; font-weight: 800; color: %1;").arg(ringColor.name())
    );

    // 用时
    int mins = m_totalElapsedSeconds / 60;
    int secs = m_totalElapsedSeconds % 60;
    m_timeValueLabel->setText(QString("%1m %2s").arg(mins).arg(secs));

    // 表情
    QString emoji;
    if (accuracy >= 90)      emoji = "🏆";
    else if (accuracy >= 70) emoji = "😊";
    else if (accuracy >= 50) emoji = "🤔";
    else                     emoji = "💪";
    m_resultEmojiLabel->setText(emoji);

    // 标题 — 显示连击成就
    QString title;
    if (m_maxStreak >= 8)        title = "🔥 势如破竹！";
    else if (m_maxStreak >= 5)   title = "💪 手感火热！";
    else if (accuracy >= 90)     title = "🎉 测试完成！";
    else                         title = "📝 测试完成";
    m_resultTitleLabel->setText(title);

    // 错题区默认隐藏
    ui->mistakeArea->setVisible(false);

    // 记录到 quiz_history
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

// ================================================================================
// 结果页按钮
// ================================================================================

void PageQuiz::onViewMistakesClicked()
{
    if (ui->mistakeArea->isVisible()) {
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

    // 设置鼠标变为手型指示可点击
    table->setCursor(Qt::PointingHandCursor);

    for (int i = 0; i < m_wrongWords.size(); ++i) {
        const Word &w = m_wrongWords[i];
        QTableWidgetItem *wordItem = new QTableWidgetItem(w.word);
        wordItem->setForeground(QColor("#2563eb"));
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

void PageQuiz::onMistakeCellClicked(int row, int /*column*/)
{
    if (row < 0 || row >= m_wrongWords.size()) return;

    const Word &word = m_wrongWords[row];
    // 打开单词详情对话框（API Key 为空时不影响基本功能）
    WordDetailDialog dialog(word.id, m_userId, m_apiKey, this);
    dialog.exec();
}

void PageQuiz::onRetryClicked()
{
    refresh();
    onStartClicked();
}

void PageQuiz::onHomeClicked()
{
    refresh();
}
