// ============================================================================
// 文件名：page_ebbinghaus.cpp
// 功能概述：艾宾浩斯遗忘曲线复习页面实现 —— 基于记忆箱（box）等级系统
//          和间隔复习策略，自动管理单词复习计划。核心机制：
//          1. 维护 review_schedule 表，记录每个已学单词的记忆箱等级和下次复习时间
//          2. 每次打开页面，自动筛选到期的单词形成复习队列
//          3. 每张卡片优先调用 AIService 生成 AI 语法测验题
//          4. API 不可用时自动回退到手动"记得/忘记"模式
//          5. 答对则升级记忆箱（box+1），答错则归零（box=0），
//             分别计算下一次复习时间并写入数据库
// ============================================================================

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

#include "aiservice.h"          // AI 服务（DeepSeek API 调用，生成语法题）
#include "databasemanager.h"    // 数据库管理（获取数据库连接）

// ===================== 艾宾浩斯间隔常量 =====================
// box 等级对应的"下次复习前等待时长"（秒）。
// box=0: 刚学完/忘记后，20 分钟后即可复习
// box=1: 1 小时后复习
// box=2: 9 小时后复习
// box=3: 1 天后
// box=4: 2 天后
// box=5: 6 天后
// box=6: 15 天后
// box=7: 30 天后（视为长期记忆，再往上升为已掌握）
static const qint64 kIntervalsSec[8] = {
    20 * 60,        // box=0 → 20 分钟
    60 * 60,        // box=1 → 1 小时
    9 * 60 * 60,    // box=2 → 9 小时
    86400,          // box=3 → 1 天
    2 * 86400,      // box=4 → 2 天
    6 * 86400,      // box=5 → 6 天
    15 * 86400,     // box=6 → 15 天
    30 * 86400      // box=7 → 30 天
};
static const int kMasteredBox = 99;  // box >= 99 视为已掌握，不再出现在复习队列中

// ===================== 样式常量（浅色卡片，适配本应用整体主题） =====================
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

// ============================================================================
// 构造函数
// 【功能】初始化艾宾浩斯复习页面：创建 AIService 实例、构建 UI、绑定信号槽
// 【参数】
//   userId  — 当前登录用户 ID
//   apiKey  — DeepSeek / OpenAI API 密钥
//   parent  — 父级 Widget
// 【关键信号槽】
//   AIService::quizReady    → onQuizReady（AI 出题成功）
//   AIService::errorOccurred → onAiError（AI 失败，回退到手动模式）
// ============================================================================
PageEbbinghaus::PageEbbinghaus(int userId, const QString &apiKey, QWidget *parent)
    : QWidget(parent)
    , m_userId(userId)
    , m_apiKey(apiKey)
    , m_ai(new AIService(this))       // 创建 AI 服务子对象
{
    setupUi();  // 纯代码构建 UI 布局

    // AIService 异步信号绑定
    connect(m_ai, &AIService::quizReady, this, &PageEbbinghaus::onQuizReady);
    connect(m_ai, &AIService::errorOccurred, this, &PageEbbinghaus::onAiError);
}

// ============================================================================
// setupUi — 构建 UI 布局
// 【功能】纯代码构建艾宾浩斯复习页面的完整 UI：
//    顶部统计条 → 滚动区域（卡片容器） → 卡片内容：
//    单词展示 → 音标 → 释义 → AI出题按钮 → 状态提示 →
//    题目 → 4 个选项按钮 → 解析标签 → 底部操作栏（记得/忘记/下一张）
// 【核心组件】
//   滚动区域包裹卡片，卡片内垂直排列所有控件
//   4 个选项按钮由 QButtonGroup 管理互斥选中
//   底部有"我记得了"(绿)、"没记住"(红)、"下一张"(紫) 三个按钮
// ============================================================================
void PageEbbinghaus::setupUi()
{
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(32, 24, 32, 24);
    root->setSpacing(16);

    // ===== 顶部统计条 =====
    m_statsLabel = new QLabel("📚 已学 0 词　|　⏳ 待巩固 0 词　|　✅ 已掌握 0 词", this);
    m_statsLabel->setStyleSheet("color:#6b7280; font-size:13px;");
    root->addWidget(m_statsLabel);

    // ===== 滚动区域（防止卡片内容过多溢出） =====
    auto *scroll = new QScrollArea(this);
    scroll->setWidgetResizable(true);
    scroll->setStyleSheet("QScrollArea{border:none;background:transparent;}");

    // 卡片容器（QFrame，白色圆角卡片样式）
    auto *card = new QFrame(scroll);
    card->setStyleSheet(kCardStyle);
    auto *cardL = new QVBoxLayout(card);
    cardL->setContentsMargins(28, 28, 28, 28);
    cardL->setSpacing(14);
    cardL->setAlignment(Qt::AlignTop);

    // 单词标签（大字加粗）
    m_wordLabel = new QLabel(this);
    m_wordLabel->setStyleSheet("color:#111827; font-size:30px; font-weight:700;");
    m_wordLabel->setWordWrap(true);

    // 音标标签（灰色小字）
    m_phoneticLabel = new QLabel(this);
    m_phoneticLabel->setStyleSheet("color:#6b7280; font-size:15px;");

    // 释义标签（默认隐藏，仅在手动回忆模式下可见）
    m_meaningLabel = new QLabel(this);
    m_meaningLabel->setStyleSheet("color:#374151; font-size:15px;");
    m_meaningLabel->setWordWrap(true);

    // "AI 出语法题"按钮
    m_generateBtn = new QPushButton("🤖 AI 出语法题", this);
    m_generateBtn->setStyleSheet(kPrimaryBtn);
    m_generateBtn->setCursor(Qt::PointingHandCursor);
    connect(m_generateBtn, &QPushButton::clicked, this, &PageEbbinghaus::onGenerateClicked);

    // 状态提示标签（如 "第 3 / 10 张 · 记忆箱 L2"）
    m_statusLabel = new QLabel(this);
    m_statusLabel->setStyleSheet("color:#9ca3af; font-size:13px;");
    m_statusLabel->setWordWrap(true);

    // 题目标签（AI 生成的语法选择题题目）
    m_questionLabel = new QLabel(this);
    m_questionLabel->setStyleSheet("color:#111827; font-size:16px; font-weight:500;");
    m_questionLabel->setWordWrap(true);

    // 选项按钮组（4 个 QPushButton，互斥选中）
    m_optionGroup = new QButtonGroup(this);
    m_optionGroup->setExclusive(true);  // 互斥：同一时间只能选一个
    for (int i = 0; i < 4; ++i) {
        auto *b = new QPushButton(this);
        b->setVisible(false);           // 初始隐藏，AI 出题后才显示
        b->setStyleSheet(kOptionBtn);
        b->setCursor(Qt::PointingHandCursor);
        m_optionBtns.append(b);
        m_optionGroup->addButton(b, i); // ID 对应选项索引
        cardL->addWidget(b);            // 将按钮添加到卡片布局
    }
    // 选项按钮点击 → 判定对错
    connect(m_optionGroup, QOverload<int>::of(&QButtonGroup::idClicked),
            this, &PageEbbinghaus::onOptionClicked);

    // 解析/反馈标签（AI 返回的解析和例句，默认隐藏）
    m_explainLabel = new QLabel(this);
    m_explainLabel->setStyleSheet("color:#4b5563; font-size:13px; background:#f9fafb;"
                                  "border-radius:8px; padding:10px 12px;");
    m_explainLabel->setWordWrap(true);

    // "下一张"按钮（紫色主色）
    m_nextBtn = new QPushButton("→ 下一张", this);
    m_nextBtn->setStyleSheet(kPrimaryBtn);
    m_nextBtn->setCursor(Qt::PointingHandCursor);
    connect(m_nextBtn, &QPushButton::clicked, this, &PageEbbinghaus::onNextClicked);

    // "我记得了"按钮（绿色），仅在回退手动模式可见
    m_rememberedBtn = new QPushButton("✓ 我记住了", this);
    m_rememberedBtn->setStyleSheet(kGreenBtn);
    m_rememberedBtn->setCursor(Qt::PointingHandCursor);
    connect(m_rememberedBtn, &QPushButton::clicked, this, &PageEbbinghaus::onRememberedClicked);

    // "没记住"按钮（红色），仅在回退手动模式可见
    m_forgotBtn = new QPushButton("✗ 没记住", this);
    m_forgotBtn->setStyleSheet(kRedBtn);
    m_forgotBtn->setCursor(Qt::PointingHandCursor);
    connect(m_forgotBtn, &QPushButton::clicked, this, &PageEbbinghaus::onForgotClicked);

    // 按顺序添加控件到卡片布局
    cardL->addWidget(m_wordLabel);
    cardL->addWidget(m_phoneticLabel);
    cardL->addWidget(m_meaningLabel);
    cardL->addWidget(m_generateBtn);
    cardL->addWidget(m_statusLabel);
    cardL->addWidget(m_questionLabel);
    // 注意：4 个选项按钮已在循环中添加到 cardL
    cardL->addWidget(m_explainLabel);

    // 底部操作按钮行
    auto *btnRow = new QHBoxLayout;
    btnRow->addWidget(m_rememberedBtn);
    btnRow->addWidget(m_forgotBtn);
    btnRow->addStretch(1);          // 弹性空间
    btnRow->addWidget(m_nextBtn);
    cardL->addLayout(btnRow);

    cardL->addStretch(1);           // 底部弹性空间

    scroll->setWidget(card);
    root->addWidget(scroll, 1);     // 滚动区域占满剩余空间
}

// ===================== 复习计划管理 =====================

// ============================================================================
// seedIfNeeded — 播种复习计划
// 【功能】将用户标记为"已学会"(is_known=1) 的单词纳入 review_schedule 表，
//         如果该单词已经在计划中（INSERT OR IGNORE）则跳过。
//         初始等级 box=0，下次复习时间=now（立即可以复习）。
// 【核心逻辑】
//   SQL: INSERT OR IGNORE INTO review_schedule
//        从 study_log 中选出 is_known=1 且尚未在 review_schedule 中的单词
// ============================================================================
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
    q.addBindValue(now);   // first_learned = 首次学习时间
    q.addBindValue(now);   // last_review = 上次复习时间
    q.addBindValue(now);   // next_review = now（立即可复习）
    q.addBindValue(m_userId);
    if (!q.exec())
        qDebug() << "seed review_schedule 失败：" << q.lastError().text();
}

// ============================================================================
// loadDueQueue — 加载到期复习队列
// 【功能】从 review_schedule 表中查询所有 box<99（未掌握）且 next_review<=now
//        （已到期）的单词，按 next_review 升序排列，存入 m_queue
// 【核心逻辑】
//   查询结果为 QVariantMap 列表，每个元素包含：word_id, word, meaning, phonetic, box
// ============================================================================
void PageEbbinghaus::loadDueQueue()
{
    m_queue.clear();                              // 清空旧队列
    qint64 now = QDateTime::currentSecsSinceEpoch();
    QSqlQuery q;
    q.prepare("SELECT rs.word_id, w.word, w.meaning, w.phonetic, rs.box "
              "FROM review_schedule rs JOIN words w ON w.id = rs.word_id "
              "WHERE rs.user_id = ? AND rs.box < 99 AND rs.next_review <= ? "
              "ORDER BY rs.next_review ASC");    // 按到期时间排序，越早到期的越先复习
    q.addBindValue(m_userId);
    q.addBindValue(now);
    if (q.exec()) {
        while (q.next()) {
            QVariantMap m;
            m["word_id"] = q.value(0);
            m["word"] = q.value(1);
            m["meaning"] = q.value(2);
            m["phonetic"] = q.value(3);
            m["box"] = q.value(4);               // 当前记忆箱等级
            m_queue.append(m);
        }
    } else {
        qDebug() << "loadDueQueue 失败：" << q.lastError().text();
    }
}

// ============================================================================
// updateStats — 更新统计标签
// 【功能】查询 review_schedule 表，更新顶部统计条的三个数字：
//        已学（总数）、待巩固（box<99 且已到期）、已掌握（box>=99）
// ============================================================================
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
    // 格式化统计信息
    m_statsLabel->setText(QString("📚 已学 %1 词　|　⏳ 待巩固 %2 词　|　✅ 已掌握 %3 词")
                              .arg(total).arg(due).arg(mastered));
}

// ===================== 卡片状态机 =====================

// ============================================================================
// refresh — 刷新整个复习页面
// 【功能】三步初始化：播种新单词 → 加载到期队列 → 展示第一张卡片
//         外部（如 MainWindow 切页时）调用此方法启动/更新复习
// ============================================================================
void PageEbbinghaus::refresh()
{
    seedIfNeeded();    // 将新学单词纳入计划
    loadDueQueue();    // 加载到期复习队列
    // 兜底：如果队列仍为空，说明是全新用户尚无任何学习记录
    // 此时从未学单词中随机取一批纳入复习计划
    if (m_queue.isEmpty()) {
        seedFallback();
        loadDueQueue();
    }
    m_idx = 0;         // 从第一张开始
    updateStats();     // 刷新统计标签
    showCurrent();     // 显示当前卡片
}

// ============================================================================
// seedFallback — 兜底播种
// 【功能】当 review_schedule 为空（全新用户尚未学习任何单词）时，
//         从 words 表中随机取最多 20 个单词纳入复习计划，
//         初始等级 box=0，立即可以复习。
//         确保用户首次打开页面时不会显示"复习完成"的空白状态。
// ============================================================================
void PageEbbinghaus::seedFallback()
{
    qint64 now = QDateTime::currentSecsSinceEpoch();
    QSqlQuery q;
    q.prepare("INSERT OR IGNORE INTO review_schedule "
              "(user_id, word_id, first_learned, last_review, next_review, box, review_count) "
              "SELECT ?, id, ?, ?, ?, 0, 0 FROM words "
              "WHERE id NOT IN (SELECT word_id FROM review_schedule WHERE user_id = ?) "
              "ORDER BY RANDOM() LIMIT 20");
    q.addBindValue(m_userId);
    q.addBindValue(now);
    q.addBindValue(now);
    q.addBindValue(now);
    q.addBindValue(m_userId);
    if (q.exec()) {
        qDebug() << "[seedFallback] 从未学单词中补充" << q.numRowsAffected() << "个到复习队列";
    } else {
        qDebug() << "[seedFallback] 失败：" << q.lastError().text();
    }
}

// ============================================================================
// resetCard — 重置卡片状态
// 【功能】将所有卡片控件恢复到初始隐藏状态，清除当前题目相关变量
//         为展示下一张卡片做准备
// ============================================================================
void PageEbbinghaus::resetCard()
{
    m_answered = false;        // 未作答
    m_fallback = false;        // 非回退模式
    m_lastRemembered = false;  // 上次结果重置
    m_curAnswer = -1;          // 当前正确答案索引
    m_curOptions.clear();      // 清空选项列表
    m_curQuestion.clear();     // 清空题目
    m_curExplanation.clear();  // 清空解析
    m_curExample.clear();      // 清空例句

    // 隐藏仅在有题目/有结果时才显示的控件
    m_meaningLabel->setVisible(false);   // 释义（手动模式才显示）
    m_questionLabel->setVisible(false);  // 题目文本
    m_explainLabel->setVisible(false);   // 解析
    m_nextBtn->setVisible(false);        // 下一张
    m_rememberedBtn->setVisible(false);  // 记住了（手动模式）
    m_forgotBtn->setVisible(false);      // 没记住（手动模式）

    // 重置选项按钮
    for (auto *b : m_optionBtns) {
        b->setVisible(false);
        b->setEnabled(true);
        b->setStyleSheet(kOptionBtn);    // 恢复默认样式
    }

    // 重置 AI 出题按钮
    m_generateBtn->setEnabled(true);
    m_generateBtn->setVisible(true);
    m_generateBtn->setText("🤖 AI 出语法题");
    m_statusLabel->clear();              // 清空状态提示
}

// ============================================================================
// showCurrent — 显示当前卡片
// 【功能】渲染当前索引 m_idx 对应的单词卡片：
//        单词、音标、进度（第 X/Y 张）、记忆箱等级
//        如果队列为空，显示"复习完成"提示
// ============================================================================
void PageEbbinghaus::showCurrent()
{
    resetCard();  // 先重置所有状态

    // 队列遍历完毕
    if (m_idx < 0 || m_idx >= m_queue.size()) {
        m_wordLabel->clear();
        m_phoneticLabel->clear();
        m_statusLabel->setText("🎉 本轮复习完成，休息一下吧！");
        m_generateBtn->setVisible(false);  // 隐藏出题按钮
        return;
    }

    QVariantMap m = m_queue[m_idx];
    m_wordLabel->setText(m["word"].toString());            // 显示英文单词
    m_phoneticLabel->setText(m["phonetic"].toString());    // 显示音标
    // 状态提示：第几张 / 共几张  · 记忆箱等级
    m_statusLabel->setText(QString("第 %1 / %2 张　·　记忆箱 L%3")
                               .arg(m_idx + 1).arg(m_queue.size()).arg(m["box"].toInt()));
    m_generateBtn->setVisible(true);                       // 显示 AI 出题按钮
}

// ============================================================================
// onGenerateClicked — "AI 出语法题"按钮点击
// 【功能】调用 AIService::generateQuiz 异步请求 DeepSeek API 生成语法选择题
// 【核心逻辑】
//   1. 检查队列边界
//   2. 禁用出题按钮，显示"AI 正在出题…"
//   3. 从 QSettings 实时读取 API Key（解决构造函数传入时可能为空的时序问题）
//   4. 异步调用 AI 服务，结果通过 quizReady 信号返回
// ============================================================================
void PageEbbinghaus::onGenerateClicked()
{
    if (m_idx < 0 || m_idx >= m_queue.size()) return;
    QVariantMap m = m_queue[m_idx];
    m_generateBtn->setEnabled(false);                // 禁用按钮防止重复点击
    m_statusLabel->setText("🤖 AI 正在出题…");

    // 读取最新 API Key：构造时传入的 m_apiKey 可能还是空的，
    // 因此实时从 QSettings 读取；读到了就缓存起来供后续卡片复用
    QString key = m_apiKey;
    if (key.isEmpty()) {
        QSettings settings("EnglishVocabularyHelper", "xiaoxueqi791");
        key = settings.value("deepseek/apiKey").toString().trimmed();
        m_apiKey = key;                               // 缓存到成员变量
    }
    // 调用 AI 服务生成题目（异步，结果通过信号返回）
    m_ai->generateQuiz(m["word"].toString(), m["meaning"].toString(), key);
}

// ============================================================================
// onQuizReady — AI 题目生成成功回调
// 【功能】接收 AIService 返回的题目数据，保存到成员变量并展示
// 【参数】
//   question     — 题目文本
//   options      — 4 个选项的字符串列表
//   answerIndex  — 正确答案的索引（0~3）
//   explanation  — 答案解析
//   example      — 例句
// ============================================================================
void PageEbbinghaus::onQuizReady(const QString &question, const QStringList &options,
                                 int answerIndex, const QString &explanation,
                                 const QString &example)
{
    m_curQuestion = question;
    m_curOptions = options;
    m_curAnswer = answerIndex;
    m_curExplanation = explanation;
    m_curExample = example;
    showQuiz();  // 渲染题目和选项
}

// ============================================================================
// showQuiz — 展示 AI 语法题
// 【功能】将当前题目、4 个选项渲染到 UI 上，隐藏非相关控件
//         选项按钮显示为 "A. xxx"、"B. xxx" 等格式
// ============================================================================
void PageEbbinghaus::showQuiz()
{
    m_questionLabel->setText(m_curQuestion);         // 显示题目
    m_questionLabel->setVisible(true);

    // 设置 4 个选项按钮的文本和可见性
    for (int i = 0; i < m_optionBtns.size(); ++i) {
        if (i < m_curOptions.size()) {
            m_optionBtns[i]->setText(QString("%1. %2").arg(QChar('A' + i)).arg(m_curOptions[i]));
            m_optionBtns[i]->setVisible(true);
            m_optionBtns[i]->setEnabled(true);
            m_optionBtns[i]->setStyleSheet(kOptionBtn);  // 默认白色样式
        } else {
            m_optionBtns[i]->setVisible(false);           // 选项不足 4 个时隐藏多余的
        }
    }

    m_explainLabel->setVisible(false);   // 隐藏解析
    m_nextBtn->setVisible(false);        // 隐藏下一张按钮
    m_generateBtn->setVisible(false);    // 隐藏出题按钮
    m_answered = false;                  // 标记为未作答状态
    m_statusLabel->clear();
}

// ============================================================================
// onOptionClicked — 用户点击选项按钮
// 【功能】判断用户选择是否正确，更新按钮样式（正确绿色/错误红色），
//         展示答题结果解析
// 【参数】index — 被点击选项的索引（0~3）
// 【核心逻辑】
//   1. 防止重复作答（m_answered 标记）
//   2. 所有按钮禁用，正确答案按钮变绿，用户选择的（若错误）变红
//   3. 调用 showResult 展示详细的解析文案
// ============================================================================
void PageEbbinghaus::onOptionClicked(int index)
{
    if (m_answered) return;  // 已作答，忽略后续点击
    m_answered = true;
    m_lastRemembered = (index == m_curAnswer);  // 记录对错结果

    // 设置选项按钮样式：正确答案绿色，错误选择红色，其他保持禁用
    for (int i = 0; i < m_optionBtns.size(); ++i) {
        m_optionBtns[i]->setEnabled(false);            // 全部禁用
        if (i == m_curAnswer)
            m_optionBtns[i]->setStyleSheet(kOptionCorrect);   // 正确答案：绿色
        else if (i == index)
            m_optionBtns[i]->setStyleSheet(kOptionWrong);     // 用户选错：红色
    }
    showResult(m_lastRemembered);  // 展示解析
}

// ============================================================================
// onAiError — AI 服务调用失败回调
// 【功能】当 AI API 因无 Key、网络错误、解析失败等原因不可用时，
//         自动回退到手动回忆模式，显示单词释义由用户自行判断
// 【参数】message — AI 错误信息（展示给用户）
// ============================================================================
void PageEbbinghaus::onAiError(const QString &message)
{
    showFallback(message);  // 任何 AI 失败都退化为手动回忆模式
}

// ============================================================================
// showFallback — 切换到手动回忆模式
// 【功能】当 AI 不可用时，显示单词释义，让用户凭印象点击"记得/忘记"
// 【参数】reason — 回退原因（如 "API Key 未配置" 或网络错误信息）
// 【核心逻辑】
//   1. 显示单词释义（m_meaningLabel）
//   2. 隐藏 AI 相关控件（出题按钮、题目、选项）
//   3. 显示手动判断按钮（"记住了"/"没记住"）
//   4. 状态栏提示回退原因
// ============================================================================
void PageEbbinghaus::showFallback(const QString &reason)
{
    m_fallback = true;
    m_answered = true;
    m_lastRemembered = false;
    if (m_idx >= 0 && m_idx < m_queue.size())
        m_meaningLabel->setText("释义：" + m_queue[m_idx]["meaning"].toString());
    m_meaningLabel->setVisible(true);        // 显示释义
    m_generateBtn->setVisible(false);        // 隐藏 AI 出题按钮
    m_questionLabel->setVisible(false);      // 隐藏题目
    for (auto *b : m_optionBtns) b->setVisible(false); // 隐藏选项
    m_explainLabel->setVisible(false);       // 隐藏解析
    m_statusLabel->setText(reason + "（已切换为手动回忆模式：凭印象判断是否记住）");
    m_rememberedBtn->setVisible(true);       // 显示"记住了"
    m_forgotBtn->setVisible(true);           // 显示"没记住"
}

// ============================================================================
// showResult — 展示答题/回忆结果
// 【功能】显示答题结果解析（答对鼓励 / 答错强化），以及 AI 提供的例句
// 【参数】remembered — true: 答对; false: 答错
// ============================================================================
void PageEbbinghaus::showResult(bool remembered)
{
    QString html = QString("<p style='margin:0 0 6px'><b>%1</b></p><p style='margin:0'>%2</p>")
        .arg(remembered ? "✅ 答对了，继续保持！" : "❌ 答错了，强化一下记忆")
        .arg(m_curExplanation.toHtmlEscaped());
    if (!m_curExample.isEmpty())
        html += QString("<p style='margin:8px 0 0'><b>例句：</b>%1</p>").arg(m_curExample.toHtmlEscaped());
    m_explainLabel->setText(html);           // 设置富文本解析
    m_explainLabel->setVisible(true);        // 显示解析区域
    m_nextBtn->setVisible(true);             // 显示"下一张"按钮
}

// ============================================================================
// onNextClicked — "下一张"按钮点击（AI 模式）
// 【功能】将当前卡片结果写入数据库，索引 +1，刷新统计并展示下一张卡片
// 【核心逻辑】
//   1. applyResult 根据对错更新记忆箱等级和下次复习时间
//   2. m_idx++ 移到下一张
//   3. updateStats 更新顶部统计数字
//   4. showCurrent 渲染下一张卡片
// ============================================================================
void PageEbbinghaus::onNextClicked()
{
    applyResult(m_lastRemembered);  // 写入对错结果到数据库
    m_idx++;                         // 下一张
    updateStats();                   // 刷新统计
    showCurrent();                   // 显示下一张
}

// ============================================================================
// onRememberedClicked — "我记得了"按钮点击（手动模式）
// 【功能】手动模式下用户认为记住了，写入正确结果，移到下一张
// ============================================================================
void PageEbbinghaus::onRememberedClicked()
{
    applyResult(true);  // 记为答对
    m_idx++;
    updateStats();
    showCurrent();
}

// ============================================================================
// onForgotClicked — "没记住"按钮点击（手动模式）
// 【功能】手动模式下用户认为没记住，写入错误结果，移到下一张
// ============================================================================
void PageEbbinghaus::onForgotClicked()
{
    applyResult(false); // 记为答错
    m_idx++;
    updateStats();
    showCurrent();
}

// ===================== 艾宾浩斯核心：根据对错更新记忆箱 =====================

// ============================================================================
// applyResult — 艾宾浩斯核心算法：根据对错更新记忆箱等级
// 【功能】读取当前单词的 box 等级，根据对错计算新等级和下次复习时间
// 【参数】remembered — true: 答对/记住; false: 答错/忘记
// 【核心逻辑】
//   答对：
//     box + 1（升级），若 newBox > 6 则标记为 kMasteredBox(99) 已掌握
//     下次复习时间 = now + kIntervalsSec[newBox]
//   答错：
//     box 归零（0），下次复习时间 = now + 20 分钟
//   写入数据库：UPDATE review_schedule SET box, last_review, next_review, review_count+1
// ============================================================================
void PageEbbinghaus::applyResult(bool remembered)
{
    if (m_idx < 0 || m_idx >= m_queue.size()) return;
    int wordId = m_queue[m_idx]["word_id"].toInt();
    qint64 now = QDateTime::currentSecsSinceEpoch();

    // 读取当前记忆箱等级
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
        // ===== 答对：升级记忆箱 =====
        newBox = box + 1;
        if (newBox > 6) {
            // box 超过 6 级 → 已掌握（box=99），但仍需 30 天后巩固
            newBox = kMasteredBox;
            nextReview = now + kIntervalsSec[7];  // 30 天后再巩固一次
        } else {
            nextReview = now + kIntervalsSec[newBox]; // 按对应间隔计算
        }
    } else {
        // ===== 答错：记忆箱归零，20 分钟后重来 =====
        newBox = 0;
        nextReview = now + kIntervalsSec[0];     // 20 分钟
    }

    // 写入数据库
    QSqlQuery up;
    up.prepare("UPDATE review_schedule SET box = ?, last_review = ?, next_review = ?, "
               "review_count = review_count + 1 "
               "WHERE user_id = ? AND word_id = ?");
    up.addBindValue(newBox);
    up.addBindValue(now);         // last_review = 当前时间
    up.addBindValue(nextReview);  // 下次复习时间戳
    up.addBindValue(m_userId);
    up.addBindValue(wordId);
    if (!up.exec())
        qDebug() << "applyResult 失败：" << up.lastError().text();
}
