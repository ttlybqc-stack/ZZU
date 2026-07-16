#ifndef PAGE_EBBINGHAUS_H
#define PAGE_EBBINGHAUS_H

#include <QWidget>
#include <QVariantMap>
#include <QList>

class AIService;
class QLabel;
class QPushButton;
class QButtonGroup;

// PageEbbinghaus — 艾宾浩斯遗忘曲线 + AI 语法测试题 复习页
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
    explicit PageEbbinghaus(int userId, const QString &apiKey, QWidget *parent = nullptr);
    void refresh();

private slots:
    void onGenerateClicked();
    void onQuizReady(const QString &question, const QStringList &options, int answerIndex,
                     const QString &explanation, const QString &example);
    void onAiError(const QString &message);
    void onOptionClicked(int index);
    void onNextClicked();
    void onRememberedClicked();
    void onForgotClicked();

private:
    void setupUi();
    void seedIfNeeded();
    void loadDueQueue();
    void showCurrent();
    void showQuiz();
    void showFallback(const QString &reason);
    void showResult(bool remembered);
    void applyResult(bool remembered);
    void updateStats();
    void resetCard();

    int m_userId;
    QString m_apiKey;
    AIService *m_ai;

    QList<QVariantMap> m_queue;
    int m_idx = -1;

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
    QLabel *m_wordLabel;
    QLabel *m_phoneticLabel;
    QLabel *m_meaningLabel;
    QPushButton *m_generateBtn;
    QLabel *m_statusLabel;
    QLabel *m_questionLabel;
    QList<QPushButton*> m_optionBtns;
    QButtonGroup *m_optionGroup;
    QLabel *m_explainLabel;
    QPushButton *m_nextBtn;
    QPushButton *m_rememberedBtn;
    QPushButton *m_forgotBtn;
};

#endif // PAGE_EBBINGHAUS_H
