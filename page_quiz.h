// ===================================================================
// page_quiz.h — 单词测试页头文件
// 功能概述：
//   1. 选择题模式（四选一）：显示英文单词，从 4 个中文释义中选择正确项
//   2. 拼写题模式：显示中文释义，用户输入英文拼写
//   3. 每轮 10 题，优先出用户不认识或未学习的单词
//   4. QTimer 实现每题 15 秒倒计时，超时自动判错
//   5. 实时反馈（正确/错误高亮）、连击计数（streak）、进度条
//   6. 结果页：CircularProgress 环形正确率图、得分/用时展示、成就评价
//   7. 交互式错题回顾（点击错题行可打开 WordDetailDialog）
//   8. 键盘快捷键：A/B/C/D 选择（选择题），Enter 确认/下一题，S/Esc 跳过
//   9. 词库标签筛选（多选），支持按词库范围出题
// ===================================================================
#ifndef PAGE_QUIZ_H
#define PAGE_QUIZ_H

#include <QWidget>
#include <QTimer>
#include <QVector>
#include <QStringList>
#include <QPushButton>
#include "databasemanager.h"

// 前向声明
class QStackedWidget;
class QLabel;
class QPushButton;
class QProgressBar;
class QComboBox;
class QLineEdit;
class QTableWidget;
class CircularProgress;
class FlowLayout;
namespace Ui { class PageQuiz; }

class PageQuiz : public QWidget
{
    Q_OBJECT

public:
    // 构造函数
    // @param userId  当前登录用户 ID
    // @param parent  父窗口
    explicit PageQuiz(int userId, QWidget *parent = nullptr);

    // 当从其他页面切换到测试页时调用，刷新状态
    // 如果测试正在进行中则保持进度；否则回到开始页
    void refresh();

    ~PageQuiz();

protected:
    // 键盘事件处理，实现 A/B/C/D 快捷键、Enter 确认等
    void keyPressEvent(QKeyEvent *event) override;

private slots:
    // ===== 开始页 =====
    void onStartClicked();       // 点击「开始测试」→ 加载题目、进入答题页

    // ===== 答题页交互 =====
    void onOptionClicked(int index);  // 选择题选项点击（0=A, 1=B, 2=C, 3=D）
    void onConfirmClicked();          // 选择题「确认答案」
    void onSkipClicked();             // 跳过当前题（视同答错）
    void onNextClicked();             // 点击「下一题」
    void onSubmitClicked();           // 拼写题「提交答案」

    // ===== 结束测试 =====
    void onEndTestClicked();          // 点击「结束测试」→ 确认后回到开始页

    // ===== 结果页 =====
    void onViewMistakesClicked();     // 展开/收起错题回顾区
    void onRetryClicked();            // 再来一次
    void onHomeClicked();             // 回到开始页
    void onMistakeCellClicked(int row, int column);  // 错题表格行点击 → 打开详情

    // ===== 计时器 =====
    void onTimerTick();               // 每秒触发，更新倒计时进度条

private:
    // ===== UI 初始化 =====
    void setupUI();                                    // 收集所有 UI 子控件指针、配置阴影、词库选择卡等

    // ===== 题目管理 =====
    void loadQuestions();                              // 加载题目：优先级 → 不认识词 > 随机补足，支持词库标签过滤
    void showQuestion(int index);                      // 显示第 index 题（通用入口，根据 m_isChoice 分发）
    void showChoiceQuestion(int index);                // 渲染选择题（生成 4 个选项并打乱）
    void showSpellingQuestion(int index);              // 渲染拼写题（清空输入框、设置焦点）

    // ===== 反馈与状态 =====
    void showFeedback(bool correct, const QString &detailText);  // 显示答题反馈（正确/错误颜色）
    void updateStreakLabel();                           // 根据当前连击数更新连击标签样式和文字
    void finishQuiz();                                  // 完成测试 → 计算结果、渲染结果页（环形图等）

    // ===== 计时器 =====
    void startTimer();   // 启动每题 15 秒倒计时
    void stopTimer();    // 停止倒计时

    // ===== 词库标签选择 =====
    void syncSelectedTags();  // 将词库标签按钮的选中状态同步到 m_selectedTags

    // ==================== 页面 UI 组件 ====================
    Ui::PageQuiz *ui;                    // Qt Designer 生成的 UI 对象
    QStackedWidget *m_stackedWidget;     // 页面容器（0=开始页, 1=答题页, 2=结果页）

    // 开始页组件
    QComboBox *m_modeCombo;              // 题型下拉框（选择题/拼写题）
    QPushButton *m_startBtn;             // 「开始测试」按钮

    // 答题页头部
    QLabel *m_quizTypeLabel;             // 题型标签（📝 选择题 / ✏️ 拼写题）
    QProgressBar *m_progressBar;         // 题目进度条（x/10）
    QLabel *m_progressLabel;             // 进度文字（如 "3/10"）
    QLabel *m_streakLabel;               // 连击标签（💪 x3 / 🔥 连击 x5 / 🔥🔥 超级连击 x8）
    QProgressBar *m_timerBar;            // 倒计时进度条（蓝→红渐变）

    // 单词卡片
    QLabel *m_wordLabel;                 // 单词/释义显示（选择题显示英文，拼写题显示中文）
    QLabel *m_phoneticLabel;             // 音标/提示文字
    QLabel *m_tagLabel;                  // 单词等级标签

    // 选择题区域
    QWidget *m_choiceArea;               // 选择题容器 Widget
    QPushButton *m_optBtns[4];           // 四个选项按钮（A/B/C/D）

    // 拼写题区域
    QWidget *m_spellingArea;             // 拼写题容器 Widget
    QLineEdit *m_spellingInput;          // 拼写输入框

    // 反馈区
    QWidget *m_feedbackArea;             // 反馈容器 Widget
    QLabel *m_feedbackLabel;             // 反馈文字（✅/❌ + 详细说明）

    // 底部按钮栏
    QPushButton *m_skipBtn;              // 「跳过」按钮
    QPushButton *m_actionBtn;            // 「确认答案」/「提交答案」按钮（根据题型变化）
    QPushButton *m_nextBtn;              // 「下一题 →」/「查看结果 →」按钮
    QPushButton *m_endTestBtn;           // 「结束测试」按钮（红色，左上角）

    // 结果页组件
    CircularProgress *m_circularProgress;  // 环形进度图（显示正确率百分比）
    QLabel *m_resultTitleLabel;            // 结果页标题（太棒了！/ 还需努力 等）
    QLabel *m_resultEmojiLabel;            // 结果页表情（🏆/🌟/💪 等）
    QLabel *m_scoreValueLabel;             // 正确题数显示（如 "8/10"）
    QLabel *m_timeValueLabel;              // 总用时显示（如 "1m 30s"）
    QTableWidget *m_mistakeTable;          // 错题回顾表格（单词/释义/等级）
    QLabel *m_mistakeTitleLabel;           // 错题区标题
    QPushButton *m_viewMistakesBtn;        // 「查看错题」按钮
    QPushButton *m_retryBtn;               // 「再来一次」按钮
    QPushButton *m_homeBtn;                // 「返回首页」按钮

    // ==================== 数据成员 ====================
    int m_userId;                                  // 当前用户 ID
    int m_currentIndex = 0;                        // 当前题号索引（0 ~ m_totalQuestions-1）
    int m_correctCount = 0;                        // 答对题数
    int m_streakCount = 0;                         // 当前连击数（答错/跳过归零）
    int m_maxStreak = 0;                           // 本轮历史最大连击数
    int m_totalQuestions = 10;                     // 每轮总题数
    int m_quizMode = 0;                            // 测试模式：0=选择题, 1=拼写题（来自下拉框）

    QVector<Word> m_questions;                     // 本轮题目列表（10 道题）
    QVector<Word> m_wrongWords;                    // 错题列表（供结果页回顾）
    QVector<QString> m_choiceOptions[10];          // 每道题的 4 个选项文字（缓存）
    QVector<int> m_correctOption[10];              // 每道题正确选项的索引（0-3，缓存）

    bool m_isAnswered = false;                     // 当前题是否已作答（防止重复提交）
    bool m_isChoice = true;                        // 当前是否为选择题模式（与 m_quizMode 同步）
    int m_selectedOption = -1;                     // 用户当前选中的选项索引（-1=未选）
    int m_correctOptIndex = -1;                    // 当前题正确选项的索引

    // 计时相关
    QTimer *m_timer = nullptr;                     // QTimer 定时器（每秒触发）
    int m_timeRemaining = 0;                       // 当前题剩余秒数（15 → 0）
    int m_timerSeconds = 15;                       // 每题限时秒数
    int m_totalElapsedSeconds = 0;                 // 本轮累计用时（秒）

    // ===== 词库选择（标签多选卡片）=====
    QWidget *m_tagCard = nullptr;                  // 词库选择卡片容器
    QVector<QPushButton*> m_tagBtns;               // 词库标签按钮列表（可多选）
    QStringList m_selectedTags;                    // 当前选中的词库标签名列表

    // DeepSeek API Key（用于 WordDetailDialog 的 AI 释义功能）
    QString m_apiKey;
};

#endif // PAGE_QUIZ_H
