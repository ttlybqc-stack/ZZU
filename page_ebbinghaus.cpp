#include "page_ebbinghaus.h"

#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>
#include <QScrollArea>
#include <QLabel>
#include <QPushButton>
#include <QButtonGroup>
#include <QSqlQuery>
#include <QSqlError>
#include <QDateTime>
#include <QSettings>
#include <QDebug>

#include "aiservice.h"
#include "databasemanager.h"

// ===================== 艾宾浩斯间隔常量 =====================
// box 等级对应的"下次复习前等待时长"（秒）。
// 0->20分钟(刚学完立即复习用)，1->1小时，2->9小时，3->1天，
// 4->2天，5->6天，6->15天，7->30天（视为长期记忆）。
static const qint64 kIntervalsSec[8] = {
    20 * 60,        // 0
    60 * 60,        // 1
    9 * 60 * 60,    // 2
    86400,          // 3 -> 1 天
    2 * 86400,      // 4 -> 2 天
    6 * 86400,      // 5 -> 6 天
    15 * 86400,     // 6 -> 15 天
    30 * 86400      // 7 -> 30 天
};
static const int kMasteredBox = 99;  // box >= 99 视为已掌握，不再出现

// ===================== 样式常量（浅色卡片，适配本应用主题） =====================
static const char *kCardStyle =
    "background:#ffffff; border:1px solid #e5e7eb; border-radius:14px;";
static const char *kPrimaryBtn =
    "QPushButton{background:#6366f1;color:#ffffff;border:none;border-radius:8px;"
    "padding:10px 22px;font-size:14px;} QPushButton:hover{background:#4f46e5;}"
    "QPushButton:disabled{background:#c7c9d9;}";
static const char *kOptionBtn =
    "QPushButton{background:#ffffff;color:#1f2937;border:1px solid #d1d5db;"
    "border-radius:8px;padding:10px 14px;font-size:14px;text-align:left;}"
    "QPushButton:hover{background:#f3f4f6;}";
static const char *kOptionCorrect =
    "QPushButton{background:#dcfce7;color:#166534;border:1px solid #22c55e;"
    "border-radius:8px;padding:10px 14px;font-size:14px;text-align:left;}";
static const char *kOptionWrong =
    "QPushButton{background:#fee2e2;color:#991b1b;border:1px solid #ef4444;"
    "border-radius:8px;padding:10px 14px;font-size:14px;text-align:left;}";
static const char *kGreenBtn =
    "QPushButton{background:#22c55e;color:#ffffff;border:none;border-radius:8px;"
    "padding:10px 22px;font-size:14px;} QPushButton:hover{background:#16a34a;}";
static const char *kRedBtn =
    "QPushButton{background:#ef4444;color:#ffffff;border:none;border-radius:8px;"
    "padding:10px 22px;font-size:14px;} QPushButton:hover{background:#dc2626;}";

PageEbbinghaus::PageEbbinghaus(int userId, const QString &apiKey, QWidget *parent)
    : QWidget(parent)
    , m_userId(userId)
    , m_apiKey(apiKey)
    , m_ai(new AIService(this))
{
    setupUi();
    connect(m_ai, &AIService::quizReady, this, &PageEbbinghaus::onQuizReady);
    connect(m_ai, &AIService::errorOccurred, this, &PageEbbinghaus::onAiError);
}

// ===================== UI 构建 =====================
void PageEbbinghaus::setupUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(32, 24, 32, 24);
    root->setSpacing(16);

    m_statsLabel = new QLabel("📚 已学 0 词　|　⏳ 待巩固 0 词　|　✅ 已掌握 0 词", this);
    m_statsLabel->setStyleSheet("color:#6b7280; font-size:13px;");
    root->addWidget(m_statsLabel);

    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setStyleSheet("QScrollArea{border:none;background:transparent;}");
    auto *card = new QFrame(scroll);
    card->setStyleSheet(kCardStyle);
    auto *cardL = new QVBoxLayout(card);
    cardL->setContentsMargins(28, 28, 28, 28);
    cardL->setSpacing(14);
    cardL->setAlignment(Qt::AlignTop);

    m_wordLabel = new QLabel(this);
    m_wordLabel->setStyleSheet("color:#111827; font-size:30px; font-weight:700;");
    m_wordLabel->setWordWrap(true);
    m_phoneticLabel = new QLabel(this);
    m_phoneticLabel->setStyleSheet("color:#6b7280; font-size:15px;");
    m_meaningLabel = new QLabel(this);
    m_meaningLabel->setStyleSheet("color:#374151; font-size:15px;");
    m_meaningLabel->setWordWrap(true);

    m_generateBtn = new QPushButton("🤖 AI 出语法题", this);
    m_generateBtn->setStyleSheet(kPrimaryBtn);
    m_generateBtn->setCursor(Qt::PointingHandCursor);
    connect(m_generateBtn, &QPushButton::clicked, this, &PageEbbinghaus::onGenerateClicked);

    m_statusLabel = new QLabel(this);
    m_statusLabel->setStyleSheet("color:#9ca3af; font-size:13px;");
    m_statusLabel->setWordWrap(true);

    m_questionLabel = new QLabel(this);
    m_questionLabel->setStyleSheet("color:#111827; font-size:16px; font-weight:500;");
    m_questionLabel->setWordWrap(true);

    m_optionGroup = new QButtonGroup(this);
    m_optionGroup->setExclusive(true);
    for (int i = 0; i < 4; ++i) {
        auto *b = new QPushButton(this);
        b->setVisible(false);
        b->setStyleSheet(kOptionBtn);
        b->setCursor(Qt::PointingHandCursor);
        m_optionBtns.append(b);
        m_optionGroup->addButton(b, i);
        cardL->addWidget(b);
    }
    connect(m_optionGroup, QOverload<int>::of(&QButtonGroup::idClicked),
            this, &PageEbbinghaus::onOptionClicked);

    m_explainLabel = new QLabel(this);
    m_explainLabel->setStyleSheet("color:#4b5563; font-size:13px; background:#f9fafb;"
                                  "border-radius:8px; padding:10px 12px;");
    m_explainLabel->setWordWrap(true);

    m_nextBtn = new QPushButton("→ 下一张", this);
    m_nextBtn->setStyleSheet(kPrimaryBtn);
    m_nextBtn->setCursor(Qt::PointingHandCursor);
    connect(m_nextBtn, &QPushButton::clicked, this, &PageEbbinghaus::onNextClicked);

    m_rememberedBtn = new QPushButton("✓ 我记住了", this);
    m_rememberedBtn->setStyleSheet(kGreenBtn);
    m_rememberedBtn->setCursor(Qt::PointingHandCursor);
    connect(m_rememberedBtn, &QPushButton::clicked, this, &PageEbbinghaus::onRememberedClicked);

    m_forgotBtn = new QPushButton("✗ 没记住", this);
    m_forgotBtn->setStyleSheet(kRedBtn);
    m_forgotBtn->setCursor(Qt::PointingHandCursor);
    connect(m_forgotBtn, &QPushButton::clicked, this, &PageEbbinghaus::onForgotClicked);

    cardL->addWidget(m_wordLabel);
    cardL->addWidget(m_phoneticLabel);
    cardL->addWidget(m_meaningLabel);
    cardL->addWidget(m_generateBtn);
    cardL->addWidget(m_statusLabel);
    cardL->addWidget(m_questionLabel);
    cardL->addWidget(m_explainLabel);

    auto *btnRow = new QHBoxLayout;
    btnRow->addWidget(m_rememberedBtn);
    btnRow->addWidget(m_forgotBtn);
    btnRow->addStretch(1);
    btnRow->addWidget(m_nextBtn);
    cardL->addLayout(btnRow);

    cardL->addStretch(1);

    scroll->setWidget(card);
    root->addWidget(scroll, 1);
}

// ===================== 复习计划：播种 / 取到期 / 统计 =====================
void PageEbbinghaus::seedIfNeeded()
{
    qint64 now = QDateTime::currentSecsSinceEpoch();
    QSqlQuery q;
    q.prepare("INSERT OR IGNORE INTO review_schedule "
              "(user_id, word_id, first_learned, last_review, next_review, box, review_count) "
              "SELECT ?, sl.word_id, ?, ?, ?, 0, 0 "
              "FROM study_log sl "
              "WHERE sl.user_id = ? AND sl.is_known = 1 "
              "AND NOT EXISTS (SELECT 1 FROM review_schedule rs "
              "                WHERE rs.user_id = sl.user_id AND rs.word_id = sl.word_id)");
    q.addBindValue(m_userId);
    q.addBindValue(now);
    q.addBindValue(now);   // last_review
    q.addBindValue(now);   // next_review = now（立即可复习）
    q.addBindValue(m_userId);
    if (!q.exec())
        qDebug() << "seed review_schedule 失败：" << q.lastError().text();
}

void PageEbbinghaus::loadDueQueue()
{
    m_queue.clear();
    qint64 now = QDateTime::currentSecsSinceEpoch();
    QSqlQuery q;
    q.prepare("SELECT rs.word_id, w.word, w.meaning, w.phonetic, rs.box "
              "FROM review_schedule rs JOIN words w ON w.id = rs.word_id "
              "WHERE rs.user_id = ? AND rs.box < 99 AND rs.next_review <= ? "
              "ORDER BY rs.next_review ASC");
    q.addBindValue(m_userId);
    q.addBindValue(now);
    if (q.exec()) {
        while (q.next()) {
            QVariantMap m;
            m["word_id"] = q.value(0);
            m["word"] = q.value(1);
            m["meaning"] = q.value(2);
            m["phonetic"] = q.value(3);
            m["box"] = q.value(4);
            m_queue.append(m);
        }
    } else {
        qDebug() << "loadDueQueue 失败：" << q.lastError().text();
    }
}

void PageEbbinghaus::updateStats()
{
    int total = 0, due = 0, mastered = 0;
    QSqlQuery q;
    q.prepare("SELECT COUNT(*), "
              "SUM(CASE WHEN box < 99 AND next_review <= ? THEN 1 ELSE 0 END), "
              "SUM(CASE WHEN box >= 99 THEN 1 ELSE 0 END) "
              "FROM review_schedule WHERE user_id = ?");
    q.addBindValue(QDateTime::currentSecsSinceEpoch());
    q.addBindValue(m_userId);
    if (q.exec() && q.next()) {
        total = q.value(0).toInt();
        due = q.value(1).toInt();
        mastered = q.value(2).toInt();
    }
    m_statsLabel->setText(QString("📚 已学 %1 词　|　⏳ 待巩固 %2 词　|　✅ 已掌握 %3 词")
                              .arg(total).arg(due).arg(mastered));
}

// ===================== 卡片状态机 =====================
void PageEbbinghaus::refresh()
{
    seedIfNeeded();
    loadDueQueue();
    m_idx = 0;
    updateStats();
    showCurrent();
}

void PageEbbinghaus::resetCard()
{
    m_answered = false;
    m_fallback = false;
    m_lastRemembered = false;
    m_curAnswer = -1;
    m_curOptions.clear();
    m_curQuestion.clear();
    m_curExplanation.clear();
    m_curExample.clear();

    m_meaningLabel->setVisible(false);
    m_questionLabel->setVisible(false);
    m_explainLabel->setVisible(false);
    m_nextBtn->setVisible(false);
    m_rememberedBtn->setVisible(false);
    m_forgotBtn->setVisible(false);
    for (auto *b : m_optionBtns) {
        b->setVisible(false);
        b->setEnabled(true);
        b->setStyleSheet(kOptionBtn);
    }
    m_generateBtn->setEnabled(true);
    m_generateBtn->setVisible(true);
    m_generateBtn->setText("🤖 AI 出语法题");
    m_statusLabel->clear();
}

void PageEbbinghaus::showCurrent()
{
    resetCard();
    if (m_idx < 0 || m_idx >= m_queue.size()) {
        m_wordLabel->clear();
        m_phoneticLabel->clear();
        m_statusLabel->setText("🎉 本轮复习完成，休息一下吧！");
        m_generateBtn->setVisible(false);
        return;
    }
    QVariantMap m = m_queue[m_idx];
    m_wordLabel->setText(m["word"].toString());
    m_phoneticLabel->setText(m["phonetic"].toString());
    m_statusLabel->setText(QString("第 %1 / %2 张　·　记忆箱 L%3")
                               .arg(m_idx + 1).arg(m_queue.size()).arg(m["box"].toInt()));
    m_generateBtn->setVisible(true);
}

void PageEbbinghaus::onGenerateClicked()
{
    if (m_idx < 0 || m_idx >= m_queue.size()) return;
    QVariantMap m = m_queue[m_idx];
    m_generateBtn->setEnabled(false);
    m_statusLabel->setText("🤖 AI 正在出题…");

    // 读取最新 Key：构造时传入的 m_apiKey 可能还是空的（当时用户尚未在首页输入），
    // 因此实时从首页持久化位置（QSettings）读取；读到了就缓存起来供后续卡片复用。
    QString key = m_apiKey;
    if (key.isEmpty()) {
        QSettings settings("EnglishVocabularyHelper", "xiaoxueqi791");
        key = settings.value("deepseek/apiKey").toString().trimmed();
        m_apiKey = key;
    }
    m_ai->generateQuiz(m["word"].toString(), m["meaning"].toString(), key);
}

void PageEbbinghaus::onQuizReady(const QString &question, const QStringList &options,
                                 int answerIndex, const QString &explanation,
                                 const QString &example)
{
    m_curQuestion = question;
    m_curOptions = options;
    m_curAnswer = answerIndex;
    m_curExplanation = explanation;
    m_curExample = example;
    showQuiz();
}

void PageEbbinghaus::showQuiz()
{
    m_questionLabel->setText(m_curQuestion);
    m_questionLabel->setVisible(true);
    for (int i = 0; i < m_optionBtns.size(); ++i) {
        if (i < m_curOptions.size()) {
            m_optionBtns[i]->setText(QString("%1. %2").arg(QChar('A' + i)).arg(m_curOptions[i]));
            m_optionBtns[i]->setVisible(true);
            m_optionBtns[i]->setEnabled(true);
            m_optionBtns[i]->setStyleSheet(kOptionBtn);
        } else {
            m_optionBtns[i]->setVisible(false);
        }
    }
    m_explainLabel->setVisible(false);
    m_nextBtn->setVisible(false);
    m_generateBtn->setVisible(false);
    m_answered = false;
    m_statusLabel->clear();
}

void PageEbbinghaus::onOptionClicked(int index)
{
    if (m_answered) return;
    m_answered = true;
    m_lastRemembered = (index == m_curAnswer);

    for (int i = 0; i < m_optionBtns.size(); ++i) {
        m_optionBtns[i]->setEnabled(false);
        if (i == m_curAnswer)
            m_optionBtns[i]->setStyleSheet(kOptionCorrect);
        else if (i == index)
            m_optionBtns[i]->setStyleSheet(kOptionWrong);
    }
    showResult(m_lastRemembered);
}

void PageEbbinghaus::onAiError(const QString &message)
{
    // 任何 AI 失败（无 Key / 网络 / 解析）都退化为手动回忆模式
    showFallback(message);
}

void PageEbbinghaus::showFallback(const QString &reason)
{
    m_fallback = true;
    m_answered = true;
    m_lastRemembered = false;
    if (m_idx >= 0 && m_idx < m_queue.size())
        m_meaningLabel->setText("释义：" + m_queue[m_idx]["meaning"].toString());
    m_meaningLabel->setVisible(true);
    m_generateBtn->setVisible(false);
    m_questionLabel->setVisible(false);
    for (auto *b : m_optionBtns) b->setVisible(false);
    m_explainLabel->setVisible(false);
    m_statusLabel->setText(reason + "（已切换为手动回忆模式：凭印象判断是否记住）");
    m_rememberedBtn->setVisible(true);
    m_forgotBtn->setVisible(true);
}

void PageEbbinghaus::showResult(bool remembered)
{
    QString html = QString("<p style='margin:0 0 6px'><b>%1</b></p><p style='margin:0'>%2</p>")
        .arg(remembered ? "✅ 答对了，继续保持！" : "❌ 答错了，强化一下记忆")
        .arg(m_curExplanation.toHtmlEscaped());
    if (!m_curExample.isEmpty())
        html += QString("<p style='margin:8px 0 0'><b>例句：</b>%1</p>").arg(m_curExample.toHtmlEscaped());
    m_explainLabel->setText(html);
    m_explainLabel->setVisible(true);
    m_nextBtn->setVisible(true);
}

void PageEbbinghaus::onNextClicked()
{
    applyResult(m_lastRemembered);
    m_idx++;
    updateStats();
    showCurrent();
}

void PageEbbinghaus::onRememberedClicked()
{
    applyResult(true);
    m_idx++;
    updateStats();
    showCurrent();
}

void PageEbbinghaus::onForgotClicked()
{
    applyResult(false);
    m_idx++;
    updateStats();
    showCurrent();
}

// ===================== 艾宾浩斯核心：根据对错更新记忆箱 =====================
void PageEbbinghaus::applyResult(bool remembered)
{
    if (m_idx < 0 || m_idx >= m_queue.size()) return;
    int wordId = m_queue[m_idx]["word_id"].toInt();
    qint64 now = QDateTime::currentSecsSinceEpoch();

    int box = 0;
    QSqlQuery sel;
    sel.prepare("SELECT box FROM review_schedule WHERE user_id = ? AND word_id = ?");
    sel.addBindValue(m_userId);
    sel.addBindValue(wordId);
    if (sel.exec() && sel.next())
        box = sel.value(0).toInt();

    int newBox;
    qint64 nextReview;
    if (remembered) {
        newBox = box + 1;
        if (newBox > 6) {                 // 6 -> 升到 7 视为长期记忆(99)
            newBox = kMasteredBox;
            nextReview = now + kIntervalsSec[7];
        } else {
            nextReview = now + kIntervalsSec[newBox];
        }
    } else {
        newBox = 0;                       // 忘记 -> 记忆箱归零，20 分钟后重来
        nextReview = now + kIntervalsSec[0];
    }

    QSqlQuery up;
    up.prepare("UPDATE review_schedule SET box = ?, last_review = ?, next_review = ?, "
               "review_count = review_count + 1 "
               "WHERE user_id = ? AND word_id = ?");
    up.addBindValue(newBox);
    up.addBindValue(now);
    up.addBindValue(nextReview);
    up.addBindValue(m_userId);
    up.addBindValue(wordId);
    if (!up.exec())
        qDebug() << "applyResult 失败：" << up.lastError().text();
}
