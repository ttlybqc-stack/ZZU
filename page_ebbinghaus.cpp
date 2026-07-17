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
#include <QPainter>
#include <QPaintEvent>
#include <QPainterPath>
#include <QStackedWidget>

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
static const char *kListItem =
    "QPushButton{background:#ffffff;color:#1f2937;border:1px solid #e5e7eb;"
    "border-left:4px solid #e5e7eb;border-radius:10px;padding:8px 14px;"
    "font-size:14px;text-align:left;} QPushButton:hover{background:#f9fafb;}";
static const char *kListItemSel =
    "QPushButton{background:#fff7f3;color:#141413;border:1px solid #f3c9b8;"
    "border-left:4px solid #D97757;border-radius:10px;padding:8px 14px;"
    "font-size:14px;text-align:left;}";
static const char *kListItemDue =
    "QPushButton{background:#fff7f3;color:#9a3412;border:1px solid #f3c9b8;"
    "border-left:4px solid #D97757;border-radius:10px;padding:8px 14px;"
    "font-size:14px;text-align:left;} QPushButton:hover{background:#ffede4;}";

// 间隔秒数 -> 中文标签（与 kIntervalsSec 对应）
static QString formatInterval(qint64 sec)
{
    if (sec >= 30 * 86400) return "长期记忆";
    if (sec >= 15 * 86400) return "30天";
    if (sec >= 6 * 86400)  return "15天";
    if (sec >= 2 * 86400)  return "6天";
    if (sec >= 1 * 86400)  return "2天";
    if (sec >= 9 * 3600)   return "1天";
    if (sec >= 3600)       return "9小时";
    if (sec >= 20 * 60)    return "1小时";
    return "20分钟";
}

// 距离下次复习的倒计时文案（用于列表页顶部）
static QString formatCountdown(qint64 secs)
{
    if (secs <= 0) return "现在";
    qint64 d = secs / 86400;
    qint64 h = (secs % 86400) / 3600;
    qint64 m = (secs % 3600) / 60;
    if (d > 0) return QString("%1 天 %2 小时").arg(d).arg(h);
    if (h > 0) return QString("%1 小时 %2 分").arg(h).arg(m);
    if (m > 0) return QString("%1 分钟").arg(m);
    return QString("%1 秒").arg(secs);
}

ForgettingCurveWidget::ForgettingCurveWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumHeight(190);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void ForgettingCurveWidget::setCurrentBox(int box, qint64 nextReview)
{
    if (box < 0) {
        m_currentBox = -1;
        m_mastered = false;
    } else if (box >= 7) {
        m_currentBox = 7;
        m_mastered = true;
    } else {
        m_currentBox = box;
        m_mastered = false;
    }
    m_nextReview = nextReview;
    update();
}

void ForgettingCurveWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);

    const int left = 46, right = width() - 16, top = 18, bottom = height() - 30;
    auto xAt = [&](int i) { return left + (right - left) * i / 7.0; };
    auto yAt = [&](double r) { return bottom - (bottom - top) * (r / 100.0); };

    // 背景卡片
    p.fillRect(rect(), QColor("#F9FAFB"));
    p.setPen(QPen(QColor("#E5E7EB"), 1));
    p.drawRoundedRect(rect().adjusted(0, 0, -1, -1), 10, 10);

    // 坐标轴
    p.setPen(QPen(QColor("#D1D5DB"), 1));
    p.drawLine(left, top, left, bottom);
    p.drawLine(left, bottom, right, bottom);

    // Y 轴标签
    p.setPen(QColor("#9CA3AF"));
    p.setFont(QFont("sans-serif", 10));
    p.drawText(8, yAt(100) + 4, "100%");
    p.drawText(16, yAt(50) + 4, "50%");
    p.drawText(24, yAt(0) + 4, "0%");

    // X 轴标签（8 个间隔）
    QStringList xLabels = {"20m","1h","9h","1d","2d","6d","15d","30d"};
    for (int i = 0; i < 8; ++i)
        p.drawText(xAt(i) - 10, bottom + 16, xLabels[i]);

    // 灰虚线：无复习自然遗忘
    QPainterPath decay;
    decay.moveTo(xAt(0), yAt(96));
    decay.cubicTo(xAt(2), yAt(58), xAt(5), yAt(24), xAt(7), yAt(7));
    p.setPen(QPen(QColor("#9CA3AF"), 1.5, Qt::DashLine));
    p.drawPath(decay);

    // 橙实线：按间隔复习（每次复习回拉到 ~96%，再缓慢衰减）
    QPainterPath review;
    const double peak = 96, dip = 46;
    review.moveTo(xAt(0), yAt(peak));
    for (int i = 1; i <= 7; ++i) {
        double mid = (xAt(i - 1) + xAt(i)) / 2.0;
        review.lineTo(mid, yAt(dip));
        review.lineTo(xAt(i), yAt(peak));
    }
    p.setPen(QPen(QColor("#D97757"), 2));
    p.drawPath(review);

    // 8 个复习触发点
    p.setBrush(QColor("#D97757"));
    p.setPen(Qt::NoPen);
    for (int i = 0; i < 8; ++i)
        p.drawEllipse(QPointF(xAt(i), yAt(peak)), 3, 3);

    // 当前单词在曲线上的位置标记
    if (m_currentBox >= 0) {
        int bx = qMin(m_currentBox, 7);
        double mx = xAt(bx), my = yAt(peak);
        QColor accent = m_mastered ? QColor("#788C5D") : QColor("#D97757");
        p.setPen(QPen(accent, 1, Qt::DashLine));
        p.drawLine(mx, my, mx, bottom);
        p.setPen(QPen(m_mastered ? QColor("#788C5D") : QColor("#141413"), 2));
        p.setBrush(Qt::NoBrush);
        p.drawEllipse(QPointF(mx, my), 6, 6);
        p.setPen(QColor("#141413"));
        p.setFont(QFont("sans-serif", 10));
        QString label;
        if (m_mastered) {
            label = "已掌握 · 长期记忆";
        } else {
            qint64 now = QDateTime::currentSecsSinceEpoch();
            if (m_nextReview >= 0 && m_nextReview <= now)
                label = QString("当前 L%1 · 现在该巩固").arg(m_currentBox);
            else if (m_nextReview >= 0)
                label = QString("当前 L%1 · 下次 %2").arg(m_currentBox)
                            .arg(formatCountdown(m_nextReview - now));
            else
                label = QString("当前 L%1 · 下次 %2").arg(m_currentBox)
                            .arg(formatInterval(kIntervalsSec[qMin(m_currentBox, 7)]));
        }
        int tw = p.fontMetrics().horizontalAdvance(label);
        int lx = qBound(left, int(mx - tw / 2), right - tw);
        p.drawText(lx, top - 4, label);
    }
}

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
// 双区布局：QStackedWidget 切换「列表模式」与「复习模式」。
void PageEbbinghaus::setupUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(32, 24, 32, 24);
    root->setSpacing(16);

    m_statsLabel = new QLabel("📚 已学 0 词　|　⏳ 待巩固 0 词　|　✅ 已掌握 0 词", this);
    m_statsLabel->setStyleSheet("color:#6b7280; font-size:13px;");
    root->addWidget(m_statsLabel);

    m_stack = new QStackedWidget(this);
    root->addWidget(m_stack, 1);

    // ================= 列表模式（上方曲线 + 下方已知单词列表） =================
    m_listPage = new QWidget(m_stack);
    auto *lp = new QVBoxLayout(m_listPage);
    lp->setContentsMargins(0, 0, 0, 0);
    lp->setSpacing(14);

    auto *topCard = new QFrame(m_listPage);
    topCard->setStyleSheet(kCardStyle);
    auto *tc = new QVBoxLayout(topCard);
    tc->setContentsMargins(24, 22, 24, 22);
    tc->setSpacing(10);

    m_listCurve = new ForgettingCurveWidget(topCard);
    tc->addWidget(m_listCurve);

    m_listWordLabel = new QLabel("选择一个单词，查看它的遗忘曲线", topCard);
    m_listWordLabel->setStyleSheet("color:#111827; font-size:20px; font-weight:700;");
    m_listWordLabel->setWordWrap(true);
    tc->addWidget(m_listWordLabel);

    m_countdownLabel = new QLabel(topCard);
    m_countdownLabel->setStyleSheet("color:#6366f1; font-size:14px;");
    m_countdownLabel->setWordWrap(true);
    tc->addWidget(m_countdownLabel);

    m_startBtn = new QPushButton("▶ 开始巩固", this);
    m_startBtn->setStyleSheet(kPrimaryBtn);
    m_startBtn->setCursor(Qt::PointingHandCursor);
    connect(m_startBtn, &QPushButton::clicked, this, &PageEbbinghaus::onStartReviewClicked);
    auto *startRow = new QHBoxLayout;
    startRow->addStretch(1);
    startRow->addWidget(m_startBtn);
    tc->addLayout(startRow);

    lp->addWidget(topCard);

    m_listScroll = new QScrollArea(m_listPage);
    m_listScroll->setWidgetResizable(true);
    m_listScroll->setStyleSheet("QScrollArea{border:none;background:transparent;}");
    m_listContainer = new QWidget(m_listScroll);
    m_listScroll->setWidget(m_listContainer);
    lp->addWidget(m_listScroll, 1);

    m_stack->addWidget(m_listPage);

    // ================= 复习模式（现有复习卡片流程） =================
    m_reviewPage = new QWidget(m_stack);
    auto *rp = new QVBoxLayout(m_reviewPage);
    rp->setContentsMargins(0, 0, 0, 0);
    rp->setSpacing(12);

    m_backBtn = new QPushButton("← 返回列表", m_reviewPage);
    m_backBtn->setStyleSheet("QPushButton{background:transparent;color:#6366f1;border:none;"
                             "font-size:13px;} QPushButton:hover{color:#4f46e5;}");
    m_backBtn->setCursor(Qt::PointingHandCursor);
    connect(m_backBtn, &QPushButton::clicked, this, &PageEbbinghaus::onBackToList);
    rp->addWidget(m_backBtn, 0, Qt::AlignLeft);

    auto *scroll = new QScrollArea(m_reviewPage);
    scroll->setWidgetResizable(true);
    scroll->setStyleSheet("QScrollArea{border:none;background:transparent;}");
    auto *card = new QFrame(scroll);
    card->setStyleSheet(kCardStyle);
    auto *cardL = new QVBoxLayout(card);
    cardL->setContentsMargins(28, 28, 28, 28);
    cardL->setSpacing(14);
    cardL->setAlignment(Qt::AlignTop);

    m_curve = new ForgettingCurveWidget(card);

    m_wordLabel = new QLabel(card);
    m_wordLabel->setStyleSheet("color:#111827; font-size:30px; font-weight:700;");
    m_wordLabel->setWordWrap(true);
    m_phoneticLabel = new QLabel(card);
    m_phoneticLabel->setStyleSheet("color:#6b7280; font-size:15px;");
    m_meaningLabel = new QLabel(card);
    m_meaningLabel->setStyleSheet("color:#374151; font-size:15px;");
    m_meaningLabel->setWordWrap(true);

    m_statusLabel = new QLabel(card);
    m_statusLabel->setStyleSheet("color:#9ca3af; font-size:13px;");
    m_statusLabel->setWordWrap(true);

    m_questionLabel = new QLabel(card);
    m_questionLabel->setStyleSheet("color:#111827; font-size:16px; font-weight:500;");
    m_questionLabel->setWordWrap(true);

    m_optionGroup = new QButtonGroup(card);
    m_optionGroup->setExclusive(true);
    for (int i = 0; i < 4; ++i) {
        auto *b = new QPushButton(card);
        b->setVisible(false);
        b->setStyleSheet(kOptionBtn);
        b->setCursor(Qt::PointingHandCursor);
        m_optionBtns.append(b);
        m_optionGroup->addButton(b, i);
    }
    connect(m_optionGroup, QOverload<int>::of(&QButtonGroup::idClicked),
            this, &PageEbbinghaus::onOptionClicked);

    m_explainLabel = new QLabel(card);
    m_explainLabel->setStyleSheet("color:#4b5563; font-size:13px; background:#f9fafb;"
                                  "border-radius:8px; padding:10px 12px;");
    m_explainLabel->setWordWrap(true);

    m_nextBtn = new QPushButton("→ 下一张", card);
    m_nextBtn->setStyleSheet(kPrimaryBtn);
    m_nextBtn->setCursor(Qt::PointingHandCursor);
    connect(m_nextBtn, &QPushButton::clicked, this, &PageEbbinghaus::onNextClicked);

    m_rememberedBtn = new QPushButton("✓ 我记住了", card);
    m_rememberedBtn->setStyleSheet(kGreenBtn);
    m_rememberedBtn->setCursor(Qt::PointingHandCursor);
    connect(m_rememberedBtn, &QPushButton::clicked, this, &PageEbbinghaus::onRememberedClicked);

    m_forgotBtn = new QPushButton("✗ 没记住", card);
    m_forgotBtn->setStyleSheet(kRedBtn);
    m_forgotBtn->setCursor(Qt::PointingHandCursor);
    connect(m_forgotBtn, &QPushButton::clicked, this, &PageEbbinghaus::onForgotClicked);

    cardL->addWidget(m_curve);
    cardL->addWidget(m_wordLabel);
    cardL->addWidget(m_phoneticLabel);
    cardL->addWidget(m_meaningLabel);
    cardL->addWidget(m_statusLabel);
    cardL->addWidget(m_questionLabel);
    for (auto *b : m_optionBtns)
        cardL->addWidget(b);
    cardL->addWidget(m_explainLabel);

    auto *btnRow = new QHBoxLayout;
    btnRow->addWidget(m_rememberedBtn);
    btnRow->addWidget(m_forgotBtn);
    btnRow->addStretch(1);
    btnRow->addWidget(m_nextBtn);
    cardL->addLayout(btnRow);

    cardL->addStretch(1);

    scroll->setWidget(card);
    rp->addWidget(scroll, 1);

    m_stack->addWidget(m_reviewPage);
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
    q.prepare("SELECT rs.word_id, w.word, w.meaning, w.phonetic, rs.box, rs.next_review "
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
            m["next_review"] = q.value(5);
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
    loadWordList();          // 列表模式：载入全部已知单词
    updateStats();
    m_stack->setCurrentWidget(m_listPage);
    buildList();
    if (!m_wordList.isEmpty())
        selectWord(0);       // 默认选中最紧迫（下次复习最近）的单词
    else {
        m_selectedIndex = -1;
        m_listCurve->setCurrentBox(-1);
        m_listWordLabel->setText("还没有已认识的单词");
        m_countdownLabel->setText("去单词本里点\"认识\"，它们会出现在这里～");
    }
    updateStartButton();
}

// ===================== 列表模式：已知单词清单 =====================
void PageEbbinghaus::loadWordList()
{
    m_wordList.clear();
    QSqlQuery q;
    q.prepare("SELECT rs.word_id, w.word, w.meaning, w.phonetic, rs.box, rs.next_review "
              "FROM review_schedule rs JOIN words w ON w.id = rs.word_id "
              "WHERE rs.user_id = ? ORDER BY rs.next_review ASC");
    q.addBindValue(m_userId);
    if (q.exec()) {
        while (q.next()) {
            QVariantMap m;
            m["word_id"]     = q.value(0);
            m["word"]        = q.value(1);
            m["meaning"]     = q.value(2);
            m["phonetic"]    = q.value(3);
            m["box"]         = q.value(4);
            m["next_review"] = q.value(5);
            m_wordList.append(m);
        }
    } else {
        qDebug() << "loadWordList 失败：" << q.lastError().text();
    }
}

// 列表项右侧状态文案（紧凑）
static QString listStatusText(int box, qint64 nextReview, qint64 now)
{
    if (box >= 99) return "已掌握 · 长期记忆";
    if (nextReview <= now) return "待巩固";
    qint64 d = nextReview - now;
    if (d < 3600)       return QString("%1 分钟后").arg(d / 60);
    if (d < 86400)      return QString("%1 小时后").arg(d / 3600);
    if (d < 30 * 86400) return QString("%1 天后").arg(d / 86400);
    return "长期记忆";
}

void PageEbbinghaus::buildList()
{
    // 清空旧的列表控件
    if (QLayout *old = m_listContainer->layout()) {
        while (auto *child = old->takeAt(0)) {
            if (auto *w = child->widget()) delete w;
            delete child;
        }
        delete old;
    }
    auto *lay = new QVBoxLayout(m_listContainer);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(8);

    qint64 now = QDateTime::currentSecsSinceEpoch();
    m_listButtons.clear();
    for (int i = 0; i < m_wordList.size(); ++i) {
        const QVariantMap &m = m_wordList[i];
        int box = m["box"].toInt();
        qint64 nr = m["next_review"].toLongLong();
        bool due = (nr <= now) && (box < 99);

        QString word = m["word"].toString();
        QString ph   = m["phonetic"].toString();
        QString sub  = QString("%1　·　L%2　·　%3")
                          .arg(ph)
                          .arg(box >= 99 ? "∞" : QString::number(box))
                          .arg(listStatusText(box, nr, now));
        auto *b = new QPushButton(QString("%1\n%2").arg(word, sub), m_listContainer);
        b->setCursor(Qt::PointingHandCursor);
        b->setMinimumHeight(52);
        b->setProperty("due", due);
        b->setStyleSheet(due ? kListItemDue : kListItem);
        connect(b, &QPushButton::clicked, this, [this, i]() { selectWord(i); });
        lay->addWidget(b);
        m_listButtons.append(b);
    }
    lay->addStretch(1);

    // 重新应用选中高亮
    if (m_selectedIndex >= 0 && m_selectedIndex < m_listButtons.size())
        m_listButtons[m_selectedIndex]->setStyleSheet(kListItemSel);
}

void PageEbbinghaus::selectWord(int index)
{
    if (index < 0 || index >= m_wordList.size()) return;
    m_selectedIndex = index;
    const QVariantMap &m = m_wordList[index];
    int box = m["box"].toInt();
    qint64 nr = m["next_review"].toLongLong();
    qint64 now = QDateTime::currentSecsSinceEpoch();

    m_listCurve->setCurrentBox(box, nr);
    m_listWordLabel->setText(QString("<b>%1</b>　%2")
                                 .arg(m["word"].toString(), m["phonetic"].toString()));
    if (box >= 99)
        m_countdownLabel->setText("✅ 已掌握 · 长期记忆");
    else if (nr <= now)
        m_countdownLabel->setText("⏰ 现在就该巩固啦！点\"开始巩固\"一起复习");
    else
        m_countdownLabel->setText("🕒 距下次复习还有 " + formatCountdown(nr - now));

    // 高亮选中项；其余项保留"待巩固"橙标
    for (int j = 0; j < m_listButtons.size(); ++j) {
        if (j == index)
            m_listButtons[j]->setStyleSheet(kListItemSel);
        else
            m_listButtons[j]->setStyleSheet(m_listButtons[j]->property("due").toBool()
                                            ? kListItemDue : kListItem);
    }
}

void PageEbbinghaus::updateStartButton()
{
    int due = 0;
    QSqlQuery q;
    q.prepare("SELECT COUNT(*) FROM review_schedule "
              "WHERE user_id = ? AND box < 99 AND next_review <= ?");
    q.addBindValue(m_userId);
    q.addBindValue(QDateTime::currentSecsSinceEpoch());
    if (q.exec() && q.next()) due = q.value(0).toInt();

    if (due > 0) {
        m_startBtn->setText(QString("▶ 开始巩固（%1）").arg(due));
        m_startBtn->setEnabled(true);
    } else {
        m_startBtn->setText("✓ 暂无待巩固单词");
        m_startBtn->setEnabled(false);
    }
}

void PageEbbinghaus::onStartReviewClicked()
{
    loadDueQueue();
    if (m_queue.isEmpty()) { updateStartButton(); return; }
    m_idx = 0;
    m_quizCache.clear();
    m_genQueue.clear();
    m_genInFlight = false;
    m_pendingWordId = -1;
    m_stack->setCurrentWidget(m_reviewPage);
    updateStats();
    showCurrent();
    ensureQuizGeneratedAll();   // 为所有到期单词确定语法题
}

void PageEbbinghaus::onBackToList()
{
    refresh();                  // 重新载入列表与统计，回到列表模式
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
    m_statusLabel->clear();
}

void PageEbbinghaus::showCurrent()
{
    resetCard();
    if (m_idx < 0 || m_idx >= m_queue.size()) {
        m_wordLabel->clear();
        m_phoneticLabel->clear();
        m_statusLabel->setText("🎉 本轮复习完成，休息一下吧！");
        m_curve->setCurrentBox(-1);
        return;
    }
    QVariantMap m = m_queue[m_idx];
    int wid = m["word_id"].toInt();
    m_wordLabel->setText(m["word"].toString());
    m_phoneticLabel->setText(m["phonetic"].toString());
    m_statusLabel->setText(QString("第 %1 / %2 张　·　记忆箱 L%3")
                               .arg(m_idx + 1).arg(m_queue.size()).arg(m["box"].toInt()));
    m_curve->setCurrentBox(m["box"].toInt(), m["next_review"].toLongLong());

    // 若本题已就绪则直接展示；否则显示"出题中"，待响应到达后自动填入
    if (m_quizCache.contains(wid)) {
        const QuizItem &q = m_quizCache[wid];
        if (q.ready && !q.fallback)
            displayQuiz(q);
        else if (q.ready && q.fallback)
            displayFallback(q);
        else
            m_statusLabel->setText("🤖 AI 正在出题…");
    } else {
        m_statusLabel->setText("🤖 AI 正在出题…");
    }
}

// 为所有到期单词排队请求语法题（仅在尚未请求过时入队）
void PageEbbinghaus::ensureQuizGeneratedAll()
{
    for (const QVariantMap &m : m_queue) {
        int wid = m["word_id"].toInt();
        if (!m_quizCache.contains(wid))
            m_quizCache.insert(wid, QuizItem());
        if (!m_quizCache[wid].requested)
            m_genQueue.append(wid);
    }
    pumpGeneration();
}

// 串行发起下一个请求，避免多请求并发导致响应与单词错配
void PageEbbinghaus::pumpGeneration()
{
    if (m_genInFlight) return;
    if (m_genQueue.isEmpty()) return;

    int wid = m_genQueue.takeFirst();
    m_pendingWordId = wid;
    m_quizCache[wid].requested = true;
    m_genInFlight = true;

    // 读取最新 Key：构造时传入的 m_apiKey 可能还是空的（当时用户尚未在首页输入），
    // 因此实时从首页持久化位置（QSettings）读取；读到了就缓存起来供后续卡片复用。
    QString key = m_apiKey;
    if (key.isEmpty()) {
        QSettings settings("EnglishVocabularyHelper", "xiaoxueqi791");
        key = settings.value("deepseek/apiKey").toString().trimmed();
        m_apiKey = key;
    }

    // 取出该 word 的原文与释义
    QString word, meaning;
    for (const QVariantMap &m : m_queue) {
        if (m["word_id"].toInt() == wid) {
            word = m["word"].toString();
            meaning = m["meaning"].toString();
            break;
        }
    }
    m_ai->generateQuiz(word, meaning, key);
}

void PageEbbinghaus::onQuizReady(const QString &question, const QStringList &options,
                                 int answerIndex, const QString &explanation,
                                 const QString &example)
{
    int wid = m_pendingWordId;
    QuizItem &q = m_quizCache[wid];

    // 去除选项文本自身可能携带的 "A." / "A)" 前缀，避免与下方统一加的 "A. " 重复。
    // 循环剥离可处理 "A. A. xxx" 这类双重前缀（部分模型会重复输出）。
    QStringList cleaned;
    cleaned.reserve(options.size());
    for (const QString &o : options) {
        QString s = o.trimmed();
        while (s.size() >= 2 && s[0].isLetter() && (s[1] == '.' || s[1] == ')'))
            s = s.mid(2).trimmed();
        cleaned.append(s);
    }

    q.question = question;
    q.options = cleaned;
    q.answerIndex = answerIndex;
    q.explanation = explanation;
    q.example = example;
    q.ready = true;
    q.fallback = false;
    m_genInFlight = false;

    // 若响应属于当前卡片，直接展示
    if (m_idx >= 0 && m_idx < m_queue.size() && m_queue[m_idx]["word_id"].toInt() == wid)
        displayQuiz(q);

    pumpGeneration();   // 继续为剩余单词出题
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
    // 任何 AI 失败（无 Key / 网络 / 解析）都退化为手动回忆模式（针对当前在途单词）
    int wid = m_pendingWordId;
    if (m_quizCache.contains(wid)) {
        m_quizCache[wid].fallback = true;
        m_quizCache[wid].fallbackReason = message;
        m_quizCache[wid].ready = true;
    }
    m_genInFlight = false;
    if (m_idx >= 0 && m_idx < m_queue.size() && m_queue[m_idx]["word_id"].toInt() == wid)
        displayFallback(m_quizCache[wid]);
    pumpGeneration();   // 继续为剩余单词出题
}

void PageEbbinghaus::displayQuiz(const QuizItem &q)
{
    m_curQuestion = q.question;
    m_curOptions = q.options;
    m_curAnswer = q.answerIndex;
    m_curExplanation = q.explanation;
    m_curExample = q.example;
    showQuiz();
}

void PageEbbinghaus::displayFallback(const QuizItem &q)
{
    m_fallback = true;
    m_answered = true;
    m_lastRemembered = false;
    if (m_idx >= 0 && m_idx < m_queue.size())
        m_meaningLabel->setText("释义：" + m_queue[m_idx]["meaning"].toString());
    m_meaningLabel->setVisible(true);
    m_questionLabel->setVisible(false);
    for (auto *b : m_optionBtns) b->setVisible(false);
    m_explainLabel->setVisible(false);
    m_statusLabel->setText(q.fallbackReason + "（已切换为手动回忆模式：凭印象判断是否记住）");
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
