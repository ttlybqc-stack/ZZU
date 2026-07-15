#ifndef WORDDETAILDIALOG_H
#define WORDDETAILDIALOG_H

#include <QDialog>
#include <QTimer>
#include "databasemanager.h"

// 前向声明，减少编译依赖
class QLabel;
class QPushButton;
class AIService;

// WordDetailDialog — 单词详情弹窗
// 功能：
//   1. 展示单词的完整信息（英文、音标、释义、例句）
//   2. 翻转卡片效果：正面显示单词，背面显示释义
//   3. AI 例句生成：调用 DeepSeek API 生成例句
//   4. 学习标记：标记单词为"认识"或"不认识"
//   5. 收藏功能：将单词添加到/移除出生词本
// 继承自 QDialog，作为模态对话框使用
class WordDetailDialog : public QDialog
{
    Q_OBJECT

public:
    // 构造函数
    // 参数：
    //   wordId     — 要显示的单词 ID（从数据库查询单词信息）
    //   userId     — 当前登录用户 ID（用于学习记录和收藏）
    //   apiKey     — 用户设置的 DeepSeek API Key（用于 AI 例句生成，可能为空）
    //   studyType  — 学习类型（0=学习，1=复习，默认0）
    //   parent     — 父窗口指针，默认为 nullptr
    explicit WordDetailDialog(int wordId, int userId, const QString &apiKey,
                              int studyType = 0, QWidget *parent = nullptr);

private slots:
    // 点击翻转按钮时触发
    // 行为：切换卡片正反面，显示/隐藏释义
    void onFlipClicked();

    // 点击 AI 例句按钮时触发
    // 行为：调用 AIService 生成例句并显示
    void onAiExampleClicked();

    // 点击"认识"按钮时触发
    // 行为：将单词标记为已掌握，更新学习记录
    void onKnownClicked();

    // 点击"不认识"按钮时触发
    // 行为：将单词标记为未掌握，更新学习记录
    void onUnknownClicked();

    // 点击收藏按钮时触发
    // 行为：将单词添加到或移除出生词本，切换按钮状态
    void onFavoriteClicked();

private:
    // 设置 UI 布局
    // 行为：创建所有控件并排列布局
    void setupUI();

    // 应用样式表
    // 行为：设置弹窗整体样式和各控件样式
    void applyStyle();

    // ========== 成员变量 ==========

    Word m_word;                   // 当前单词信息（包含 ID、英文、音标、释义等）
    int m_userId;                  // 当前登录用户 ID
    QString m_apiKey;              // DeepSeek API Key

    // UI 控件指针
    QLabel *m_wordTitleLabel;      // 单词标题标签（显示英文单词）
    QPushButton *m_phoneticLabel;  // 音标标签（使用按钮样式）
    QLabel *m_hintLabel;           // 提示标签（"点击翻转查看释义"）
    QLabel *m_meaningTitleLabel;   // 释义标题标签
    QLabel *m_meaningLabel;        // 释义内容标签
    QLabel *m_meaningMetaLabel;    // 释义元信息标签（等级、词频等）
    QLabel *m_exampleLabel;        // 例句标签

    QPushButton *m_flipBtn;        // 翻转卡片按钮
    QPushButton *m_exampleBtn;     // AI 例句按钮
    QPushButton *m_knownBtn;       // "认识"按钮
    QPushButton *m_unknownBtn;     // "不认识"按钮
    QPushButton *m_favoriteBtn;    // 收藏按钮
    bool m_isFavorite;             // 当前单词是否已收藏

    AIService *m_aiService;        // AI 服务指针（用于生成例句）

    // 学习时长统计
    QTimer *m_studyTimer;          // 学习计时器（每秒更新时长）
    int m_studyDuration;           // 学习时长（秒）
    int m_studyType;               // 学习类型（0=学习，1=复习）
};

#endif // WORDDETAILDIALOG_H