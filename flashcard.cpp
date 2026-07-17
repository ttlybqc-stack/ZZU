// ================================================================================
// 文件：flashcard.cpp
// 功能：单词闪卡组件的实现
// 所属：Qt 6.5 英语词汇学习应用 — 自定义控件层
// 概述：
//   实现物理闪卡风格的单词卡片控件。正面展示英文单词，点击翻转为背面
//   展示音标和释义。卡片颜色根据等级标签自动编码。
//   核心交互：
//   - 单击 → flip：切换 m_isFront 并更新正面/背面容器可见性
//   - 双击 → emit doubleClicked(wordId)：通知主窗口打开详情弹窗
//   - hover → 边框高亮为强调色，leave → 恢复默认边框
//   配色方案：5 种等级配色 + 1 种默认配色，每种包含正/背底色 + 强调色
// ================================================================================

#include "flashcard.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QGraphicsDropShadowEffect>

// ================================================================================
// 构造函数
// ================================================================================

// 【功能】构造单词闪卡
// 【参数】
//   word   — 单词信息（包含 ID、英文、音标、释义、等级标签）
//   parent — 父窗口指针
// 【核心逻辑】
//   1. 根据单词等级标签调用 determineColors() 确定配色方案
//   2. 调用 setupUI() 创建正面和背面双容器布局
//   3. 调用 applyCardStyle() 应用 QSS 样式和阴影效果
FlashCard::FlashCard(const Word &word, QWidget *parent)
    : QFrame(parent)
    , m_wordId(word.id)
    , m_isFront(true)              // 默认正面朝上
    , m_frontWidget(nullptr)
    , m_backWidget(nullptr)
    , m_wordLabel(nullptr)
    , m_tagLabel(nullptr)
    , m_phoneticLabel(nullptr)
    , m_meaningLabel(nullptr)
{
    determineColors(word.tag);     // 根据等级标签确定配色
    setupUI(word);                 // 设置 UI 布局
    applyCardStyle();              // 应用样式
}

// ================================================================================
// UI 设置
// ================================================================================

// 【功能】设置卡片 UI 布局（正面 + 背面双容器）
// 【参数】word — 单词信息
// 【核心逻辑】
//   卡片固定尺寸 170×210，使用垂直布局。
//   正面（m_frontWidget，默认可见）：
//     - 右上角等级标签（靠右对齐）
//     - 弹性空间
//     - 英文单词（20px 加粗居中，自动换行应对长单词）
//     - 弹性空间
//     - "点击翻转"提示
//   背面（m_backWidget，默认隐藏）：
//     - 右上角等级标签（靠右对齐）
//     - 弹性空间
//     - 音标文字（13px 灰色居中）
//     - 中文释义（16px 加粗居中，自动换行）
//     - 弹性空间
//     - "点击翻转"提示
//   鼠标光标设为手型（PointingHandCursor），提示可点击
void FlashCard::setupUI(const Word &word)
{
    // 固定卡片尺寸
    setFixedSize(170, 210);

    // 鼠标指针设为手型，提示可点击交互
    setCursor(Qt::PointingHandCursor);

    // 主布局（正反面叠加在同一位置）
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);  // 无边距
    mainLayout->setSpacing(0);                     // 无间距

    // ========== 正面容器 ==========
    m_frontWidget = new QWidget(this);
    m_frontWidget->setObjectName("cardFront");

    QVBoxLayout *frontLayout = new QVBoxLayout(m_frontWidget);
    frontLayout->setContentsMargins(16, 14, 16, 14);  // 内边距
    frontLayout->setSpacing(0);

    // 等级标签（右上角，靠右对齐）
    QHBoxLayout *tagRow = new QHBoxLayout;
    tagRow->addStretch();                              // 左侧弹性空间，把标签推到右边
    m_tagLabel = new QLabel(word.tag.isEmpty() ? "" : word.tag);
    m_tagLabel->setObjectName("cardTag");
    tagRow->addWidget(m_tagLabel);
    frontLayout->addLayout(tagRow);

    // 顶部弹性空间（上下居中）
    frontLayout->addStretch();

    // 英文单词（大号居中）
    m_wordLabel = new QLabel(word.word);
    m_wordLabel->setObjectName("cardWord");
    m_wordLabel->setAlignment(Qt::AlignCenter);       // 居中显示
    m_wordLabel->setWordWrap(true);                   // 长单词自动换行
    frontLayout->addWidget(m_wordLabel);

    // 底部弹性空间
    frontLayout->addStretch();

    // 提示文字
    QLabel *hintLabel = new QLabel("点击翻转");
    hintLabel->setObjectName("cardHint");
    hintLabel->setAlignment(Qt::AlignCenter);
    frontLayout->addWidget(hintLabel);

    // 正面添加到主布局
    mainLayout->addWidget(m_frontWidget);

    // ========== 背面容器（默认隐藏） ==========
    m_backWidget = new QWidget(this);
    m_backWidget->setObjectName("cardBack");
    m_backWidget->setVisible(false);  // 默认隐藏，点击翻转时显示

    QVBoxLayout *backLayout = new QVBoxLayout(m_backWidget);
    backLayout->setContentsMargins(16, 14, 16, 14);  // 内边距
    backLayout->setSpacing(0);

    // 等级标签（右上角，背面同样显示）
    QHBoxLayout *backTagRow = new QHBoxLayout;
    backTagRow->addStretch();                          // 推到右边
    QLabel *backTagLabel = new QLabel(word.tag.isEmpty() ? "" : word.tag);
    backTagLabel->setObjectName("cardTag");
    backTagRow->addWidget(backTagLabel);
    backLayout->addLayout(backTagRow);

    // 顶部弹性空间
    backLayout->addStretch();

    // 音标（居中显示）
    m_phoneticLabel = new QLabel(word.phonetic.isEmpty() ? "" : word.phonetic);
    m_phoneticLabel->setObjectName("cardPhonetic");
    m_phoneticLabel->setAlignment(Qt::AlignCenter);
    backLayout->addWidget(m_phoneticLabel);

    // 中文释义（居中，自动换行）
    m_meaningLabel = new QLabel(word.meaning);
    m_meaningLabel->setObjectName("cardMeaning");
    m_meaningLabel->setAlignment(Qt::AlignCenter);
    m_meaningLabel->setWordWrap(true);
    backLayout->addWidget(m_meaningLabel);

    // 底部弹性空间
    backLayout->addStretch();

    // 提示文字
    QLabel *backHint = new QLabel("点击翻转");
    backHint->setObjectName("cardHint");
    backHint->setAlignment(Qt::AlignCenter);
    backLayout->addWidget(backHint);

    // 背面添加到主布局
    mainLayout->addWidget(m_backWidget);
}

// 【功能】根据单词等级标签确定卡片配色方案
// 【参数】tag — 等级标签（如 "A1", "B2", "CET4", "CET6"）
// 【核心逻辑】
//   将标签转小写后匹配，设置 m_frontColor（正面底）、m_backColor（背面底）、
//   m_accentColor（强调色/标签边框色/hover 边框色）。
//   配色设计原则：使用柔和低饱和度的颜色，与主界面浅色调背景协调。
//   分级逻辑：
//     A1/A2     → 薄荷绿系：轻松入门色，代表初级
//     B1/B2     → 杏色系：进阶提升色，代表中级
//     CET4      → 雾蓝系：四级备考色
//     CET6      → 淡薰衣草紫系：六级进击色
//     默认/其他  → 灰蓝系：通用中性色
void FlashCard::determineColors(const QString &tag)
{
    QString t = tag.toLower();  // 转小写，便于不区分大小写匹配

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

// 【功能】应用卡片样式表（QSS）和阴影效果
// 【核心逻辑】
//   1. 通过 QString::arg() 将动态颜色变量注入样式表模板
//   2. FlashCard 选择器设置正面底色、边框、圆角
//   3. #cardFront 透明背景（继承卡片底色）
//   4. #cardBack 设置背面底色 + 圆角
//   5. #cardTag 等级标签：强调色文字 + 半透明白底 + 强调色边框
//   6. #cardWord / #cardPhonetic / #cardMeaning / #cardHint 各自的字体样式
//   7. 添加 QGraphicsDropShadowEffect 外阴影（blur=12, offset=0,3, alpha=30）
//     增强卡片的立体感和层次感
void FlashCard::applyCardStyle()
{
    QString style = QString(R"(
        /* 卡片整体样式：正面底色 + 灰色边框 + 圆角 */
        FlashCard {
            background-color: %1;       /* 正面底色（根据等级变化） */
            border: 1.5px solid #e2e8f0;  /* 灰色边框 */
            border-radius: 14px;        /* 圆角 */
        }

        /* 正面容器：透明背景，继承卡片底色 */
        #cardFront {
            background-color: transparent;
        }

        /* 背面容器：背面底色 + 圆角 */
        #cardBack {
            background-color: %2;       /* 背面底色（根据等级变化，比正面浅） */
            border-radius: 14px;
        }

        /* 等级标签：强调色文字 + 半透明白底 + 强调色边框 */
        #cardTag {
            font-size: 11px;
            font-weight: 600;
            color: %3;                   /* 强调色文字 */
            background-color: rgba(255,255,255,0.6);  /* 半透明白色背景 */
            border: 1px solid %3;        /* 强调色边框 */
            border-radius: 6px;
            padding: 2px 8px;
        }

        /* 英文单词：20px 加粗深灰色 */
        #cardWord {
            font-size: 20px;
            font-weight: 700;
            color: #2d3748;
            padding: 4px 0;
        }

        /* 音标：13px 灰色 */
        #cardPhonetic {
            font-size: 13px;
            color: #64748b;
            margin-bottom: 10px;
        }

        /* 中文释义：16px 加粗深灰色，行高 1.5 */
        #cardMeaning {
            font-size: 16px;
            font-weight: 600;
            color: #374151;
            line-height: 1.5;
        }

        /* 提示文字：11px 浅灰色 */
        #cardHint {
            font-size: 11px;
            color: #94a3b8;
            margin-top: 6px;
        }
    )").arg(m_frontColor, m_backColor, m_accentColor);

    // 应用样式表
    setStyleSheet(style);

    // 添加卡片外阴影效果（仅在首次创建时添加，避免重复）
    if (graphicsEffect() == nullptr) {
        QGraphicsDropShadowEffect *shadow = new QGraphicsDropShadowEffect(this);
        shadow->setBlurRadius(12);                      // 模糊半径：柔和阴影
        shadow->setOffset(0, 3);                        // 偏移：向下 3px
        shadow->setColor(QColor(0, 0, 0, 30));         // 半透明黑色阴影（约 12% 不透明度）
        setGraphicsEffect(shadow);
    }
}

// ================================================================================
// 事件处理
// ================================================================================

// 【功能】鼠标按下事件 — 单击翻转卡片
// 【参数】event — 鼠标事件对象
// 【核心逻辑】
//   1. 判断是否为左键按下
//   2. 切换 m_isFront 状态（true ↔ false）
//   3. 根据 m_isFront 更新正面/背面容器可见性：
//      - m_isFront = true  → 正面可见，背面隐藏
//      - m_isFront = false → 正面隐藏，背面可见
//   4. 调用父类 mousePressEvent 保持 Qt 事件链完整
//   注意：此方法处理"翻转"，与双击事件不冲突 —
//   Qt 会自动识别单双击，双击时先触发 press → release → doubleClick
void FlashCard::mousePressEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        // 翻转状态
        m_isFront = !m_isFront;

        // 更新正反面可见性
        m_frontWidget->setVisible(m_isFront);   // 正面：true=显示, false=隐藏
        m_backWidget->setVisible(!m_isFront);   // 背面：与正面相反
    }

    // 调用父类事件处理（保持 Qt 事件链完整）
    QFrame::mousePressEvent(event);
}

// 【功能】鼠标双击事件 — 发出打开详情信号
// 【参数】event — 鼠标事件对象
// 【核心逻辑】
//   1. 判断是否为左键双击
//   2. emit doubleClicked(m_wordId) 通知主窗口
//   3. 调用父类 mouseDoubleClickEvent
//   此信号通常被主窗口连接，用于打开 WordDetailDialog
void FlashCard::mouseDoubleClickEvent(QMouseEvent *event)
{
    if (event->button() == Qt::LeftButton) {
        // 发出双击信号，携带单词 ID
        emit doubleClicked(m_wordId);
    }

    QFrame::mouseDoubleClickEvent(event);
}

// 【功能】鼠标进入事件 — 悬停时高亮边框
// 【参数】event — 进入事件对象
// 【核心逻辑】
//   重新构建样式表，将边框颜色从默认灰色 (#e2e8f0) 改为强调色 m_accentColor，
//   其余样式保持不变（颜色、字号、间距等）。
//   这种方式比 CSS :hover 伪类更灵活，因为强调色是运行时动态决定的。
void FlashCard::enterEvent(QEnterEvent *event)
{
    // 悬停时的样式：边框使用强调色
    QString style = QString(R"(
        FlashCard {
            background-color: %1;
            border: 1.5px solid %3;       /* 强调色边框（替代灰色） */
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
    )").arg(m_frontColor, m_backColor, m_accentColor);

    setStyleSheet(style);

    QFrame::enterEvent(event);
}

// 【功能】鼠标离开事件 — 恢复默认样式
// 【参数】event — 离开事件对象
// 【核心逻辑】调用 applyCardStyle() 恢复默认样式（灰色边框）
void FlashCard::leaveEvent(QEvent *event)
{
    // 恢复原有样式（灰色边框）
    applyCardStyle();

    QFrame::leaveEvent(event);
}

// 【功能】重置卡片为正面朝上
// 【核心逻辑】将 m_isFront 设为 true，正面可见，背面隐藏
void FlashCard::resetToFront()
{
    m_isFront = true;
    m_frontWidget->setVisible(true);   // 显示正面
    m_backWidget->setVisible(false);   // 隐藏背面
}
