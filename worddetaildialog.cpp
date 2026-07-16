#include "worddetaildialog.h"
#include "aiservice.h"
#include "wordmanager.h"
#include "usermanager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QProcess>
#include <QShortcut>

// ================================================================================
// 构造函数
// ================================================================================

// 构造函数（带导航列表）
WordDetailDialog::WordDetailDialog(const QVector<int> &wordIds, int currentIndex,
                                   int userId, const QString &apiKey,
                                   QWidget *parent)
    : QDialog(parent)
    , m_wordIds(wordIds)
    , m_currentIndex(currentIndex)
    , m_userId(userId)
    , m_apiKey(apiKey)
    , m_isFavorite(false)
    , m_isKnown(false)
    , m_aiService(nullptr)
{
    // 确保当前索引有效
    if (m_wordIds.isEmpty()) {
        reject();
        return;
    }
    if (m_currentIndex < 0) m_currentIndex = 0;
    if (m_currentIndex >= m_wordIds.size()) m_currentIndex = m_wordIds.size() - 1;

    // 加载当前单词
    WordManager wm;
    if (!wm.getWordById(m_wordIds[m_currentIndex], m_word)) {
        reject();
        return;
    }

    // 查询状态
    UserManager um;
    m_isFavorite = um.isFavorite(userId, m_wordIds[m_currentIndex]);
    m_isKnown = um.isWordKnown(userId, m_wordIds[m_currentIndex]);

    // 设置 UI
    setupUI();
    applyStyle();

    // 初始化状态
    if (m_isKnown) {
        m_knownBtn->setText("已标记「认识」");
        m_knownBtn->setEnabled(false);
    } else if (um.isWordUnknown(userId, m_wordIds[m_currentIndex])) {
        m_unknownBtn->setText("已标记「不认识」");
        m_unknownBtn->setEnabled(false);
    }
    updateNavState();
}

// 构造函数（单个单词，无导航）
WordDetailDialog::WordDetailDialog(int wordId, int userId, const QString &apiKey,
                                   QWidget *parent)
    : WordDetailDialog({wordId}, 0, userId, apiKey, parent)
{
}

// ================================================================================
// UI 设置
// ================================================================================

void WordDetailDialog::setupUI()
{
    setWindowTitle("单词详情");
    setFixedSize(700, 420);

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);

    QWidget *detailCard = new QWidget(this);
    detailCard->setObjectName("detailCard");

    QVBoxLayout *cardLayout = new QVBoxLayout(detailCard);
    cardLayout->setContentsMargins(42, 16, 42, 28);
    cardLayout->setSpacing(10);

    // ---- 导航栏（顶部） ----
    bool hasNav = m_wordIds.size() > 1;
    QHBoxLayout *navLayout = new QHBoxLayout();
    navLayout->setSpacing(8);

    m_positionLabel = new QLabel(detailCard);
    m_positionLabel->setObjectName("positionLabel");
    m_positionLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    m_prevBtn = new QPushButton("← 上一个", detailCard);
    m_prevBtn->setObjectName("navBtn");
    m_prevBtn->setCursor(Qt::PointingHandCursor);
    connect(m_prevBtn, &QPushButton::clicked, this, &WordDetailDialog::onPrevClicked);

    m_nextBtn = new QPushButton("下一个 →", detailCard);
    m_nextBtn->setObjectName("navBtn");
    m_nextBtn->setCursor(Qt::PointingHandCursor);
    connect(m_nextBtn, &QPushButton::clicked, this, &WordDetailDialog::onNextClicked);

    navLayout->addWidget(m_positionLabel);
    navLayout->addStretch();
    navLayout->addWidget(m_prevBtn);
    navLayout->addWidget(m_nextBtn);

    if (!hasNav) {
        m_prevBtn->setVisible(false);
        m_nextBtn->setVisible(false);
        m_positionLabel->setVisible(false);
    }

    // ---- 快捷键提示 ----
    m_shortcutHint = new QLabel("← → 切换  |  Space 翻转  |  K 认识  |  U 不认识  |  Esc 关闭", detailCard);
    m_shortcutHint->setObjectName("shortcutHint");
    m_shortcutHint->setAlignment(Qt::AlignCenter);
    if (!hasNav) m_shortcutHint->setVisible(false);

    // ---- 正面：单词大标题 ----
    m_wordTitleLabel = new QLabel(m_word.word, detailCard);
    m_wordTitleLabel->setObjectName("wordTitleLabel");
    m_wordTitleLabel->setAlignment(Qt::AlignCenter);

    // ---- 音标按钮（点击朗读） ----
    m_phoneticLabel = new QPushButton(
        QString("%1  %2")
            .arg(QString::fromUtf8("\xF0\x9F\x94\x8A"))
            .arg(m_word.phonetic.isEmpty() ? "暂无音标" : m_word.phonetic),
        detailCard);
    m_phoneticLabel->setObjectName("phoneticLabel");
    m_phoneticLabel->setCursor(Qt::PointingHandCursor);
    m_phoneticLabel->setToolTip("点击朗读单词发音");

    connect(m_phoneticLabel, &QPushButton::clicked, this, [this]() {
        QString psCmd = QString(
            "Add-Type -AssemblyName System.Speech; "
            "$s = New-Object System.Speech.Synthesis.SpeechSynthesizer; "
            "$word = '%1'; "
            "if ($word -match '[\\u3040-\\u309F\\u30A0-\\u30FF]') { "
            "  $ja = $s.GetInstalledVoices() | Where-Object { "
            "    $_.VoiceInfo.Culture.Name -like 'ja*' "
            "  } | Select-Object -First 1; "
            "  if ($ja) { $s.SelectVoice($ja.VoiceInfo.Name) } "
            "}; "
            "$s.Speak($word)")
            .arg(m_word.word);
        QProcess::startDetached("powershell", {"-Command", psCmd});
    });

    // ---- 正面提示 ----
    m_hintLabel = new QLabel("点击「翻转卡片」查看释义", detailCard);
    m_hintLabel->setObjectName("infoLabel");
    m_hintLabel->setAlignment(Qt::AlignCenter);

    // ---- 反面：释义标题（默认隐藏） ----
    m_meaningTitleLabel = new QLabel("中文释义", detailCard);
    m_meaningTitleLabel->setObjectName("meaningTitleLabel");
    m_meaningTitleLabel->setAlignment(Qt::AlignCenter);
    m_meaningTitleLabel->setVisible(false);

    // ---- 反面：释义正文（默认隐藏） ----
    m_meaningLabel = new QLabel(m_word.meaning, detailCard);
    m_meaningLabel->setObjectName("meaningCardLabel");
    m_meaningLabel->setAlignment(Qt::AlignCenter);
    m_meaningLabel->setWordWrap(true);
    m_meaningLabel->setVisible(false);

    // ---- 反面：等级 + 编号信息（默认隐藏） ----
    m_meaningMetaLabel = new QLabel(
        QString("等级：%1    编号：%2")
            .arg(m_word.tag.isEmpty() ? "暂无" : m_word.tag)
            .arg(m_word.id),
        detailCard);
    m_meaningMetaLabel->setObjectName("meaningMetaLabel");
    m_meaningMetaLabel->setAlignment(Qt::AlignCenter);
    m_meaningMetaLabel->setVisible(false);

    // ---- 翻转按钮 ----
    m_flipBtn = new QPushButton("显示释义 (Space)", detailCard);
    m_flipBtn->setObjectName("flipBtn");
    m_flipBtn->setToolTip("翻转卡片 (Space)");
    connect(m_flipBtn, &QPushButton::clicked, this, &WordDetailDialog::onFlipClicked);

    // ---- AI 例句区域 ----
    m_exampleLabel = new QLabel(detailCard);
    m_exampleLabel->setObjectName("exampleLabel");
    m_exampleLabel->setWordWrap(true);
    m_exampleLabel->setVisible(false);

    m_aiService = new AIService(this);
    m_exampleBtn = new QPushButton("AI 生成例句", detailCard);
    m_exampleBtn->setObjectName("exampleBtn");

    connect(m_aiService, &AIService::exampleReady, this, [this](const QString &example) {
        m_exampleLabel->setText(example);
        m_exampleLabel->setVisible(true);
        m_exampleLabel->setStyleSheet("");
        m_exampleBtn->setText("重新生成例句");
        m_exampleBtn->setEnabled(true);
        setFixedSize(700, 520);
    });

    connect(m_aiService, &AIService::errorOccurred, this, [this](const QString &message) {
        m_exampleLabel->setText(QString("生成失败：%1").arg(message));
        m_exampleLabel->setStyleSheet("color: #dc2626;");
        m_exampleLabel->setVisible(true);
        m_exampleBtn->setText("重新生成例句");
        m_exampleBtn->setEnabled(true);
        setFixedSize(700, 520);
    });

    connect(m_exampleBtn, &QPushButton::clicked, this, &WordDetailDialog::onAiExampleClicked);

    // ---- 认识 / 不认识按钮 ----
    m_knownBtn = new QPushButton("认识 (K)", detailCard);
    m_knownBtn->setObjectName("knownBtn");
    m_knownBtn->setToolTip("标记为认识 (K)");
    connect(m_knownBtn, &QPushButton::clicked, this, &WordDetailDialog::onKnownClicked);

    m_unknownBtn = new QPushButton("不认识 (U)", detailCard);
    m_unknownBtn->setObjectName("unknownBtn");
    m_unknownBtn->setToolTip("标记为不认识 (U)");
    connect(m_unknownBtn, &QPushButton::clicked, this, &WordDetailDialog::onUnknownClicked);

    // ---- 收藏按钮 ----
    m_favoriteBtn = new QPushButton(m_isFavorite ? "已收藏" : "收藏", detailCard);
    m_favoriteBtn->setObjectName("favoriteBtn");
    connect(m_favoriteBtn, &QPushButton::clicked, this, &WordDetailDialog::onFavoriteClicked);

    // ---- 关闭按钮 ----
    QPushButton *closeBtn = new QPushButton("关闭 (Esc)", detailCard);
    closeBtn->setObjectName("closeBtn");
    closeBtn->setToolTip("关闭弹窗 (Esc)");
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);

    // ---- 底部按钮布局 ----
    QHBoxLayout *buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(8);
    buttonLayout->addStretch();
    buttonLayout->addWidget(m_knownBtn);
    buttonLayout->addWidget(m_unknownBtn);
    buttonLayout->addWidget(m_favoriteBtn);
    buttonLayout->addWidget(m_flipBtn);
    buttonLayout->addWidget(m_exampleBtn);
    buttonLayout->addWidget(closeBtn);
    buttonLayout->addStretch();

    // ---- 组装布局 ----
    cardLayout->addLayout(navLayout);
    cardLayout->addWidget(m_shortcutHint);
    cardLayout->addStretch();
    cardLayout->addWidget(m_wordTitleLabel);
    cardLayout->addWidget(m_phoneticLabel);
    cardLayout->addWidget(m_hintLabel);
    cardLayout->addWidget(m_meaningTitleLabel);
    cardLayout->addWidget(m_meaningLabel);
    cardLayout->addWidget(m_meaningMetaLabel);
    cardLayout->addStretch();
    cardLayout->addWidget(m_exampleLabel);
    cardLayout->addLayout(buttonLayout);

    mainLayout->addWidget(detailCard);

    // ---- 键盘快捷键（QShortcut 不依赖焦点，不会被按钮拦截） ----
    QShortcut *scLeft  = new QShortcut(QKeySequence(Qt::Key_Left),  this);
    QShortcut *scRight = new QShortcut(QKeySequence(Qt::Key_Right), this);
    QShortcut *scSpace = new QShortcut(QKeySequence(Qt::Key_Space), this);
    QShortcut *scK     = new QShortcut(QKeySequence(Qt::Key_K),     this);
    QShortcut *scU     = new QShortcut(QKeySequence(Qt::Key_U),     this);
    QShortcut *scEsc   = new QShortcut(QKeySequence(Qt::Key_Escape),this);

    connect(scLeft,  &QShortcut::activated, this, &WordDetailDialog::onPrevClicked);
    connect(scRight, &QShortcut::activated, this, &WordDetailDialog::onNextClicked);
    connect(scSpace, &QShortcut::activated, this, &WordDetailDialog::onFlipClicked);
    connect(scEsc,   &QShortcut::activated, this, &QDialog::accept);

    connect(scK, &QShortcut::activated, this, [this]() {
        if (m_knownBtn->isEnabled()) onKnownClicked();
    });
    connect(scU, &QShortcut::activated, this, [this]() {
        if (m_unknownBtn->isEnabled()) onUnknownClicked();
    });
}

// ================================================================================
// 样式设置
// ================================================================================

void WordDetailDialog::applyStyle()
{
    setStyleSheet(R"(
        QDialog {
            background-color: #dff0ff;
            border: 2px solid #60a5fa;
            border-radius: 12px;
        }

        QLabel#wordTitleLabel {
            color: #2563eb;
            font-size: 56px;
            font-weight: 700;
        }

        #phoneticLabel {
            color: #2563eb;
            font-size: 15px;
            font-weight: 600;
            background: transparent;
            border: none;
            padding: 4px 8px;
        }
        #phoneticLabel:hover {
            color: #1d4ed8;
            text-decoration: underline;
        }

        QLabel#infoLabel {
            color: #7c9cf4;
            font-size: 14px;
            font-weight: 600;
            line-height: 22px;
        }

        QLabel#shortcutHint {
            color: #9ca3af;
            font-size: 12px;
        }

        QLabel#meaningCardLabel {
            background-color: #f8fbff;
            color: #1f2937;
            border: 1px solid #d7e8ff;
            border-radius: 18px;
            padding: 24px;
            font-size: 22px;
            font-weight: 600;
            line-height: 32px;
        }

        QLabel#meaningTitleLabel {
            color: #2563eb;
            font-size: 18px;
            font-weight: 700;
        }

        QLabel#meaningMetaLabel {
            color: #64748b;
            font-size: 13px;
            font-weight: 600;
            background-color: #eef4ff;
            border: 1px solid #dbeafe;
            border-radius: 10px;
            padding: 8px 12px;
        }

        QLabel#exampleLabel {
            background-color: #ffffff;
            color: #374151;
            border: 1px solid #bfdbfe;
            border-radius: 10px;
            padding: 12px;
            font-size: 13px;
            line-height: 22px;
        }

        QWidget#detailCard {
            background-color: #eaf6ff;
            border: 1px solid #93c5fd;
            border-radius: 14px;
        }

        /* 位置指示器 */
        QLabel#positionLabel {
            color: #64748b;
            font-size: 13px;
            font-weight: 600;
        }

        /* 导航按钮 */
        QPushButton#navBtn {
            background-color: #e0e7ff;
            color: #4338ca;
            border: 1px solid #c7d2fe;
            border-radius: 6px;
            padding: 4px 14px;
            font-size: 12px;
            font-weight: 600;
        }
        QPushButton#navBtn:hover {
            background-color: #c7d2fe;
        }
        QPushButton#navBtn:disabled {
            background-color: #f1f5f9;
            color: #94a3b8;
            border-color: #e2e8f0;
        }

        /* 通用按钮 */
        QPushButton {
            background-color: #2563eb;
            color: #ffffff;
            border: none;
            border-radius: 8px;
            padding: 6px 14px;
            font-size: 13px;
            font-weight: 600;
        }
        QPushButton:hover {
            background-color: #1d4ed8;
        }

        QPushButton#flipBtn {
            background-color: #3b82f6;
            color: #ffffff;
            border: none;
            font-size: 14px;
        }
        QPushButton#flipBtn:hover {
            background-color: #2563eb;
        }

        QPushButton#exampleBtn {
            background-color: #8b5cf6;
        }
        QPushButton#exampleBtn:hover {
            background-color: #7c3aed;
        }

        QPushButton#knownBtn {
            background-color: #22c55e;
            color: #ffffff;
        }
        QPushButton#knownBtn:hover {
            background-color: #16a34a;
        }
        QPushButton#knownBtn:disabled {
            background-color: #a7f3d0;
            color: #166534;
        }

        QPushButton#unknownBtn {
            background-color: #f59e0b;
            color: #ffffff;
        }
        QPushButton#unknownBtn:hover {
            background-color: #d97706;
        }
        QPushButton#unknownBtn:disabled {
            background-color: #fde68a;
            color: #92400e;
        }

        QPushButton#favoriteBtn {
            background-color: #fbbf24;
            color: #78350f;
        }
        QPushButton#favoriteBtn:hover {
            background-color: #f59e0b;
        }

        QPushButton#closeBtn {
            background-color: #fff1f2;
            color: #dc2626;
            border: 1px solid #fecdd3;
        }
        QPushButton#closeBtn:hover {
            background-color: #ffe4e6;
        }
    )");
}

// ================================================================================
// 导航与状态管理
// ================================================================================

void WordDetailDialog::loadWord(int wordId)
{
    WordManager wm;
    if (!wm.getWordById(wordId, m_word)) return;

    UserManager um;

    // 刷新文本内容
    m_wordTitleLabel->setText(m_word.word);
    m_phoneticLabel->setText(
        QString("%1  %2")
            .arg(QString::fromUtf8("\xF0\x9F\x94\x8A"))
            .arg(m_word.phonetic.isEmpty() ? "暂无音标" : m_word.phonetic));
    m_meaningLabel->setText(m_word.meaning);
    m_meaningMetaLabel->setText(
        QString("等级：%1    编号：%2")
            .arg(m_word.tag.isEmpty() ? "暂无" : m_word.tag)
            .arg(m_word.id));

    // 刷新收藏状态
    m_isFavorite = um.isFavorite(m_userId, wordId);
    m_favoriteBtn->setText(m_isFavorite ? "已收藏" : "收藏");

    // 刷新学习状态
    m_isKnown = um.isWordKnown(m_userId, wordId);
    if (m_isKnown) {
        m_knownBtn->setText("已标记「认识」");
        m_knownBtn->setEnabled(false);
        m_unknownBtn->setText("不认识 (U)");
        m_unknownBtn->setEnabled(true);
    } else if (um.isWordUnknown(m_userId, wordId)) {
        m_unknownBtn->setText("已标记「不认识」");
        m_unknownBtn->setEnabled(false);
        m_knownBtn->setText("认识 (K)");
        m_knownBtn->setEnabled(true);
    } else {
        m_knownBtn->setText("认识 (K)");
        m_knownBtn->setEnabled(true);
        m_unknownBtn->setText("不认识 (U)");
        m_unknownBtn->setEnabled(true);
    }

    // 隐藏例句（切换单词时重置）
    m_exampleLabel->setVisible(false);
    m_exampleLabel->setStyleSheet("");
    m_exampleBtn->setText("AI 生成例句");
    m_exampleBtn->setEnabled(true);

    // 重置为正面
    resetToFront();

    // 更新导航状态
    updateNavState();
}

void WordDetailDialog::navigateTo(int index)
{
    if (index < 0 || index >= m_wordIds.size()) return;
    m_currentIndex = index;
    loadWord(m_wordIds[index]);
}

void WordDetailDialog::updateNavState()
{
    if (m_wordIds.size() <= 1) return;

    int pos = m_currentIndex + 1;
    int total = m_wordIds.size();
    m_positionLabel->setText(QString("第 %1 / %2 个").arg(pos).arg(total));
    m_prevBtn->setEnabled(m_currentIndex > 0);
    m_nextBtn->setEnabled(m_currentIndex < m_wordIds.size() - 1);
}

void WordDetailDialog::resetToFront()
{
    m_wordTitleLabel->setVisible(true);
    m_phoneticLabel->setVisible(true);
    m_hintLabel->setVisible(true);
    m_meaningTitleLabel->setVisible(false);
    m_meaningLabel->setVisible(false);
    m_meaningMetaLabel->setVisible(false);
    m_flipBtn->setText("显示释义 (Space)");
}

// ================================================================================
// 事件处理
// ================================================================================

void WordDetailDialog::onFlipClicked()
{
    bool showMeaning = !m_meaningLabel->isVisible();

    m_wordTitleLabel->setVisible(!showMeaning);
    m_phoneticLabel->setVisible(!showMeaning);
    m_hintLabel->setVisible(!showMeaning);
    m_meaningTitleLabel->setVisible(showMeaning);
    m_meaningLabel->setVisible(showMeaning);
    m_meaningMetaLabel->setVisible(showMeaning);

    m_flipBtn->setText(showMeaning ? "显示单词 (Space)" : "显示释义 (Space)");
}

void WordDetailDialog::onAiExampleClicked()
{
    m_exampleLabel->setText("AI 正在生成例句，请稍等...");
    m_exampleLabel->setStyleSheet("");
    m_exampleLabel->setVisible(true);
    m_exampleBtn->setText("生成中...");
    m_exampleBtn->setEnabled(false);
    setFixedSize(700, 520);

    m_aiService->generateExample(m_word.word, m_word.meaning, m_apiKey);
}

void WordDetailDialog::onKnownClicked()
{
    UserManager um;
    um.addStudyLog(m_userId, m_word.id, true);
    um.removeUnknownRecord(m_userId, m_word.id);

    m_knownBtn->setText("已标记「认识」");
    m_knownBtn->setEnabled(false);
    m_unknownBtn->setText("不认识 (U)");
    m_unknownBtn->setEnabled(true);
    m_isKnown = true;
}

void WordDetailDialog::onUnknownClicked()
{
    UserManager um;
    um.addStudyLog(m_userId, m_word.id, false);
    um.addUnknownRecord(m_userId, m_word.id);

    m_unknownBtn->setText("已标记「不认识」");
    m_unknownBtn->setEnabled(false);
    m_knownBtn->setText("认识 (K)");
    m_knownBtn->setEnabled(true);
    m_isKnown = false;
}

void WordDetailDialog::onFavoriteClicked()
{
    UserManager um;
    bool success;

    if (m_isFavorite) {
        success = um.removeFavorite(m_userId, m_word.id);
        if (success) {
            m_isFavorite = false;
            m_favoriteBtn->setText("收藏");
        }
    } else {
        success = um.addFavorite(m_userId, m_word.id);
        if (success) {
            m_isFavorite = true;
            m_favoriteBtn->setText("已收藏");
        }
    }
}

void WordDetailDialog::onPrevClicked()
{
    if (m_currentIndex > 0) {
        navigateTo(m_currentIndex - 1);
    }
}

void WordDetailDialog::onNextClicked()
{
    if (m_currentIndex < m_wordIds.size() - 1) {
        navigateTo(m_currentIndex + 1);
    }
}
