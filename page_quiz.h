#ifndef PAGE_QUIZ_H
#define PAGE_QUIZ_H

#include <QWidget>
#include <QTimer>
#include <QVector>
#include <QStringList>
#include <QPushButton>
#include "databasemanager.h"

class QStackedWidget;
class QLabel;
class QPushButton;
class QProgressBar;
class QComboBox;
class QComboBox;
class QLineEdit;
class QTableWidget;
class CircularProgress;
class FlowLayout;
namespace Ui { class PageQuiz; }

// PageQuiz — 单词测试页面
// 功能：
//   1. 选择题（四选一）：显示英文，选中文释义
//   2. 拼写题：显示中文，输入英文拼写
//   3. 每轮 10 题，优先出用户不认识或未学习的单词
//   4. 实时反馈、连击计数、每题限时计时
//   5. 结果页统计 + 环状正确率图 + 交互式错题回顾
//   6. 键盘快捷键支持：A/B/C/D 选择（选择题），Enter 确认/下一题
class PageQuiz : public QWidget
{
    Q_OBJECT

public:
    explicit PageQuiz(int userId, QWidget *parent = nullptr);

    // 当切换到测试页面时调用，刷新数据
    void refresh();

    ~PageQuiz();

protected:
    void keyPressEvent(QKeyEvent *event) override;

private slots:
    // 开始界面
    void onStartClicked();

    // 答题界面
    void onOptionClicked(int index);
    void onConfirmClicked();
    void onSkipClicked();
    void onNextClicked();

    // 结束测试
    void onEndTestClicked();

    // 拼写题确认
    void onSubmitClicked();

    // 结果界面
    void onViewMistakesClicked();
    void onRetryClicked();
    void onHomeClicked();
    void onMistakeCellClicked(int row, int column);

    // 计时器
    void onTimerTick();

private:
    // 初始化 UI
    void setupUI();

    // 加载题目
    void loadQuestions();

    // 显示当前题目
    void showQuestion(int index);

    // 选择题/拼写题具体显示
    void showChoiceQuestion(int index);
    void showSpellingQuestion(int index);

    // 显示反馈
    void showFeedback(bool correct, const QString &detailText);

    // 完成测试
    void finishQuiz();

    // 更新连击显示
    void updateStreakLabel();

    // 开始计时（每题）
    void startTimer();
    void stopTimer();

    // ===== 页面组件 =====
    Ui::PageQuiz *ui;
    QStackedWidget *m_stackedWidget;

    // 开始页
    QComboBox *m_modeCombo;
    QPushButton *m_startBtn;

    // 答题页
    QLabel *m_quizTypeLabel;
    QProgressBar *m_progressBar;
    QLabel *m_progressLabel;
    QLabel *m_streakLabel;
    QProgressBar *m_timerBar;

    QLabel *m_wordLabel;
    QLabel *m_phoneticLabel;
    QLabel *m_tagLabel;

    // 选择题区域
    QWidget *m_choiceArea;
    QPushButton *m_optBtns[4];

    // 拼写题区域
    QWidget *m_spellingArea;
    QLineEdit *m_spellingInput;

    // 反馈区
    QWidget *m_feedbackArea;
    QLabel *m_feedbackLabel;

    // 底部按钮
    QPushButton *m_skipBtn;
    QPushButton *m_actionBtn;
    QPushButton *m_nextBtn;

    // 结束测试按钮
    QPushButton *m_endTestBtn;

    // 结果页
    CircularProgress *m_circularProgress;
    QLabel *m_resultTitleLabel;
    QLabel *m_resultEmojiLabel;
    QLabel *m_scoreValueLabel;
    QLabel *m_timeValueLabel;
    QTableWidget *m_mistakeTable;
    QLabel *m_mistakeTitleLabel;
    QPushButton *m_viewMistakesBtn;
    QPushButton *m_retryBtn;
    QPushButton *m_homeBtn;

    // ===== 数据成员 =====
    int m_userId;
    int m_currentIndex = 0;          // 当前题号（0-9）
    int m_correctCount = 0;          // 答对题数
    int m_streakCount = 0;           // 当前连击数
    int m_maxStreak = 0;             // 本轮最大连击数
    int m_totalQuestions = 10;       // 总题数
    int m_quizMode = 0;              // 0=选择题, 1=拼写题

    QVector<Word> m_questions;       // 题目列表
    QVector<Word> m_wrongWords;      // 错题列表
    QVector<QString> m_choiceOptions[10];  // 每道题的四个选项
    QVector<int> m_correctOption[10];      // 每道题正确选项索引

    bool m_isAnswered = false;       // 当前题目是否已作答
    bool m_isChoice = true;          // 当前是否为选择题模式
    int m_selectedOption = -1;       // 当前选中选项索引
    int m_correctOptIndex = -1;      // 当前题目的正确选项索引

    // 计时相关
    QTimer *m_timer = nullptr;
    int m_timeRemaining = 0;         // 剩余秒数
    int m_timerSeconds = 15;         // 每题限时 15 秒
    int m_totalElapsedSeconds = 0;   // 本轮总用时

    // ===== 词库选择 =====
    QWidget *m_tagCard = nullptr;
    QVector<QPushButton*> m_tagBtns;
    QStringList m_selectedTags;        // 当前选中的词库标签
    void syncSelectedTags();

    // 获取 API Key（用于 WordDetailDialog）
    QString m_apiKey;
};

#endif // PAGE_QUIZ_H
