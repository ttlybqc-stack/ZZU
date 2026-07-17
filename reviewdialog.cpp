// ================================================================================
// 文件：reviewdialog.cpp
// 功能：单词复习弹窗的实现
// 所属：Qt 6.5 英语词汇学习应用 — 对话框层
// 概述：
//   实现单词复习的完整流程：加载未知单词列表 → 逐个展示 → 用户标记 →
//   记录学习日志 → 完成页。核心特点：
//   - 无边框 + 半透明背景设计，卡片式圆角视觉风格
//   - 单词切换淡入动画（QPropertyAnimation 控制 QGraphicsOpacityEffect）
//   - 认识/不认识按钮用颜色编码（绿色/红色渐变）直观区分
//   - 复习完成后动态切换为完成页布局
// ================================================================================

#include "reviewdialog.h"
#include "usermanager.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QPropertyAnimation>
#include <QMessageBox>

// ================================================================================
// 构造函数
// ================================================================================

// 【功能】构造复习对话框 — 加载未知单词列表并构建 UI
// 【参数】
//   userId — 当前登录用户 ID
//   parent — 父窗口指针
// 【核心逻辑】
//   1. 设置无边框窗口样式 + 半透明背景 + 固定尺寸
//   2. 相对于父窗口居中定位（无边框窗口不会自动居中）
//   3. 创建主卡片容器，添加阴影效果增强立体感
//   4. 构建垂直布局：标题栏（"单词复习" + 关闭按钮）→ 进度标签 →
//      单词内容区（英文单词、ID、音标、分隔线、释义、等级标签）→
//      底部按钮栏（认识 绿色 / 不认识 红色）
//   5. 通过 UserManager 加载用户的未知单词列表
//   6. 调用 showNextWord() 展示第一个单词
ReviewDialog::ReviewDialog(int userId, QWidget *parent) :
    QDialog(parent),
    m_userId(userId),
    m_currentIndex(0)
{
    // 设置无边框窗口 + 半透明背景
    setWindowFlags(Qt::FramelessWindowHint);
    setAttribute(Qt::WA_TranslucentBackground);
    setFixedSize(460, 500);

    // 无边框窗口不会自动居中，手动计算居中位置
    if (parent) {
        QPoint center = parent->geometry().center();
        move(center.x() - width() / 2, center.y() - height() / 2);
    }

    // 创建主卡片容器
    QWidget *card = new QWidget(this);
    card->setObjectName("reviewCard");
    card->setFixedSize(460, 500);

    // 为卡片添加下落式阴影效果
    QGraphicsDropShadowEffect *shadow = new QGraphicsDropShadowEffect(this);
    shadow->setBlurRadius(15);                       // 模糊半径：柔和阴影
    shadow->setXOffset(0);                           // 水平偏移：无
    shadow->setYOffset(5);                           // 垂直偏移：向下 5px
    shadow->setColor(QColor(0, 0, 0, 20));          // 半透明黑色阴影
    card->setGraphicsEffect(shadow);

    // 卡片外层布局
    QVBoxLayout *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(0, 0, 0, 0);

    // 内容区域（带内边距）
    QWidget *contentWidget = new QWidget(card);
    contentWidget->setObjectName("contentWidget");

    QVBoxLayout *contentLayout = new QVBoxLayout(contentWidget);
    contentLayout->setContentsMargins(32, 32, 32, 24);
    contentLayout->setSpacing(8);

    // ---- 标题栏：标题 + 关闭按钮 ----
    QHBoxLayout *headerLayout = new QHBoxLayout();

    QLabel *titleLabel = new QLabel("单词复习", contentWidget);
    titleLabel->setStyleSheet("font-size: 20px; font-weight: 700; color: #1f2937;");
    headerLayout->addWidget(titleLabel);
    headerLayout->addStretch();

    // 关闭按钮（×）
    m_closeBtn = new QPushButton("×", contentWidget);
    m_closeBtn->setObjectName("closeBtn");
    m_closeBtn->setFixedSize(32, 32);
    m_closeBtn->setStyleSheet(
        "QPushButton#closeBtn {"
        "   background: rgba(156, 163, 175, 0.1);"
        "   border: none;"
        "   border-radius: 6px;"
        "   color: #6b7280;"
        "   font-size: 20px;"
        "   font-weight: 400;"
        "   padding: 4px 8px;"
        "}"
        "QPushButton#closeBtn:hover {"
        "   background: rgba(239, 68, 68, 0.15);"     // hover 时淡红色背景
        "   color: #ef4444;"                           // hover 时红色文字
        "}"
        "QPushButton#closeBtn:pressed {"
        "   background: rgba(239, 68, 68, 0.25);"     // 按下时更深的红色
        "}");

    // 关闭按钮连接 reject（不保存，直接关闭）
    connect(m_closeBtn, &QPushButton::clicked, this, &QDialog::reject);
    headerLayout->addWidget(m_closeBtn);

    contentLayout->addLayout(headerLayout);

    // ---- 进度标签 ----
    m_progressLabel = new QLabel(contentWidget);
    m_progressLabel->setStyleSheet("font-size: 13px; color: #9ca3af;");
    contentLayout->addWidget(m_progressLabel);

    contentLayout->addSpacing(12);

    // ---- 英文单词（居中大字） ----
    m_wordLabel = new QLabel(contentWidget);
    m_wordLabel->setStyleSheet("font-size: 32px; font-weight: 700; color: #1f2937;");
    m_wordLabel->setAlignment(Qt::AlignCenter);
    contentLayout->addWidget(m_wordLabel);

    // ---- 单词 ID ----
    m_idLabel = new QLabel(contentWidget);
    m_idLabel->setStyleSheet("font-size: 14px; color: #9ca3af;");
    m_idLabel->setAlignment(Qt::AlignCenter);
    contentLayout->addWidget(m_idLabel);

    // ---- 音标 ----
    m_phoneticLabel = new QLabel(contentWidget);
    m_phoneticLabel->setStyleSheet("font-size: 16px; color: #6b7280;");
    m_phoneticLabel->setAlignment(Qt::AlignCenter);
    contentLayout->addWidget(m_phoneticLabel);

    // ---- 分隔线 ----
    QFrame *separator = new QFrame(contentWidget);
    separator->setFrameShape(QFrame::HLine);          // 水平分割线
    separator->setFrameShadow(QFrame::Plain);
    separator->setStyleSheet("color: #cbd5e1; margin: 8px 0;");
    contentLayout->addWidget(separator);

    // ---- 中文释义 ----
    m_meaningLabel = new QLabel(contentWidget);
    m_meaningLabel->setStyleSheet("font-size: 16px; font-weight: 500; color: #374151;");
    m_meaningLabel->setAlignment(Qt::AlignCenter);
    m_meaningLabel->setWordWrap(true);                 // 长释义自动换行
    contentLayout->addWidget(m_meaningLabel);

    // ---- 等级标签 ----
    m_tagLabel = new QLabel(contentWidget);
    m_tagLabel->setStyleSheet("font-size: 14px; color: #6366f1; font-weight: 500;");
    m_tagLabel->setAlignment(Qt::AlignCenter);
    contentLayout->addWidget(m_tagLabel);

    contentLayout->addSpacing(8);

    // ---- 底部按钮栏：认识 + 不认识 ----
    QHBoxLayout *btnLayout = new QHBoxLayout();
    btnLayout->setSpacing(20);

    // 认识按钮（绿色渐变）
    m_knownBtn = new QPushButton("认识", contentWidget);
    m_knownBtn->setFixedSize(140, 38);
    m_knownBtn->setStyleSheet(
        "QPushButton {"
        "   background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #4ade80, stop:1 #22c55e);"
        "   border: none;"
        "   border-radius: 8px;"
        "   color: white;"
        "   font-size: 15px;"
        "   font-weight: 600;"
        "}"
        "QPushButton:hover {"
        "   background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #22c55e, stop:1 #16a34a);"
        "}"
        "QPushButton:pressed {"
        "   background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #16a34a, stop:1 #15803d);"
        "}");
    connect(m_knownBtn, &QPushButton::clicked, this, &ReviewDialog::onKnownClicked);

    // 不认识按钮（红色渐变）
    m_unknownBtn = new QPushButton("不认识", contentWidget);
    m_unknownBtn->setFixedSize(140, 38);
    m_unknownBtn->setStyleSheet(
        "QPushButton {"
        "   background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #f87171, stop:1 #ef4444);"
        "   border: none;"
        "   border-radius: 8px;"
        "   color: white;"
        "   font-size: 15px;"
        "   font-weight: 600;"
        "}"
        "QPushButton:hover {"
        "   background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #ef4444, stop:1 #dc2626);"
        "}"
        "QPushButton:pressed {"
        "   background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #dc2626, stop:1 #b91c1c);"
        "}");
    connect(m_unknownBtn, &QPushButton::clicked, this, &ReviewDialog::onUnknownClicked);

    btnLayout->addWidget(m_knownBtn);
    btnLayout->addWidget(m_unknownBtn);

    contentLayout->addLayout(btnLayout);

    // 卡片布局组装
    cardLayout->addWidget(contentWidget);
    card->setLayout(cardLayout);

    // 最外层布局（无边距，直接填满对话框）
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->addWidget(card);
    setLayout(mainLayout);

    // 卡片整体样式：浅蓝到浅紫的渐变背景 + 圆角
    setStyleSheet(
        "QWidget#reviewCard {"
        "   background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #dbe4f4, stop:1 #e8dff5);"
        "   border-radius: 16px;"
        "}"
        "QWidget#contentWidget {"
        "   background: transparent;"  // 内容区背景透明，继承卡片背景
        "}");

    // 加载用户的未知单词列表
    UserManager userManager;
    QVector<UserManager::UnknownWord> unknownWords = userManager.getUnknownWords(m_userId);

    // 将数据库记录转换为键值对格式，存入 m_reviewWords
    for (const auto &uw : unknownWords) {
        QMap<QString, QVariant> wordData;
        wordData["id"] = uw.id;
        wordData["word"] = uw.word;
        wordData["phonetic"] = uw.phonetic;
        wordData["meaning"] = uw.meaning;
        wordData["tag"] = uw.tag;
        m_reviewWords.append(wordData);
    }

    // 展示第一个单词（或空列表时直接显示完成页）
    showNextWord();
}

// 【功能】析构函数
ReviewDialog::~ReviewDialog()
{
}

// ================================================================================
// 单词展示
// ================================================================================

// 【功能】显示下一个待复习单词（或完成页）
// 【核心逻辑】
//   1. 边界检查：若当前索引 >= 列表大小，调用 showCompletionPage() 并返回
//   2. 从 m_reviewWords 中取出当前单词数据
//   3. 刷新各个标签内容：英文单词、ID、音标、释义、等级标签
//   4. 更新进度文字（"进度: X/Y"）
//   5. 确保认识/不认识按钮可见（从完成页切回时的恢复）
//   6. 通过 QGraphicsOpacityEffect 创建淡入动画：
//      - 创建新的透明度效果绑定到单词标签
//      - QPropertyAnimation 在 300ms 内从 0 渐变到 1
//      - 使用 DeleteWhenStopped 模式，动画结束后自动清理资源
void ReviewDialog::showNextWord()
{
    // 边界检查：已复习完所有单词
    if (m_currentIndex >= m_reviewWords.size()) {
        showCompletionPage();  // 显示完成页
        return;
    }

    // 获取当前单词数据
    QMap<QString, QVariant> wordData = m_reviewWords[m_currentIndex];

    // 刷新所有标签内容
    m_wordLabel->setStyleSheet("font-size: 32px; font-weight: 700; color: #1f2937;");
    m_wordLabel->setText(wordData["word"].toString());
    m_idLabel->setText(QString("ID: %1").arg(wordData["id"].toInt()));
    m_phoneticLabel->setText(wordData["phonetic"].toString());
    m_meaningLabel->setText(wordData["meaning"].toString());
    m_tagLabel->setText(wordData["tag"].toString());
    m_progressLabel->setText(QString("进度: %1/%2").arg(m_currentIndex + 1).arg(m_reviewWords.size()));

    // 确保按钮可见（从完成页返回时需要恢复）
    m_knownBtn->setVisible(true);
    m_unknownBtn->setVisible(true);

    // 淡入动画效果：对单词标签添加透明度渐变
    QGraphicsOpacityEffect *effect = new QGraphicsOpacityEffect(m_wordLabel);
    m_wordLabel->setGraphicsEffect(effect);

    QPropertyAnimation *anim = new QPropertyAnimation(effect, "opacity");
    anim->setDuration(300);          // 动画时长 300ms
    anim->setStartValue(0);          // 起始：完全透明
    anim->setEndValue(1);            // 结束：完全不透明
    anim->start(QPropertyAnimation::DeleteWhenStopped);  // 动画结束后自动删除
}

// ================================================================================
// 完成页
// ================================================================================

// 【功能】显示复习完成页面
// 【核心逻辑】
//   1. 隐藏仅复习过程中显示的控件：进度标签、ID 标签、音标标签、分隔线
//   2. 隐藏英文单词标签
//   3. 将释义标签改为祝贺文字"恭喜！复习完成"
//   4. 将等级标签改为提示文字"已完成所有单词复习"
//   5. 隐藏认识/不认识按钮
//   6. 创建并添加"关闭"按钮：
//      - 蓝紫渐变色搭配（紫色系，区别于复习按钮的绿/红）
//      - 居中放置（左右各加 stretch）
//      - 点击触发 QDialog::accept
//   7. 在释义标签上方和等级标签下方添加弹性空间，使文字垂直居中
void ReviewDialog::showCompletionPage()
{
    // 隐藏进度和元数据控件
    m_progressLabel->setVisible(false);
    m_idLabel->setVisible(false);
    m_phoneticLabel->setVisible(false);

    // 查找并隐藏分隔线（QFrame::HLine）
    QWidget *parentWidget = m_wordLabel->parentWidget();
    for (QObject *child : parentWidget->children()) {
        if (QFrame *frame = qobject_cast<QFrame *>(child)) {
            if (frame->frameShape() == QFrame::HLine) {
                frame->setVisible(false);
            }
        }
    }

    // 隐藏单词标签
    m_wordLabel->setVisible(false);

    // 修改释义和等级标签文字为完成提示
    m_meaningLabel->setText("恭喜！复习完成");
    m_tagLabel->setText("已完成所有单词复习");

    // 隐藏复习操作按钮
    m_knownBtn->setVisible(false);
    m_unknownBtn->setVisible(false);

    // 创建关闭按钮（蓝紫渐变风格）
    QPushButton *finishBtn = new QPushButton("关闭", this);
    finishBtn->setFixedSize(140, 38);
    finishBtn->setStyleSheet(
        "QPushButton {"
        "   background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #93c5fd, stop:1 #c4b5fd);"
        "   border: none;"
        "   border-radius: 8px;"
        "   color: white;"
        "   font-size: 15px;"
        "   font-weight: 600;"
        "}"
        "QPushButton:hover {"
        "   background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #60a5fa, stop:1 #a78bfa);"
        "}");

    // 点击关闭按钮 → QDialog::accept（保存状态）
    connect(finishBtn, &QPushButton::clicked, this, &QDialog::accept);

    // 按钮水平居中布局
    QHBoxLayout *btnLayout = new QHBoxLayout();
    btnLayout->addStretch();
    btnLayout->addWidget(finishBtn);
    btnLayout->addStretch();

    // 在当前内容布局中插入弹性空间和按钮
    QVBoxLayout *contentLayout = qobject_cast<QVBoxLayout *>(m_wordLabel->parentWidget()->layout());
    if (contentLayout) {
        // 在释义上方和等级下方插入弹性空间，使文字垂直居中
        contentLayout->insertStretch(contentLayout->indexOf(m_meaningLabel), 1);
        contentLayout->insertStretch(contentLayout->indexOf(m_tagLabel) + 1, 1);
        // 添加关闭按钮
        contentLayout->addLayout(btnLayout);
    }
}

// ================================================================================
// 事件处理
// ================================================================================

// 【功能】用户标记当前单词为"认识"
// 【核心逻辑】
//   1. 边界检查：确保当前索引有效
//   2. 获取当前单词 ID
//   3. 调用 UserManager::removeUnknownRecord() 从未知列表中移除
//   4. 调用 UserManager::addStudyLog() 记录正确学习日志（known=true）
//   5. m_currentIndex++ 移到下一个单词
//   6. 调用 showNextWord() 显示下一个（或完成页）
void ReviewDialog::onKnownClicked()
{
    // 边界保护
    if (m_currentIndex >= m_reviewWords.size()) {
        return;
    }

    QMap<QString, QVariant> wordData = m_reviewWords[m_currentIndex];
    int wordId = wordData["id"].toInt();

    // 数据库操作
    UserManager userManager;
    userManager.removeUnknownRecord(m_userId, wordId);  // 从未知列表移除（已掌握）
    userManager.addStudyLog(m_userId, wordId, true);    // 记录正确日志

    // 前进到下一个单词
    m_currentIndex++;
    showNextWord();
}

// 【功能】用户标记当前单词为"不认识"
// 【核心逻辑】
//   1. 边界检查：确保当前索引有效
//   2. 获取当前单词 ID
//   3. 调用 UserManager::addUnknownRecord() 保留在未知列表（可能已存在，重新确认）
//   4. 调用 UserManager::addStudyLog() 记录错误学习日志（known=false）
//   5. m_currentIndex++ 移到下一个单词
//   6. 调用 showNextWord() 显示下一个（或完成页）
void ReviewDialog::onUnknownClicked()
{
    // 边界保护
    if (m_currentIndex >= m_reviewWords.size()) {
        return;
    }

    QMap<QString, QVariant> wordData = m_reviewWords[m_currentIndex];
    int wordId = wordData["id"].toInt();

    // 数据库操作
    UserManager userManager;
    userManager.addUnknownRecord(m_userId, wordId);     // 保留在未知列表
    userManager.addStudyLog(m_userId, wordId, false);   // 记录错误日志

    // 前进到下一个单词
    m_currentIndex++;
    showNextWord();
}
