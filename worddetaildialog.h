#ifndef WORDDETAILDIALOG_H
#define WORDDETAILDIALOG_H

#include <QDialog>
#include <QVector>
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
//   6. 导航：上/下一个单词按钮 + 键盘快捷键
//   7. 标记后自动跳转下一个单词
// 继承自 QDialog，作为模态对话框使用
class WordDetailDialog : public QDialog
{
    Q_OBJECT

public:
    // 构造函数（带导航列表）
    // 参数：
    //   wordIds      — 当前列表的所有单词 ID
    //   currentIndex — 当前单词在列表中的位置（从 0 开始）
    //   userId       — 当前登录用户 ID
    //   apiKey       — DeepSeek API Key
    //   parent       — 父窗口指针
    explicit WordDetailDialog(const QVector<int> &wordIds, int currentIndex,
                              int userId, const QString &apiKey,
                              QWidget *parent = nullptr);

    // 构造函数（单个单词，无导航）
    explicit WordDetailDialog(int wordId, int userId, const QString &apiKey,
                              QWidget *parent = nullptr);

private slots:
    // 点击翻转按钮时触发
    void onFlipClicked();

    // 点击 AI 例句按钮时触发
    void onAiExampleClicked();

    // 点击"认识"按钮时触发（标记后自动跳转下一个）
    void onKnownClicked();

    // 点击"不认识"按钮时触发（标记后自动跳转下一个）
    void onUnknownClicked();

    // 点击收藏按钮时触发
    void onFavoriteClicked();

    // 上一个单词
    void onPrevClicked();

    // 下一个单词
    void onNextClicked();

private:
    // 设置 UI 布局
    void setupUI();

    // 应用样式表
    void applyStyle();

    // 加载指定单词到界面（刷新所有控件内容）
    void loadWord(int wordId);

    // 导航到指定位置的单词
    void navigateTo(int index);

    // 刷新导航按钮和位置指示器状态
    void updateNavState();

    // 重置翻转为正面状态
    void resetToFront();

    // ========== 成员变量 ==========

    QVector<int> m_wordIds;        // 当前列表所有单词 ID
    int m_currentIndex;            // 当前单词在列表中的位置

    Word m_word;                   // 当前单词信息
    int m_userId;                  // 当前登录用户 ID
    QString m_apiKey;              // DeepSeek API Key

    // 导航控件
    QLabel *m_positionLabel;       // 位置指示器（"第 X / Y 个"）
    QPushButton *m_prevBtn;        // 上一个单词按钮
    QPushButton *m_nextBtn;        // 下一个单词按钮
    QLabel *m_shortcutHint;        // 快捷键提示条

    // UI 控件指针
    QLabel *m_wordTitleLabel;      // 单词标题标签（显示英文单词）
    QPushButton *m_phoneticLabel;  // 音标标签（使用按钮样式）
    QLabel *m_hintLabel;           // 提示标签（"点击翻转查看释义"）
    QLabel *m_meaningTitleLabel;   // 释义标题标签
    QLabel *m_meaningLabel;        // 释义内容标签
    QLabel *m_meaningMetaLabel;    // 释义元信息标签（等级、编号等）
    QLabel *m_exampleLabel;        // 例句标签

    QPushButton *m_flipBtn;        // 翻转卡片按钮
    QPushButton *m_exampleBtn;     // AI 例句按钮
    QPushButton *m_knownBtn;       // "认识"按钮
    QPushButton *m_unknownBtn;     // "不认识"按钮
    QPushButton *m_favoriteBtn;    // 收藏按钮
    bool m_isFavorite;             // 当前单词是否已收藏
    bool m_isKnown;                // 当前单词是否已标记认识

    AIService *m_aiService;        // AI 服务指针（用于生成例句）
};

#endif // WORDDETAILDIALOG_H
