#ifndef PAGE_EBBINGHAUS_H
#define PAGE_EBBINGHAUS_H

#include <QWidget>
#include <QVariantMap>
#include <QList>
#include <QHash>
#include <QStringList>

class AIService;
class QLabel;
class QPushButton;
class QButtonGroup;
class QStackedWidget;
class QScrollArea;

// 单个单词的语法题缓存
struct QuizItem {
    bool requested = false;     // 是否已发起请求
    bool ready = false;         // 是否已就绪（成功或降级）
    bool fallback = false;      // 是否降级为手动回忆
    QString fallbackReason;     // 降级原因
    QString question;
    QStringList options;
    int answerIndex = -1;
    QString explanation;
    QString example;
};

// 艾宾浩斯遗忘曲线绘制控件：概念曲线（无复习灰虚线 + 按间隔复习橙实线）
// + 当前单词在曲线上的位置标记（随记忆箱 box 左右移动，升级后间隔变长→右移）
class ForgettingCurveWidget : public QWidget
{
    Q_OBJECT
public:
    explicit ForgettingCurveWidget(QWidget *parent = nullptr);
    // box<0 隐藏标记；>=7 视为已掌握。nextReview 为该单词下次复习时间戳(秒)，
    // 传入后标记文案用"真实剩余时间"，到期/逾期显示"现在该巩固"；<0 时退回按档位间隔估算。
    void setCurrentBox(int box, qint64 nextReview = -1);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    int m_currentBox = -1;
    bool m_mastered = false;
    qint64 m_nextReview = -1;
};

// PageEbbinghaus — 艾宾浩斯遗忘曲线 + AI 语法测试题 复习页
// 设计：
//   1. 复习计划表 review_schedule 记录每个单词的记忆箱等级(box)与下次复习时间
//   2. 打开页面时，把"已学会"的单词(is_known=1)纳入计划，并取出所有到期单词
//   3. 进入复习即自动为这些单词确定语法题（程序运行时请求 DeepSeek 并缓存），无需手动点按钮
//   4. 用户作答后按对错更新 box（对→升级，错→归零），并写入下次复习时间
//   5. 无 API Key / 网络失败时，对应单词自动退化为"手动回忆"模式，功能始终可用
class PageEbbinghaus : public QWidget
{
    Q_OBJECT
public:
    explicit PageEbbinghaus(int userId, const QString &apiKey, QWidget *parent = nullptr);
    void refresh();

private slots:
    void onQuizReady(const QString &question, const QStringList &options, int answerIndex,
                     const QString &explanation, const QString &example);
    void onAiError(const QString &message);
    void onOptionClicked(int index);
    void onNextClicked();
    void onRememberedClicked();
    void onForgotClicked();
    void onStartReviewClicked();   // 列表模式：开始巩固（复习所有到期单词）
    void onBackToList();           // 复习模式：返回列表

private:
    void setupUi();
    void seedIfNeeded();
    void loadDueQueue();
    void showCurrent();
    void showQuiz();
    void showResult(bool remembered);
    void applyResult(bool remembered);
    void updateStats();
    void resetCard();

    // 列表模式：已知单词清单 + 选中词曲线/倒计时
    void loadWordList();          // 加载该用户所有已知单词（按下次复习时间排序）
    void buildList();             // 重建已知单词列表控件
    void selectWord(int index);   // 选中某词，刷新顶部曲线与倒计时
    void updateStartButton();     // 更新"开始巩固"文案与可用状态

    // 自动出题管线：进入复习时为所有到期单词请求并缓存语法题
    void ensureQuizGeneratedAll();
    void pumpGeneration();
    void displayQuiz(const QuizItem &q);
    void displayFallback(const QuizItem &q);

    int m_userId;
    QString m_apiKey;
    AIService *m_ai;

    QList<QVariantMap> m_queue;
    int m_idx = -1;

    // 语法题缓存（key = word_id）与生成队列
    QHash<int, QuizItem> m_quizCache;
    QList<int> m_genQueue;       // 待请求的 word_id
    bool m_genInFlight = false;  // 是否有请求在途
    int m_pendingWordId = -1;    // 当前在途请求对应的 word_id

    // 当前题目状态
    QString m_curQuestion;
    QStringList m_curOptions;
    int m_curAnswer = -1;
    QString m_curExplanation;
    QString m_curExample;
    bool m_answered = false;
    bool m_fallback = false;
    bool m_lastRemembered = false;

    // UI 组件
    QLabel *m_statsLabel;
    ForgettingCurveWidget *m_curve;
    QLabel *m_wordLabel;
    QLabel *m_phoneticLabel;
    QLabel *m_meaningLabel;
    QLabel *m_statusLabel;
    QLabel *m_questionLabel;
    QList<QPushButton*> m_optionBtns;
    QButtonGroup *m_optionGroup;
    QLabel *m_explainLabel;
    QPushButton *m_nextBtn;
    QPushButton *m_rememberedBtn;
    QPushButton *m_forgotBtn;

    // 列表模式组件
    QStackedWidget *m_stack = nullptr;
    QWidget *m_listPage = nullptr;
    QWidget *m_reviewPage = nullptr;
    QScrollArea *m_listScroll = nullptr;
    QWidget *m_listContainer = nullptr;
    ForgettingCurveWidget *m_listCurve = nullptr;
    QLabel *m_listWordLabel = nullptr;
    QLabel *m_countdownLabel = nullptr;
    QPushButton *m_startBtn = nullptr;
    QPushButton *m_backBtn = nullptr;
    QList<QPushButton*> m_listButtons;
    QList<QVariantMap> m_wordList;
    int m_selectedIndex = -1;
};

#endif // PAGE_EBBINGHAUS_H
