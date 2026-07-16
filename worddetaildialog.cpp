#include "worddetaildialog.h"
#include "aiservice.h"
#include "wordmanager.h"
#include "usermanager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QProcess>

// ================================================================================
// 构造函数
// ================================================================================

// 构造函数
// 参数：
//   wordId — 要显示的单词 ID（从数据库查询单词信息）
//   userId — 当前登录用户 ID（用于学习记录和收藏）
//   apiKey — 用户设置的 DeepSeek API Key（用于 AI 例句生成）
//   parent — 父窗口指针
WordDetailDialog::WordDetailDialog(int wordId, int userId, const QString &apiKey,
                                   QWidget *parent)
    : QDialog(parent), m_userId(userId), m_apiKey(apiKey), m_isFavorite(false)
{
    // 从数据库查询单词信息
    WordManager wm;
    if (!wm.getWordById(wordId, m_word)) {
        // 单词不存在，直接关闭对话框
        reject();
        return;
    }

    // 查询当前单词是否已被用户收藏
    UserManager um;
    m_isFavorite = um.isFavorite(userId, wordId);

    // 查询用户对该单词的学习状态（是否已标记认识/不认识）
    m_isKnown = um.isWordKnown(userId, wordId);

    // 设置 UI 和样式
    setupUI();
    applyStyle();

    // 根据已有学习状态初始化按钮
    if (m_isKnown) {
        m_knownBtn->setText("已标记「认识」");
        m_knownBtn->setEnabled(false);
    } else if (um.isWordUnknown(userId, wordId)) {
        m_unknownBtn->setText("已标记「不认识」");
        m_unknownBtn->setEnabled(false);
    }
}

// ================================================================================
// UI 设置
// ================================================================================

// 设置 UI 布局
// 行为：创建所有控件并排列布局，绑定信号槽
void WordDetailDialog::setupUI()
{
    // 设置弹窗标题和固定尺寸
    setWindowTitle("单词详情");
    setFixedSize(640, 420);

    // 创建主布局
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);

    // 创建主卡片容器
    QWidget *detailCard = new QWidget(this);
    detailCard->setObjectName("detailCard");  // 设置对象名用于样式表

    QVBoxLayout *cardLayout = new QVBoxLayout(detailCard);
    cardLayout->setContentsMargins(42, 34, 42, 28);  // 设置卡片内边距
    cardLayout->setSpacing(14);                      // 设置控件间距

    // ---- 正面：单词大标题 ----
    m_wordTitleLabel = new QLabel(m_word.word, detailCard);
    m_wordTitleLabel->setObjectName("wordTitleLabel");
    m_wordTitleLabel->setAlignment(Qt::AlignCenter);  // 居中显示

    // ---- 音标按钮（点击朗读） ----
    // 使用按钮显示音标，点击可朗读发音
    m_phoneticLabel = new QPushButton(
        QString("%1  %2")
            .arg(QString::fromUtf8("\xF0\x9F\x94\x8A"))  // 喇叭图标
            .arg(m_word.phonetic.isEmpty() ? "暂无音标" : m_word.phonetic),
        detailCard);
    m_phoneticLabel->setObjectName("phoneticLabel");
    m_phoneticLabel->setCursor(Qt::PointingHandCursor);  // 鼠标悬停显示手型
    m_phoneticLabel->setToolTip("点击朗读单词发音");       // 提示文字

    // 绑定朗读事件：使用 PowerShell 调用 Windows 语音合成 API
    connect(m_phoneticLabel, &QPushButton::clicked, this, [this]() {
        QString psCmd = QString(
            "Add-Type -AssemblyName System.Speech; "           // 加载语音合成程序集
            "$s = New-Object System.Speech.Synthesis.SpeechSynthesizer; "  // 创建语音合成对象
            "$word = '%1'; "                                    // 设置要朗读的单词
            "if ($word -match '[\\u3040-\\u309F\\u30A0-\\u30FF]') { "  // 判断是否为日语
            "  $ja = $s.GetInstalledVoices() | Where-Object { "
            "    $_.VoiceInfo.Culture.Name -like 'ja*' "       // 查找日语语音包
            "  } | Select-Object -First 1; "
            "  if ($ja) { $s.SelectVoice($ja.VoiceInfo.Name) } "  // 使用日语语音
            "}; "
            "$s.Speak($word)")                                 // 开始朗读
            .arg(m_word.word);

        // 启动 PowerShell 执行朗读命令（后台执行，不阻塞 UI）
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
    m_meaningTitleLabel->setVisible(false);  // 默认隐藏，翻转后显示

    // ---- 反面：释义正文（默认隐藏） ----
    m_meaningLabel = new QLabel(m_word.meaning, detailCard);
    m_meaningLabel->setObjectName("meaningCardLabel");
    m_meaningLabel->setAlignment(Qt::AlignCenter);
    m_meaningLabel->setWordWrap(true);       // 自动换行
    m_meaningLabel->setVisible(false);       // 默认隐藏，翻转后显示

    // ---- 反面：等级 + 编号信息（默认隐藏） ----
    m_meaningMetaLabel = new QLabel(
        QString("等级：%1    编号：%2")
            .arg(m_word.tag.isEmpty() ? "暂无" : m_word.tag)  // 显示等级标签
            .arg(m_word.id),                                  // 显示单词编号
        detailCard);
    m_meaningMetaLabel->setObjectName("meaningMetaLabel");
    m_meaningMetaLabel->setAlignment(Qt::AlignCenter);
    m_meaningMetaLabel->setVisible(false);  // 默认隐藏，翻转后显示

    // ---- 翻转按钮 ----
    m_flipBtn = new QPushButton("显示释义", detailCard);
    m_flipBtn->setObjectName("flipBtn");
    connect(m_flipBtn, &QPushButton::clicked, this, &WordDetailDialog::onFlipClicked);

    // ---- AI 例句区域 ----
    m_exampleLabel = new QLabel(detailCard);
    m_exampleLabel->setObjectName("exampleLabel");
    m_exampleLabel->setWordWrap(true);
    m_exampleLabel->setVisible(false);  // 默认隐藏，生成例句后显示

    // 创建 AI 服务实例
    m_aiService = new AIService(this);
    m_exampleBtn = new QPushButton("AI 生成例句", detailCard);
    m_exampleBtn->setObjectName("exampleBtn");

    // 绑定 AI 例句生成成功信号
    connect(m_aiService, &AIService::exampleReady, this, [this](const QString &example) {
        m_exampleLabel->setText(example);      // 显示生成的例句
        m_exampleLabel->setVisible(true);      // 显示例句标签
        m_exampleLabel->setStyleSheet("");     // 清除错误样式
        m_exampleBtn->setText("重新生成例句");   // 更新按钮文字（允许重新生成）
        m_exampleBtn->setEnabled(true);        // 启用按钮（允许重新生成）
        setFixedSize(640, 520);               // 增大弹窗尺寸以显示例句
    });

    // 绑定 AI 例句生成失败信号
    connect(m_aiService, &AIService::errorOccurred, this, [this](const QString &message) {
        m_exampleLabel->setText(QString("生成失败：%1").arg(message));  // 显示错误信息
        m_exampleLabel->setStyleSheet("color: #dc2626;");               // 设置红色错误样式
        m_exampleLabel->setVisible(true);                               // 显示错误信息
        m_exampleBtn->setText("重新生成例句");                           // 更新按钮文字
        m_exampleBtn->setEnabled(true);                                 // 启用按钮（允许重试）
        setFixedSize(640, 520);                                         // 增大弹窗尺寸
    });

    // 绑定例句按钮点击事件
    connect(m_exampleBtn, &QPushButton::clicked, this, &WordDetailDialog::onAiExampleClicked);

    // ---- 认识 / 不认识按钮 ----
    m_knownBtn = new QPushButton("认识", detailCard);
    m_knownBtn->setObjectName("knownBtn");
    connect(m_knownBtn, &QPushButton::clicked, this, &WordDetailDialog::onKnownClicked);

    m_unknownBtn = new QPushButton("不认识", detailCard);
    m_unknownBtn->setObjectName("unknownBtn");
    connect(m_unknownBtn, &QPushButton::clicked, this, &WordDetailDialog::onUnknownClicked);

    // ---- 收藏按钮 ----
    m_favoriteBtn = new QPushButton(m_isFavorite ? "已收藏" : "收藏", detailCard);
    m_favoriteBtn->setObjectName("favoriteBtn");
    connect(m_favoriteBtn, &QPushButton::clicked, this, &WordDetailDialog::onFavoriteClicked);

    // ---- 关闭按钮 ----
    QPushButton *closeBtn = new QPushButton("关闭", detailCard);
    closeBtn->setObjectName("closeBtn");
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::accept);  // 点击关闭弹窗

    // ---- 底部按钮布局 ----
    QHBoxLayout *buttonLayout = new QHBoxLayout();
    buttonLayout->setSpacing(12);  // 按钮间距
    buttonLayout->addStretch();    // 左侧空白

    // 添加按钮到布局
    buttonLayout->addWidget(m_knownBtn);      // 认识
    buttonLayout->addWidget(m_unknownBtn);    // 不认识
    buttonLayout->addWidget(m_favoriteBtn);   // 收藏
    buttonLayout->addWidget(m_flipBtn);       // 翻转
    buttonLayout->addWidget(m_exampleBtn);    // AI例句
    buttonLayout->addWidget(closeBtn);        // 关闭

    buttonLayout->addStretch();  // 右侧空白

    // ---- 组装布局 ----
    cardLayout->addStretch();                // 顶部空白
    cardLayout->addWidget(m_wordTitleLabel); // 单词标题
    cardLayout->addWidget(m_phoneticLabel);  // 音标
    cardLayout->addWidget(m_hintLabel);      // 提示文字
    cardLayout->addWidget(m_meaningTitleLabel);  // 释义标题（默认隐藏）
    cardLayout->addWidget(m_meaningLabel);       // 释义内容（默认隐藏）
    cardLayout->addWidget(m_meaningMetaLabel);   // 等级/编号（默认隐藏）
    cardLayout->addStretch();                // 中间空白
    cardLayout->addWidget(m_exampleLabel);   // 例句区域（默认隐藏）
    cardLayout->addLayout(buttonLayout);     // 底部按钮

    // 将卡片添加到主布局
    mainLayout->addWidget(detailCard);
}

// ================================================================================
// 样式设置
// ================================================================================

// 应用样式表
// 行为：设置弹窗整体样式和各控件样式
void WordDetailDialog::applyStyle()
{
    setStyleSheet(R"(
        /* 弹窗整体样式 */
        QDialog {
            background-color: #dff0ff;  /* 浅蓝色背景 */
            border: 2px solid #60a5fa;  /* 蓝色边框 */
            border-radius: 12px;         /* 圆角 */
        }

        /* 单词标题（正面大标题） */
        QLabel#wordTitleLabel {
            color: #2563eb;    /* 深蓝色文字 */
            font-size: 56px;   /* 大号字体 */
            font-weight: 700;  /* 粗体 */
        }

        /* 音标标签（按钮样式） */
        #phoneticLabel {
            color: #2563eb;       /* 深蓝色文字 */
            font-size: 15px;      /* 中等字体 */
            font-weight: 600;     /* 粗体 */
            background: transparent; /* 透明背景 */
            border: none;         /* 无边框 */
            padding: 4px 8px;     /* 内边距 */
        }
        #phoneticLabel:hover {
            color: #1d4ed8;      /* 悬停变深 */
            text-decoration: underline; /* 下划线 */
        }

        /* 提示信息标签 */
        QLabel#infoLabel {
            color: #7c9cf4;    /* 淡蓝色文字 */
            font-size: 14px;   /* 小号字体 */
            font-weight: 600;  /* 粗体 */
            line-height: 22px; /* 行高 */
        }

        /* 释义内容标签 */
        QLabel#meaningCardLabel {
            background-color: #f8fbff;  /* 极浅蓝色背景 */
            color: #1f2937;             /* 深灰色文字 */
            border: 1px solid #d7e8ff;  /* 浅蓝色边框 */
            border-radius: 18px;        /* 大圆角 */
            padding: 24px;              /* 内边距 */
            font-size: 22px;            /* 大号字体 */
            font-weight: 600;           /* 粗体 */
            line-height: 32px;          /* 行高 */
        }

        /* 释义标题标签 */
        QLabel#meaningTitleLabel {
            color: #2563eb;    /* 深蓝色文字 */
            font-size: 18px;   /* 中号字体 */
            font-weight: 700;  /* 粗体 */
        }

        /* 释义元信息标签（等级、编号） */
        QLabel#meaningMetaLabel {
            color: #64748b;           /* 灰色文字 */
            font-size: 13px;          /* 小号字体 */
            font-weight: 600;         /* 粗体 */
            background-color: #eef4ff; /* 浅蓝色背景 */
            border: 1px solid #dbeafe; /* 浅蓝色边框 */
            border-radius: 10px;      /* 圆角 */
            padding: 8px 12px;        /* 内边距 */
        }

        /* 例句标签 */
        QLabel#exampleLabel {
            background-color: #ffffff;  /* 白色背景 */
            color: #374151;             /* 深灰色文字 */
            border: 1px solid #bfdbfe;  /* 浅蓝色边框 */
            border-radius: 10px;        /* 圆角 */
            padding: 12px;              /* 内边距 */
            font-size: 13px;            /* 小号字体 */
            line-height: 22px;          /* 行高 */
        }

        /* 主卡片容器 */
        QWidget#detailCard {
            background-color: #eaf6ff;  /* 浅蓝色背景 */
            border: 1px solid #93c5fd;  /* 蓝色边框 */
            border-radius: 14px;        /* 圆角 */
        }

        /* 通用按钮样式 */
        QPushButton {
            background-color: #2563eb;  /* 深蓝色背景 */
            color: #ffffff;             /* 白色文字 */
            border: none;               /* 无边框 */
            border-radius: 8px;         /* 圆角 */
            padding: 8px 18px;          /* 内边距 */
            font-size: 13px;            /* 小号字体 */
            font-weight: 600;           /* 粗体 */
        }
        QPushButton:hover {
            background-color: #1d4ed8;  /* 悬停变深 */
        }

        /* 翻转按钮 */
        QPushButton#flipBtn {
            background-color: #3b82f6;  /* 亮蓝色背景 */
            color: #ffffff;
            border: none;
            font-size: 14px;            /* 中等字体 */
        }
        QPushButton#flipBtn:hover {
            background-color: #2563eb;  /* 悬停变深 */
        }

        /* AI例句按钮 */
        QPushButton#exampleBtn {
            background-color: #8b5cf6;  /* 紫色背景 */
        }
        QPushButton#exampleBtn:hover {
            background-color: #7c3aed;  /* 悬停变深 */
        }

        /* 认识按钮 */
        QPushButton#knownBtn {
            background-color: #22c55e;  /* 绿色背景 */
            color: #ffffff;
        }
        QPushButton#knownBtn:hover {
            background-color: #16a34a;  /* 悬停变深 */
        }
        QPushButton#knownBtn:disabled {
            background-color: #a7f3d0;  /* 禁用时浅绿色 */
            color: #166534;             /* 禁用时深绿色文字 */
        }

        /* 不认识按钮 */
        QPushButton#unknownBtn {
            background-color: #f59e0b;  /* 橙色背景 */
            color: #ffffff;
        }
        QPushButton#unknownBtn:hover {
            background-color: #d97706;  /* 悬停变深 */
        }
        QPushButton#unknownBtn:disabled {
            background-color: #fde68a;  /* 禁用时浅橙色 */
            color: #92400e;             /* 禁用时深橙色文字 */
        }

        /* 收藏按钮 */
        QPushButton#favoriteBtn {
            background-color: #fbbf24;  /* 黄色背景 */
            color: #78350f;             /* 棕色文字 */
        }
        QPushButton#favoriteBtn:hover {
            background-color: #f59e0b;  /* 悬停变深 */
        }

        /* 关闭按钮 */
        QPushButton#closeBtn {
            background-color: #fff1f2;  /* 浅红色背景 */
            color: #dc2626;             /* 红色文字 */
            border: 1px solid #fecdd3;  /* 红色边框 */
        }
        QPushButton#closeBtn:hover {
            background-color: #ffe4e6;  /* 悬停变深 */
        }
    )");
}

// ================================================================================
// 事件处理
// ================================================================================

// 翻转卡片事件
// 行为：切换卡片正反面，显示/隐藏释义区域
void WordDetailDialog::onFlipClicked()
{
    // 获取当前释义显示状态（取反）
    bool showMeaning = !m_meaningLabel->isVisible();

    // 切换正反面控件可见性
    m_wordTitleLabel->setVisible(!showMeaning);    // 单词标题：正面显示，反面隐藏
    m_phoneticLabel->setVisible(!showMeaning);     // 音标：正面显示，反面隐藏
    m_hintLabel->setVisible(!showMeaning);         // 提示文字：正面显示，反面隐藏
    m_meaningTitleLabel->setVisible(showMeaning);  // 释义标题：反面显示，正面隐藏
    m_meaningLabel->setVisible(showMeaning);       // 释义内容：反面显示，正面隐藏
    m_meaningMetaLabel->setVisible(showMeaning);   // 等级/编号：反面显示，正面隐藏

    // 更新翻转按钮文字
    m_flipBtn->setText(showMeaning ? "显示单词" : "显示释义");
}

// AI 生成例句事件
// 行为：调用 AIService 生成例句，显示加载状态
void WordDetailDialog::onAiExampleClicked()
{
    // 显示加载状态
    m_exampleLabel->setText("AI 正在生成例句，请稍等...");
    m_exampleLabel->setStyleSheet("");           // 清除之前的样式
    m_exampleLabel->setVisible(true);            // 显示例句区域
    m_exampleBtn->setText("生成中...");           // 更新按钮文字
    m_exampleBtn->setEnabled(false);             // 禁用按钮防止重复点击
    setFixedSize(640, 520);                     // 增大弹窗尺寸

    // 调用 AI 服务生成例句
    m_aiService->generateExample(m_word.word, m_word.meaning, m_apiKey);
}

// 标记"认识"事件
// 行为：调用 UserManager 添加学习记录，标记为已掌握，清理不认识记录
void WordDetailDialog::onKnownClicked()
{
    UserManager um;
    um.addStudyLog(m_userId, m_word.id, true);  // 添加学习记录（known=true）
    um.removeUnknownRecord(m_userId, m_word.id); // 清理不认识记录

    // 更新按钮状态
    m_knownBtn->setText("已标记「认识」");  // 更新按钮文字
    m_knownBtn->setEnabled(false);          // 禁用按钮（防止重复标记）
    m_unknownBtn->setText("不认识");         // 重置不认识按钮文字
    m_unknownBtn->setEnabled(true);          // 启用不认识按钮（允许切换）
    m_isKnown = true;
}

// 标记"不认识"事件
// 行为：调用 UserManager 添加学习记录，标记为未掌握，同时添加不认识记录
void WordDetailDialog::onUnknownClicked()
{
    UserManager um;
    um.addStudyLog(m_userId, m_word.id, false);  // 添加学习记录（known=false）
    um.addUnknownRecord(m_userId, m_word.id);    // 添加不认识记录

    // 更新按钮状态
    m_unknownBtn->setText("已标记「不认识」");  // 更新按钮文字
    m_unknownBtn->setEnabled(false);            // 禁用按钮（防止重复标记）
    m_knownBtn->setText("认识");                // 重置认识按钮文字
    m_knownBtn->setEnabled(true);               // 启用认识按钮（允许切换）
    m_isKnown = false;
}

// 收藏/取消收藏事件
// 行为：切换单词收藏状态，更新按钮文字
void WordDetailDialog::onFavoriteClicked()
{
    UserManager um;
    bool success;

    if (m_isFavorite) {
        // 当前已收藏：取消收藏
        success = um.removeFavorite(m_userId, m_word.id);
        if (success) {
            m_isFavorite = false;
            m_favoriteBtn->setText("收藏");  // 更新按钮文字为"收藏"
        }
    } else {
        // 当前未收藏：添加收藏
        success = um.addFavorite(m_userId, m_word.id);
        if (success) {
            m_isFavorite = true;
            m_favoriteBtn->setText("已收藏");  // 更新按钮文字为"已收藏"
        }
    }
}