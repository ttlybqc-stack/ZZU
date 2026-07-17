// ================================================================================
// 文件：worddetaildialog.cpp
// 功能：单词详情弹窗的实现
// 所属：Qt 6.5 英语词汇学习应用 — 对话框层
// 概述：
//   实现单词详情弹窗的完整功能，包括：
//   - 两种构造模式：批量导航模式（wordId 列表）和单单词模式
//   - 翻转卡片效果：通过控件可见性切换模拟正面↔背面翻转
//   - AI 例句生成：异步调用 AIService，通过信号/槽回调展示结果
//   - 认识/不认识标记：更新 UserManager 数据库记录
//   - 收藏切换：添加/移除收藏
//   - 前言后语键盘快捷键：←→ 导航、Space 翻转、K 认识、U 不认识、Esc 关闭
//   - 音标朗读：通过 Windows SpeechSynthesizer (PowerShell) 实现 TTS 发音
// ================================================================================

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

// 【功能】批量模式构造函数 — 创建带前后导航的单词详情对话框
// 【参数】
//   wordIds      — 当前列表的所有单词 ID
//   currentIndex — 当前单词在列表中的位置（从 0 开始）
//   userId       — 当前登录用户 ID
//   apiKey       — DeepSeek API Key
//   parent       — 父窗口指针
// 【核心逻辑】
//   1. 校验索引有效性：列表为空直接 reject；索引超出范围则 clamp 到边界
//   2. 通过 WordManager::getWordById() 从数据库加载当前单词完整数据
//   3. 通过 UserManager 查询收藏状态（isFavorite）和已知状态（isWordKnown）
//   4. 调用 setupUI() 构建完整界面布局，applyStyle() 应用 QSS 样式表
//   5. 若单词已标记认识，禁用认识按钮显示"已标记「认识」"
//      若单词已标记不认识，禁用不认识按钮显示"已标记「不认识」"
//   6. 调用 updateNavState() 刷新导航按钮和位置指示器
WordDetailDialog::WordDetailDialog(const QVector<int> &wordIds, int currentIndex,
                                   int userId, const QString &apiKey,
                                   QWidget *parent)
    : QDialog(parent)
    , m_wordIds(wordIds)
    , m_currentIndex(currentIndex)
    , m_userId(userId)
    , m_apiKey(apiKey)
    , m_isFavorite(false)   // 默认未收藏
    , m_isKnown(false)      // 默认未标记认识
    , m_aiService(nullptr)  // 稍后在 setupUI 中创建
{
    // 校验：单词列表为空则直接关闭
    if (m_wordIds.isEmpty()) {
        reject();
        return;
    }

    // 确保当前索引有效（clamp 到有效范围）
    if (m_currentIndex < 0) m_currentIndex = 0;
    if (m_currentIndex >= m_wordIds.size()) m_currentIndex = m_wordIds.size() - 1;

    // 从数据库加载当前单词数据
    WordManager wm;
    if (!wm.getWordById(m_wordIds[m_currentIndex], m_word)) {
        reject();  // 加载失败则关闭
        return;
    }

    // 查询用户对该单词的状态（收藏 + 认识/不认识）
    UserManager um;
    m_isFavorite = um.isFavorite(userId, m_wordIds[m_currentIndex]);
    m_isKnown = um.isWordKnown(userId, m_wordIds[m_currentIndex]);

    // 构建 UI 界面
    setupUI();
    applyStyle();

    // 根据数据库状态初始化按钮文字和可用状态
    if (m_isKnown) {
        // 已标记认识：认识按钮显示为"已标记「认识」"并禁用
        m_knownBtn->setText("已标记「认识」");
        m_knownBtn->setEnabled(false);
    } else if (um.isWordUnknown(userId, m_wordIds[m_currentIndex])) {
        // 已标记不认识：不认识按钮显示为"已标记「不认识」"并禁用
        m_unknownBtn->setText("已标记「不认识」");
        m_unknownBtn->setEnabled(false);
    }

    // 刷新导航按钮启用/禁用状态
    updateNavState();
}

// 【功能】单单词模式构造函数 — 创建无导航的单词详情对话框
// 【参数】
//   wordId — 单词 ID
//   userId — 当前登录用户 ID
//   apiKey — DeepSeek API Key
//   parent — 父窗口指针
// 【核心逻辑】
//   委托给批量构造函数，传入仅含一个元素的单词 ID 列表和索引 0，
//   此时 setupUI 中会自动判断 m_wordIds.size() <= 1 从而隐藏导航控件
WordDetailDialog::WordDetailDialog(int wordId, int userId, const QString &apiKey,
                                   QWidget *parent)
    : WordDetailDialog({wordId}, 0, userId, apiKey, parent)
{
}

// ================================================================================
// UI 设置
// ================================================================================

// 【功能】构建完整的 UI 布局
// 【核心逻辑】
//   采用垂直布局 (QVBoxLayout) 的主结构，从上到下依次为：
//   1. 导航栏（位置指示器 + 上一个/下一个按钮）— 仅批量模式显示
//   2. 快捷键提示条 — 提示可用键盘快捷键
//   3. 正面卡片区：单词标题（56px 蓝色大字）、音标按钮（🔊 图标 + 音标）、提示文字
//   4. 背面卡片区：释义标题、释义内容（圆角白色卡片）、元信息标签（等级 + 编号）
//   5. AI 例句区域（初始隐藏，点击 AI 例句按钮后动态显示）
//   6. 底部操作按钮栏：
//      认识(K)、不认识(U)、收藏、翻转(Space)、AI例句、关闭(Esc)
//   7. QShortcut 全局快捷键注册（不依赖焦点，即使按钮获取焦点也不拦截）：
//      ← → Space K U Esc 六个快捷键
//   翻转效果通过控件可见性切换实现：
//   - 正面：wordTitleLabel / phoneticLabel / hintLabel 可见，
//           meaningTitleLabel / meaningLabel / meaningMetaLabel 隐藏
//   - 背面：与正面相反
void WordDetailDialog::setupUI()
{
    // 设置对话框标题和固定大小
    setWindowTitle("单词详情");
    setFixedSize(700, 420);  // 基础尺寸，展开例句后变为 700x520

    // 主布局（最外层，无边距）
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);

    // 详情卡片容器（带圆角和背景色）
    QWidget *detailCard = new QWidget(this);
    detailCard->setObjectName("detailCard");

    // 卡片内部布局
    QVBoxLayout *cardLayout = new QVBoxLayout(detailCard);
    cardLayout->setContentsMargins(42, 16, 42, 28);
    cardLayout->setSpacing(10);

    // ---- 导航栏（顶部） ----
    // 仅当单词数量 > 1 时显示导航控件
    bool hasNav = m_wordIds.size() > 1;

    QHBoxLayout *navLayout = new QHBoxLayout();
    navLayout->setSpacing(8);

    // 位置指示器："第 X / Y 个"
    m_positionLabel = new QLabel(detailCard);
    m_positionLabel->setObjectName("positionLabel");
    m_positionLabel->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);

    // 上一个按钮 "← 上一个"
    m_prevBtn = new QPushButton("← 上一个", detailCard);
    m_prevBtn->setObjectName("navBtn");
    m_prevBtn->setCursor(Qt::PointingHandCursor);
    connect(m_prevBtn, &QPushButton::clicked, this, &WordDetailDialog::onPrevClicked);

    // 下一个按钮 "下一个 →"
    m_nextBtn = new QPushButton("下一个 →", detailCard);
    m_nextBtn->setObjectName("navBtn");
    m_nextBtn->setCursor(Qt::PointingHandCursor);
    connect(m_nextBtn, &QPushButton::clicked, this, &WordDetailDialog::onNextClicked);

    navLayout->addWidget(m_positionLabel);
    navLayout->addStretch();
    navLayout->addWidget(m_prevBtn);
    navLayout->addWidget(m_nextBtn);

    // 单单词模式下隐藏所有导航控件
    if (!hasNav) {
        m_prevBtn->setVisible(false);
        m_nextBtn->setVisible(false);
        m_positionLabel->setVisible(false);
    }

    // ---- 快捷键提示 ----
    m_shortcutHint = new QLabel("← → 切换  |  Space 翻转  |  K 认识  |  U 不认识  |  Esc 关闭", detailCard);
    m_shortcutHint->setObjectName("shortcutHint");
    m_shortcutHint->setAlignment(Qt::AlignCenter);

    // 单单词模式下隐藏快捷键提示
    if (!hasNav) m_shortcutHint->setVisible(false);

    // ---- 正面：单词大标题（56px 蓝色加粗） ----
    m_wordTitleLabel = new QLabel(m_word.word, detailCard);
    m_wordTitleLabel->setObjectName("wordTitleLabel");
    m_wordTitleLabel->setAlignment(Qt::AlignCenter);

    // ---- 音标按钮（点击朗读） ----
    // 使用 🔊 emoji (U+1F50A) 作为音标前缀图标
    m_phoneticLabel = new QPushButton(
        QString("%1  %2")
            .arg(QString::fromUtf8("\xF0\x9F\x94\x8A"))  // 🔊 speaker emoji
            .arg(m_word.phonetic.isEmpty() ? "暂无音标" : m_word.phonetic),
        detailCard);
    m_phoneticLabel->setObjectName("phoneticLabel");
    m_phoneticLabel->setCursor(Qt::PointingHandCursor);
    m_phoneticLabel->setToolTip("点击朗读单词发音");

    // 音标按钮点击：通过 PowerShell 调用 Windows SpeechSynthesizer 朗读单词
    connect(m_phoneticLabel, &QPushButton::clicked, this, [this]() {
        // 构建 PowerShell 命令：使用 .NET SpeechSynthesizer 引擎
        // 如果单词包含日文字符（ひらがな/カタカナ范围），则自动切换日语语音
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
        // 使用 startDetached 异步启动，不阻塞 UI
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
    m_meaningTitleLabel->setVisible(false);  // 默认隐藏，翻转到背面时显示

    // ---- 反面：释义正文（默认隐藏） ----
    m_meaningLabel = new QLabel(m_word.meaning, detailCard);
    m_meaningLabel->setObjectName("meaningCardLabel");
    m_meaningLabel->setAlignment(Qt::AlignCenter);
    m_meaningLabel->setWordWrap(true);       // 长释义自动换行
    m_meaningLabel->setVisible(false);       // 默认隐藏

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
    // 例句标签：初始隐藏，AI 生成后动态显示
    m_exampleLabel = new QLabel(detailCard);
    m_exampleLabel->setObjectName("exampleLabel");
    m_exampleLabel->setWordWrap(true);
    m_exampleLabel->setVisible(false);

    // 创建 AI 服务实例，连接异步信号
    m_aiService = new AIService(this);

    // AI 例句生成成功回调：显示例句文字，恢复按钮，展开对话框
    connect(m_aiService, &AIService::exampleReady, this, [this](const QString &example) {
        m_exampleLabel->setText(example);
        m_exampleLabel->setVisible(true);
        m_exampleLabel->setStyleSheet("");         // 清除可能的错误样式
        m_exampleBtn->setText("重新生成例句");       // 按钮文字改为"重新生成"
        m_exampleBtn->setEnabled(true);             // 恢复按钮可用
        setFixedSize(700, 520);                     // 展开对话框高度以显示例句
    });

    // AI 例句生成失败回调：显示错误信息（红色），恢复按钮
    connect(m_aiService, &AIService::errorOccurred, this, [this](const QString &message) {
        m_exampleLabel->setText(QString("生成失败：%1").arg(message));
        m_exampleLabel->setStyleSheet("color: #dc2626;");  // 红色错误提示
        m_exampleLabel->setVisible(true);
        m_exampleBtn->setText("重新生成例句");
        m_exampleBtn->setEnabled(true);
        setFixedSize(700, 520);
    });

    // AI 例句按钮
    m_exampleBtn = new QPushButton("AI 生成例句", detailCard);
    m_exampleBtn->setObjectName("exampleBtn");
    connect(m_exampleBtn, &QPushButton::clicked, this, &WordDetailDialog::onAiExampleClicked);

    // ---- 认识 / 不认识按钮 ----
    // 认识按钮（绿色）：标记已掌握，从未知列表移除
    m_knownBtn = new QPushButton("认识 (K)", detailCard);
    m_knownBtn->setObjectName("knownBtn");
    m_knownBtn->setToolTip("标记为认识 (K)");
    connect(m_knownBtn, &QPushButton::clicked, this, &WordDetailDialog::onKnownClicked);

    // 不认识按钮（金色）：标记未掌握，加入未知列表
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

    // ---- 底部按钮布局（水平居中排列） ----
    QHBoxLayout *buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(8);
    buttonLayout->addStretch();          // 左侧弹性空间
    buttonLayout->addWidget(m_knownBtn);
    buttonLayout->addWidget(m_unknownBtn);
    buttonLayout->addWidget(m_favoriteBtn);
    buttonLayout->addWidget(m_flipBtn);
    buttonLayout->addWidget(m_exampleBtn);
    buttonLayout->addWidget(closeBtn);
    buttonLayout->addStretch();          // 右侧弹性空间

    // ---- 组装布局（从上到下） ----
    cardLayout->addLayout(navLayout);         // 导航栏
    cardLayout->addWidget(m_shortcutHint);    // 快捷键提示
    cardLayout->addStretch();                 // 弹性空间
    cardLayout->addWidget(m_wordTitleLabel);  // 正面：单词标题
    cardLayout->addWidget(m_phoneticLabel);   // 正面：音标
    cardLayout->addWidget(m_hintLabel);       // 正面：提示文字
    cardLayout->addWidget(m_meaningTitleLabel); // 背面：释义标题
    cardLayout->addWidget(m_meaningLabel);    // 背面：释义内容
    cardLayout->addWidget(m_meaningMetaLabel); // 背面：元信息标签
    cardLayout->addStretch();                 // 弹性空间
    cardLayout->addWidget(m_exampleLabel);    // AI 例句（初始隐藏）
    cardLayout->addLayout(buttonLayout);      // 底部按钮栏

    mainLayout->addWidget(detailCard);

    // ---- 键盘快捷键（QShortcut 不依赖焦点，不会被按钮拦截） ----
    // 使用 QShortcut 而非 keyPressEvent，因为 QShortcut 可以在任何焦点下响应
    QShortcut *scLeft  = new QShortcut(QKeySequence(Qt::Key_Left),  this);   // ← 上一个
    QShortcut *scRight = new QShortcut(QKeySequence(Qt::Key_Right), this);   // → 下一个
    QShortcut *scSpace = new QShortcut(QKeySequence(Qt::Key_Space), this);   // Space 翻转
    QShortcut *scK     = new QShortcut(QKeySequence(Qt::Key_K),     this);   // K 标记认识
    QShortcut *scU     = new QShortcut(QKeySequence(Qt::Key_U),     this);   // U 标记不认识
    QShortcut *scEsc   = new QShortcut(QKeySequence(Qt::Key_Escape),this);   // Esc 关闭

    connect(scLeft,  &QShortcut::activated, this, &WordDetailDialog::onPrevClicked);
    connect(scRight, &QShortcut::activated, this, &WordDetailDialog::onNextClicked);
    connect(scSpace, &QShortcut::activated, this, &WordDetailDialog::onFlipClicked);
    connect(scEsc,   &QShortcut::activated, this, &QDialog::accept);

    // K/U 键需检查按钮是否可用（已标记后按钮禁用，快捷键也不应响应）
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

// 【功能】应用统一的 Qt 样式表 (QSS)
// 【核心逻辑】
//   使用原始字符串 R"(...)" 定义样式表，避免转义问题。
//   按组件分类设定：
//   - 对话框背景：浅蓝色渐变背景 + 蓝色边框 + 圆角
//   - 单词标题：56px 蓝色加粗大字
//   - 音标按钮：蓝色文字 + hover 下划线效果
//   - 释义卡片：白色圆角卡片样式 + 22px 加粗文字
//   - 导航按钮：靛蓝色背景 + hover 加深
//   - 操作按钮：颜色区分（绿色=认识、金色=不认识、紫色=AI、红色=关闭）
//   - 禁用按钮：柔和颜色 + 特殊文字色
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

// 【功能】加载指定单词 ID 的所有信息到界面
// 【参数】wordId — 要加载的单词 ID
// 【核心逻辑】
//   1. 通过 WordManager 从数据库重新查询单词完整数据
//   2. 刷新正面控件：单词标题、音标按钮文字
//   3. 刷新背面控件：释义内容、元信息（等级+编号）
//   4. 通过 UserManager 刷新收藏状态和已知/未知状态
//   5. 根据状态动态更新按钮文字和启用/禁用：
//      - 已认识 → 认识按钮禁用显示"已标记「认识」"
//      - 已不认识 → 不认识按钮禁用显示"已标记「不认识」"
//      - 未标记 → 两个按钮都启用
//   6. 重置例句区域：隐藏例句、恢复按钮文字和可用状态
//   7. 调用 resetToFront() 重置为正面
//   8. 调用 updateNavState() 刷新导航按钮状态
void WordDetailDialog::loadWord(int wordId)
{
    // 1. 从数据库加载单词数据
    WordManager wm;
    if (!wm.getWordById(wordId, m_word)) return;

    UserManager um;

    // 2. 刷新文本内容
    m_wordTitleLabel->setText(m_word.word);
    m_phoneticLabel->setText(
        QString("%1  %2")
            .arg(QString::fromUtf8("\xF0\x9F\x94\x8A"))  // 🔊 emoji
            .arg(m_word.phonetic.isEmpty() ? "暂无音标" : m_word.phonetic));
    m_meaningLabel->setText(m_word.meaning);
    m_meaningMetaLabel->setText(
        QString("等级：%1    编号：%2")
            .arg(m_word.tag.isEmpty() ? "暂无" : m_word.tag)
            .arg(m_word.id));

    // 3. 刷新收藏状态
    m_isFavorite = um.isFavorite(m_userId, wordId);
    m_favoriteBtn->setText(m_isFavorite ? "已收藏" : "收藏");

    // 4. 刷新学习状态（认识/不认识/未标记）
    m_isKnown = um.isWordKnown(m_userId, wordId);
    if (m_isKnown) {
        // 已标记认识：认识按钮禁用
        m_knownBtn->setText("已标记「认识」");
        m_knownBtn->setEnabled(false);
        m_unknownBtn->setText("不认识 (U)");
        m_unknownBtn->setEnabled(true);
    } else if (um.isWordUnknown(m_userId, wordId)) {
        // 已标记不认识：不认识按钮禁用
        m_unknownBtn->setText("已标记「不认识」");
        m_unknownBtn->setEnabled(false);
        m_knownBtn->setText("认识 (K)");
        m_knownBtn->setEnabled(true);
    } else {
        // 未标记：两个按钮都启用
        m_knownBtn->setText("认识 (K)");
        m_knownBtn->setEnabled(true);
        m_unknownBtn->setText("不认识 (U)");
        m_unknownBtn->setEnabled(true);
    }

    // 5. 隐藏例句（切换到新单词时重置 AI 例句区域）
    m_exampleLabel->setVisible(false);
    m_exampleLabel->setStyleSheet("");
    m_exampleBtn->setText("AI 生成例句");
    m_exampleBtn->setEnabled(true);

    // 6. 重置为正面朝上
    resetToFront();

    // 7. 更新导航按钮状态
    updateNavState();
}

// 【功能】导航到指定位置的单词并刷新界面
// 【参数】index — 目标单词在 m_wordIds 列表中的位置
// 【核心逻辑】更新 m_currentIndex 为新的索引，然后调用 loadWord() 加载数据
void WordDetailDialog::navigateTo(int index)
{
    if (index < 0 || index >= m_wordIds.size()) return;
    m_currentIndex = index;
    loadWord(m_wordIds[index]);
}

// 【功能】刷新导航按钮和位置指示器的状态
// 【核心逻辑】
//   - 位置指示器：显示"第 X / Y 个"
//   - 上一个按钮：当前索引 > 0 时启用，否则禁用
//   - 下一个按钮：当前索引 < 总数-1 时启用，否则禁用
void WordDetailDialog::updateNavState()
{
    if (m_wordIds.size() <= 1) return;  // 单单词模式无需更新

    int pos = m_currentIndex + 1;       // 当前位置（从 1 开始显示）
    int total = m_wordIds.size();       // 总数量
    m_positionLabel->setText(QString("第 %1 / %2 个").arg(pos).arg(total));

    // 边界位置禁用对应按钮
    m_prevBtn->setEnabled(m_currentIndex > 0);                         // 第一个单词时禁用上一个
    m_nextBtn->setEnabled(m_currentIndex < m_wordIds.size() - 1);      // 最后一个单词时禁用下一个
}

// 【功能】重置翻转为正面状态
// 【核心逻辑】
//   通过 setVisible() 切换控件可见性来模拟翻转：
//   - 正面控件：wordTitleLabel、phoneticLabel、hintLabel → 全部可见
//   - 背面控件：meaningTitleLabel、meaningLabel、meaningMetaLabel → 全部隐藏
//   - 翻转按钮文字恢复为"显示释义 (Space)"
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

// 【功能】翻转卡片 — 切换正面/背面显示
// 【核心逻辑】
//   通过判断当前释义标签是否可见来确定方向：
//   - 若释义不可见 → 切换到背面：隐藏正面控件，显示背面控件
//   - 若释义可见   → 切换到正面：隐藏背面控件，显示正面控件
//   同步更新翻转按钮文字（"显示释义" ↔ "显示单词"）
//   注意：这里使用的是简单的可见性切换，不是 QPropertyAnimation 动画翻转，
//   因为内容完全不同的控件无法用同一个控件的动画来表现
void WordDetailDialog::onFlipClicked()
{
    bool showMeaning = !m_meaningLabel->isVisible();  // 判断当前状态，确定要切换到的目标

    // 切换正面控件可见性
    m_wordTitleLabel->setVisible(!showMeaning);
    m_phoneticLabel->setVisible(!showMeaning);
    m_hintLabel->setVisible(!showMeaning);

    // 切换背面控件可见性
    m_meaningTitleLabel->setVisible(showMeaning);
    m_meaningLabel->setVisible(showMeaning);
    m_meaningMetaLabel->setVisible(showMeaning);

    // 更新翻转按钮文字
    m_flipBtn->setText(showMeaning ? "显示单词 (Space)" : "显示释义 (Space)");
}

// 【功能】请求 AI 生成例句
// 【核心逻辑】
//   1. 显示"AI 正在生成例句，请稍等..."等待提示
//   2. 禁用按钮并改为"生成中..."，防止重复点击
//   3. 展开对话框高度从 420 到 520，为例句区域腾出空间
//   4. 调用 m_aiService->generateExample() 异步请求 DeepSeek API
//   5. 结果通过 AIService 信号异步回调（已在 setupUI 中连接）
void WordDetailDialog::onAiExampleClicked()
{
    // 显示等待提示
    m_exampleLabel->setText("AI 正在生成例句，请稍等...");
    m_exampleLabel->setStyleSheet("");            // 清除可能的红色错误样式
    m_exampleLabel->setVisible(true);             // 显示例句区域
    m_exampleBtn->setText("生成中...");           // 按钮文字改为"生成中"
    m_exampleBtn->setEnabled(false);              // 禁用按钮防止重复请求
    setFixedSize(700, 520);                       // 展开对话框高度

    // 异步调用 AI 服务，传入单词、释义和 API Key
    m_aiService->generateExample(m_word.word, m_word.meaning, m_apiKey);
}

// 【功能】标记单词为"认识"
// 【核心逻辑】
//   1. 调用 UserManager::addStudyLog() 记录一条正确学习日志
//   2. 调用 UserManager::removeUnknownRecord() 从未知列表中移除该单词（如果存在）
//   3. 更新 UI：认识按钮禁用显示"已标记「认识」"，启用不认识按钮
void WordDetailDialog::onKnownClicked()
{
    UserManager um;
    um.addStudyLog(m_userId, m_word.id, true);       // 记录正确学习日志
    um.removeUnknownRecord(m_userId, m_word.id);      // 从未知列表中移除

    // 更新 UI 状态
    m_knownBtn->setText("已标记「认识」");
    m_knownBtn->setEnabled(false);                    // 禁用认识按钮（防重复）
    m_unknownBtn->setText("不认识 (U)");
    m_unknownBtn->setEnabled(true);                   // 允许改为"不认识"
    m_isKnown = true;
}

// 【功能】标记单词为"不认识"
// 【核心逻辑】
//   1. 调用 UserManager::addStudyLog() 记录一条错误学习日志
//   2. 调用 UserManager::addUnknownRecord() 将单词加入未知列表
//   3. 更新 UI：不认识按钮禁用显示"已标记「不认识」"，启用认识按钮
void WordDetailDialog::onUnknownClicked()
{
    UserManager um;
    um.addStudyLog(m_userId, m_word.id, false);      // 记录错误学习日志
    um.addUnknownRecord(m_userId, m_word.id);          // 加入未知单词列表

    // 更新 UI 状态
    m_unknownBtn->setText("已标记「不认识」");
    m_unknownBtn->setEnabled(false);                   // 禁用不认识按钮（防重复）
    m_knownBtn->setText("认识 (K)");
    m_knownBtn->setEnabled(true);                      // 允许改为"认识"
    m_isKnown = false;
}

// 【功能】切换收藏状态
// 【核心逻辑】
//   - 已收藏 → 调用 removeFavorite() 取消收藏，按钮文字改为"收藏"
//   - 未收藏 → 调用 addFavorite() 添加收藏，按钮文字改为"已收藏"
void WordDetailDialog::onFavoriteClicked()
{
    UserManager um;
    bool success;

    if (m_isFavorite) {
        // 取消收藏
        success = um.removeFavorite(m_userId, m_word.id);
        if (success) {
            m_isFavorite = false;
            m_favoriteBtn->setText("收藏");
        }
    } else {
        // 添加收藏
        success = um.addFavorite(m_userId, m_word.id);
        if (success) {
            m_isFavorite = true;
            m_favoriteBtn->setText("已收藏");
        }
    }
}

// 【功能】导航到上一个单词
// 【核心逻辑】若当前索引大于 0（不是第一个），调用 navigateTo() 切换到前一个单词
void WordDetailDialog::onPrevClicked()
{
    if (m_currentIndex > 0) {
        navigateTo(m_currentIndex - 1);
    }
}

// 【功能】导航到下一个单词
// 【核心逻辑】若当前索引小于列表长度-1（不是最后一个），调用 navigateTo() 切换到后一个单词
void WordDetailDialog::onNextClicked()
{
    if (m_currentIndex < m_wordIds.size() - 1) {
        navigateTo(m_currentIndex + 1);
    }
}
