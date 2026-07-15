#include "flashcard.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QMouseEvent>
#include <QGraphicsDropShadowEffect>

// ================================================================================
// 构造函数
// ================================================================================

// 构造函数
// 参数：
//   word   — 单词信息（包含 ID、英文、音标、释义、等级标签）
//   parent — 父窗口指针
// 行为：
//   1. 根据等级标签确定卡片颜色
//   2. 设置 UI 布局
//   3. 应用卡片样式
FlashCard::FlashCard(const Word &word, QWidget *parent)
    : QFrame(parent)
    , m_wordId(word.id)
    , m_isFront(true)
    , m_frontWidget(nullptr)
    , m_backWidget(nullptr)
    , m_wordLabel(nullptr)
    , m_tagLabel(nullptr)
    , m_phoneticLabel(nullptr)
    , m_meaningLabel(nullptr)
{
    determineColors(word.tag);  // 根据等级标签确定颜色
    setupUI(word);              // 设置 UI 布局
    applyCardStyle();           // 应用样式
}

// ================================================================================
// UI 设置
// ================================================================================

// 设置 UI 布局
// 参数：word — 单词信息
// 行为：
//   1. 设置卡片固定尺寸
//   2. 创建正面和背面容器控件
//   3. 正面：显示等级标签、英文单词、提示文字
//   4. 背面：显示等级标签、音标、中文释义、提示文字
void FlashCard::setupUI(const Word &word)
{
    // 设置卡片固定尺寸
    setFixedSize(170, 210);

    // 设置鼠标指针为手型，提示可点击
    setCursor(Qt::PointingHandCursor);

    // 主布局（正反面叠加）
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);  // 无边距
    mainLayout->setSpacing(0);                     // 无间距

    // ========== 正面 ==========
    m_frontWidget = new QWidget(this);
    m_frontWidget->setObjectName("cardFront");

    QVBoxLayout *frontLayout = new QVBoxLayout(m_frontWidget);
    frontLayout->setContentsMargins(16, 14, 16, 14);  // 内边距
    frontLayout->setSpacing(0);                        // 无间距

    // 等级标签（右上角）
    QHBoxLayout *tagRow = new QHBoxLayout;
    tagRow->addStretch();  // 左侧空白
    m_tagLabel = new QLabel(word.tag.isEmpty() ? "" : word.tag);
    m_tagLabel->setObjectName("cardTag");
    tagRow->addWidget(m_tagLabel);
    frontLayout->addLayout(tagRow);

    // 顶部空白
    frontLayout->addStretch();

    // 英文单词（大号居中）
    m_wordLabel = new QLabel(word.word);
    m_wordLabel->setObjectName("cardWord");
    m_wordLabel->setAlignment(Qt::AlignCenter);  // 居中显示
    m_wordLabel->setWordWrap(true);               // 自动换行（长单词）
    frontLayout->addWidget(m_wordLabel);

    // 底部空白
    frontLayout->addStretch();

    // 提示文字
    QLabel *hintLabel = new QLabel("点击翻转");
    hintLabel->setObjectName("cardHint");
    hintLabel->setAlignment(Qt::AlignCenter);
    frontLayout->addWidget(hintLabel);

    // 将正面添加到主布局
    mainLayout->addWidget(m_frontWidget);

    // ========== 背面 ==========
    m_backWidget = new QWidget(this);
    m_backWidget->setObjectName("cardBack");
    m_backWidget->setVisible(false);  // 默认隐藏，点击后显示

    QVBoxLayout *backLayout = new QVBoxLayout(m_backWidget);
    backLayout->setContentsMargins(16, 14, 16, 14);  // 内边距
    backLayout->setSpacing(0);                        // 无间距

    // 等级标签（右上角）
    QHBoxLayout *backTagRow = new QHBoxLayout;
    backTagRow->addStretch();  // 左侧空白
    QLabel *backTagLabel = new QLabel(word.tag.isEmpty() ? "" : word.tag);
    backTagLabel->setObjectName("cardTag");
    backTagRow->addWidget(backTagLabel);
    backLayout->addLayout(backTagRow);

    // 顶部空白
    backLayout->addStretch();

    // 音标
    m_phoneticLabel = new QLabel(word.phonetic.isEmpty() ? "" : word.phonetic);
    m_phoneticLabel->setObjectName("cardPhonetic");
    m_phoneticLabel->setAlignment(Qt::AlignCenter);  // 居中显示
    backLayout->addWidget(m_phoneticLabel);

    // 中文释义
    m_meaningLabel = new QLabel(word.meaning);
    m_meaningLabel->setObjectName("cardMeaning");
    m_meaningLabel->setAlignment(Qt::AlignCenter);  // 居中显示
    m_meaningLabel->setWordWrap(true);               // 自动换行
    backLayout->addWidget(m_meaningLabel);

    // 底部空白
    backLayout->addStretch();

    // 提示文字
    QLabel *backHint = new QLabel("点击翻转");
    backHint->setObjectName("cardHint");
    backHint->setAlignment(Qt::AlignCenter);
    backLayout->addWidget(backHint);

    // 可见的「查看详情」按钮（让详情不再依赖隐藏的双击手势）
    QPushButton *detailBtn = new QPushButton("查看详情");
    detailBtn->setObjectName("cardDetailBtn");
    detailBtn->setCursor(Qt::PointingHandCursor);
    connect(detailBtn, &QPushButton::clicked, this, [this]() {
        emit doubleClicked(m_wordId);
    });
    backLayout->addWidget(detailBtn);

    // 将背面添加到主布局
    mainLayout->addWidget(m_backWidget);
}

// 根据单词等级标签决定卡片颜色
// 参数：tag — 等级标签（如 A1、B1、CET4、CET6）
// 行为：根据等级标签设置正面底色、背面底色和强调色
// 设计：使用柔和低饱和度颜色，与主界面背景协调
void FlashCard::determineColors(const QString &tag)
{
    QString t = tag.toLower();  // 转为小写，便于匹配

    if (t.contains("a1") || t.contains("a2")) {
        // A1/A2 级别：薄荷绿 — 轻松入门
        m_frontColor  = "#a7d1c4";
        m_backColor   = "#f2f9f6";
        m_accentColor = "#4a9e7e";
    } else if (t.contains("b1") || t.contains("b2")) {
        // B1/B2 级别：杏色 — 进阶提升
        m_frontColor  = "#e8c9a0";
        m_backColor   = "#fcf6ef";
        m_accentColor = "#b8861e";
    } else if (t.contains("cet4") || t.contains("cet-4")) {
        // CET4 级别：雾蓝 — 四级备考
        m_frontColor  = "#a8c4e8";
        m_backColor   = "#f2f6fc";
        m_accentColor = "#3b6fb6";
    } else if (t.contains("cet6") || t.contains("cet-6")) {
        // CET6 级别：淡薰衣草紫 — 六级进击
        m_frontColor  = "#c4b5e8";
        m_backColor   = "#f8f4fc";
        m_accentColor = "#6b4dba";
    } else {
        // 默认：灰蓝 — 通用
        m_frontColor  = "#ccd1e2";
        m_backColor   = "#f4f5fa";
        m_accentColor = "#6b7abf";
    }
}

// 应用卡片样式
// 行为：设置卡片背景色、边框、阴影等样式
void FlashCard::applyCardStyle()
{
    QString style = QString(R"(
        /* 卡片整体样式 */
        FlashCard {
            background-color: %1;       /* 正面底色 */
            border: 1.5px solid #e2e8f0;  /* 灰色边框 */
            border-radius: 14px;        /* 圆角 */
        }

        /* 正面容器 */
        #cardFront {
            background-color: transparent;  /* 透明背景（继承卡片底色） */
        }

        /* 背面容器 */
        #cardBack {
            background-color: %2;       /* 背面底色 */
            border-radius: 14px;        /* 圆角 */
        }

        /* 等级标签 */
        #cardTag {
            font-size: 11px;
            font-weight: 600;
            color: %3;                   /* 强调色文字 */
            background-color: rgba(255,255,255,0.6);  /* 半透明白色背景 */
            border: 1px solid %3;        /* 强调色边框 */
            border-radius: 6px;          /* 圆角 */
            padding: 2px 8px;           /* 内边距 */
        }

        /* 英文单词 */
        #cardWord {
            font-size: 20px;
            font-weight: 700;
            color: #2d3748;             /* 深灰色文字 */
            padding: 4px 0;             /* 上下内边距 */
        }

        /* 音标 */
        #cardPhonetic {
            font-size: 13px;
            color: #64748b;             /* 灰色文字 */
            margin-bottom: 10px;        /* 底部间距 */
        }

        /* 中文释义 */
        #cardMeaning {
            font-size: 16px;
            font-weight: 600;
            color: #374151;             /* 深灰色文字 */
            line-height: 1.5;           /* 行高 */
        }

        /* 提示文字 */
        #cardHint {
            font-size: 11px;
            color: #94a3b8;             /* 浅灰色文字 */
            margin-top: 6px;            /* 顶部间距 */
        }

        /* 查看详情按钮 */
        #cardDetailBtn {
            font-size: 12px;
            color: #ffffff;
            background-color: %3;       /* 强调色背景 */
            border: none;
            border-radius: 8px;
            padding: 4px 14px;
            margin-top: 4px;
        }
    )").arg(m_frontColor, m_backColor, m_accentColor);

    // 应用样式表
    setStyleSheet(style);

    // 为卡片添加外阴影，增加立体感
    if (graphicsEffect() == nullptr) {
        QGraphicsDropShadowEffect *shadow = new QGraphicsDropShadowEffect(this);
        shadow->setBlurRadius(12);      // 模糊半径
        shadow->setOffset(0, 3);        // 阴影偏移
        shadow->setColor(QColor(0, 0, 0, 30));  // 半透明黑色阴影
        setGraphicsEffect(shadow);
    }
}

// ================================================================================
// 事件处理
// ================================================================================

// 鼠标按下事件
// 参数：event — 鼠标事件对象
// 行为：左键单击时翻转卡片正反面
void FlashCard::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        // 翻转状态
        m_isFront = !m_isFront;

        // 更新正反面可见性
        m_frontWidget->setVisible(m_isFront);   // 正面显示/隐藏
        m_backWidget->setVisible(!m_isFront);   // 背面显示/隐藏
    }

    // 调用父类事件处理
    QFrame::mousePressEvent(event);
}

// 鼠标双击事件
// 参数：event — 鼠标事件对象
// 行为：左键双击时发出 doubleClicked 信号，通知主窗口打开详情
void FlashCard::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        // 发出双击信号，携带单词 ID
        emit doubleClicked(m_wordId);
    }

    // 调用父类事件处理
    QFrame::mouseDoubleClickEvent(event);
}

// 鼠标进入事件
// 参数：event — 鼠标事件对象
// 行为：鼠标悬停时边框高亮，使用强调色
void FlashCard::enterEvent(QEnterEvent *event)
{
    // 悬停时的样式：边框使用强调色
    QString style = QString(R"(
        FlashCard {
            background-color: %1;
            border: 1.5px solid %3;       /* 强调色边框 */
            border-radius: 14px;
        }
        #cardFront { background-color: transparent; }
        #cardBack {
            background-color: %2;
            border-radius: 14px;
        }
        #cardTag {
            font-size: 11px; font-weight: 600; color: %3;
            background-color: rgba(255,255,255,0.6);
            border: 1px solid %3; border-radius: 6px; padding: 2px 8px;
        }
        #cardWord { font-size: 20px; font-weight: 700; color: #2d3748; padding: 4px 0; }
        #cardPhonetic { font-size: 13px; color: #64748b; margin-bottom: 10px; }
        #cardMeaning { font-size: 16px; font-weight: 600; color: #374151; line-height: 1.5; }
        #cardHint { font-size: 11px; color: #94a3b8; margin-top: 6px; }
        #cardDetailBtn { font-size: 12px; color: #ffffff; background-color: %3; border: none; border-radius: 8px; padding: 4px 14px; margin-top: 4px; }
    )").arg(m_frontColor, m_backColor, m_accentColor);

    // 应用悬停样式
    setStyleSheet(style);

    // 调用父类事件处理
    QFrame::enterEvent(event);
}

// 鼠标离开事件
// 参数：event — 鼠标事件对象
// 行为：鼠标离开时恢复原有样式
void FlashCard::leaveEvent(QEvent *event)
{
    // 恢复原有样式
    applyCardStyle();

    // 调用父类事件处理
    QFrame::leaveEvent(event);
}

// 重置为正面朝上
// 行为：将卡片翻转回正面，显示英文单词
void FlashCard::resetToFront()
{
    m_isFront = true;
    m_frontWidget->setVisible(true);   // 显示正面
    m_backWidget->setVisible(false);   // 隐藏背面
}