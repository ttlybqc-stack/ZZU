// ============================================================================
// 文件名：page_ebbinghaus.h
// 功能概述：艾宾浩斯遗忘曲线复习页面头文件 —— 基于记忆箱等级系统管理
//          单词复习计划。核心设计：
//          1. 维护 review_schedule 表（记忆箱等级 box / 下次复习日期 next_review）
//          2. 集成 AIService 生成 AI 语法测验题（DeepSeek API）
//          3. API 不可用时自动回退到手动"记得/忘记"判断模式
//          4. 答对→升级记忆箱，答错→归零，按艾宾浩斯间隔计算下次复习时间
// ============================================================================

#ifndef PAGE_EBBINGHAUS_H
#define PAGE_EBBINGHAUS_H

#include <QWidget>
#include <QVariantMap>
#include <QList>

class AIService;       // 前向声明 AI 服务类
class QLabel;
class QPushButton;
class QButtonGroup;

// PageEbbinghaus 类 —— 艾宾浩斯遗忘曲线 + AI 语法测试题 复习页
// 设计：
//   1. 复习计划表 review_schedule 记录每个单词的记忆箱等级(box)与下次复习时间
//   2. 打开页面时，把"已学会"的单词(is_known=1)纳入计划，并取出所有到期单词
//   3. 每张卡片先显示单词，点击"AI 出语法题"调用 DeepSeek 生成语法选择题
//   4. 用户作答后按对错更新 box（对→升级，错→归零），并写入下次复习时间
//   5. 无 API Key / 网络失败时，自动退化为"手动回忆"模式，功能始终可用
class PageEbbinghaus : public QWidget
{
    Q_OBJECT
public:
    // 构造函数：传入用户 ID 和 API Key，初始化 UI 和 AIService
    // @param userId 当前登录用户主键
    // @param apiKey DeepSeek / OpenAI API 密钥
    // @param parent 父级 Widget
    explicit PageEbbinghaus(int userId, const QString &apiKey, QWidget *parent = nullptr);

    // 刷新整页：播种新单词 → 加载到期队列 → 展示第一张卡片
    void refresh();

private slots:
    // "AI 出语法题"按钮点击：异步调用 AIService 生成题目
    void onGenerateClicked();

    // AI 题目生成成功回调：接收题目数据并展示
    // @param question     题目文本
    // @param options      4 个选项
    // @param answerIndex  正确答案索引
    // @param explanation  解析文本
    // @param example      例句
    void onQuizReady(const QString &question, const QStringList &options, int answerIndex,
                     const QString &explanation, const QString &example);

    // AI 服务错误回调：切换到手动回忆模式
    // @param message 错误描述信息
    void onAiError(const QString &message);

    // 选项按钮点击：判断对错并展示结果
    // @param index 被点击选项索引（0~3）
    void onOptionClicked(int index);

    // "下一张"按钮点击：保存当前结果，切换到下一张卡片（AI 模式）
    void onNextClicked();

    // "我记得了"按钮点击：手动模式下写入正确结果并切换（手动模式）
    void onRememberedClicked();

    // "没记住"按钮点击：手动模式下写入错误结果并切换（手动模式）
    void onForgotClicked();

private:
    // ---- UI 构建 ----
    void setupUi();                       // 纯代码构建完整卡片 UI

    // ---- 复习计划管理 ----
    void seedIfNeeded();                  // 播种：将已学单词纳入 review_schedule
    void seedFallback();                  // 兜底：队列为空时从未学单词中随机取一批
    void loadDueQueue();                  // 加载到期复习队列到 m_queue

    // ---- 卡片状态机 ----
    void showCurrent();                   // 展示当前卡片（单词+进度+记忆箱等级）
    void showQuiz();                      // 展示 AI 语法题目和选项
    void showFallback(const QString &reason); // 回退到手动回忆模式
    void showResult(bool remembered);     // 展示答题结果和解析
    void applyResult(bool remembered);    // 艾宾浩斯核心：根据对错更新记忆箱等级
    void updateStats();                   // 更新顶部统计标签（已学/待巩固/已掌握）
    void resetCard();                     // 重置卡片 UI 状态

    // ---- 成员变量 ----
    int m_userId;                         // 当前用户 ID
    QString m_apiKey;                     // AI API 密钥（可运行时从 QSettings 更新）
    AIService *m_ai;                      // AI 服务对象（DeepSeek API 异步调用）

    QList<QVariantMap> m_queue;           // 到期复习队列（word_id, word, meaning, phonetic, box）
    int m_idx = -1;                       // 当前卡片在队列中的索引

    // ---- 当前题目状态 ----
    QString m_curQuestion;                // 当前题目文本
    QStringList m_curOptions;             // 当前选项列表（4 个）
    int m_curAnswer = -1;                 // 正确答案索引（0~3）
    QString m_curExplanation;             // 答案解析
    QString m_curExample;                 // 例句
    bool m_answered = false;              // 是否已作答（防止重复点击）
    bool m_fallback = false;              // 是否处于手动回忆回退模式
    bool m_lastRemembered = false;        // 上一张卡片的对错结果

    // ---- UI 组件（纯代码创建） ----
    QLabel *m_statsLabel;                 // 顶部统计条（已学/待巩固/已掌握）
    QLabel *m_wordLabel;                  // 英文单词大字显示
    QLabel *m_phoneticLabel;              // 音标显示
    QLabel *m_meaningLabel;               // 中文释义（仅在手动模式可见）
    QPushButton *m_generateBtn;           // "AI 出语法题"按钮
    QLabel *m_statusLabel;                // 状态提示（进度/记忆箱等级/错误信息）
    QLabel *m_questionLabel;              // 题目文本标签
    QList<QPushButton*> m_optionBtns;     // 4 个选项按钮列表
    QButtonGroup *m_optionGroup;          // 选项按钮组（互斥选中管理）
    QLabel *m_explainLabel;               // 解析/例句标签（富文本）
    QPushButton *m_nextBtn;               // "下一张"按钮
    QPushButton *m_rememberedBtn;         // "我记得了"按钮（手动模式用）
    QPushButton *m_forgotBtn;             // "没记住"按钮（手动模式用）
};

#endif // PAGE_EBBINGHAUS_H
