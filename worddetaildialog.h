// ================================================================================
// 文件：worddetaildialog.h
// 功能：单词详情弹窗的头文件声明
// 所属：Qt 6.5 英语词汇学习应用 — 对话框层
// 概述：
//   WordDetailDialog 是一个模态对话框，用于展示单词的完整详细信息。
//   核心特性包括：翻转卡片效果（正面单词 → 背面释义）、AI 例句生成、
//   认识/不认识标记、收藏切换、前言后语批量导航、键盘快捷键支持。
//   提供两种构造方式：
//     1) 批量模式：传入单词 ID 列表和当前索引，支持前后导航
//     2) 单单词模式：只传入一个单词 ID，无导航栏
// ================================================================================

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
//   1. 展示单词的完整信息（英文、音标、释义、等级标签）
//   2. 翻转卡片效果：正面显示单词，背面显示释义（通过控件可见性切换实现）
//   3. AI 例句生成：调用 DeepSeek API 生成英文例句，异步回调展示
//   4. 学习标记：标记单词为"认识"（从未知列表移除）或"不认识"（加入未知列表）
//   5. 收藏功能：将单词添加到/移除出生词本
//   6. 批量导航：上一个/下一个单词按钮 + ← → 键盘快捷键
//   7. 快捷键体系：Space 翻转、K 认识、U 不认识、Esc 关闭
// 继承自 QDialog，作为模态对话框使用
class WordDetailDialog : public QDialog
{
    Q_OBJECT

public:
    // 构造函数（带导航列表）— 批量模式
    // 适用场景：从搜索结果页打开，支持前后翻页浏览单词
    // 参数：
    //   wordIds      — 当前列表的所有单词 ID（用于前后导航）
    //   currentIndex — 当前单词在列表中的位置（从 0 开始）
    //   userId       — 当前登录用户 ID（用于查询学习状态和收藏状态）
    //   apiKey       — DeepSeek API Key（用于 AI 例句生成）
    //   parent       — 父窗口指针（用于模态对话框居中定位）
    // 核心逻辑：
    //   1. 校验索引有效性，若无效则直接 reject 关闭
    //   2. 通过 WordManager 加载当前单词数据
    //   3. 通过 UserManager 查询收藏状态和已知/未知状态
    //   4. 调用 setupUI() 构建界面，applyStyle() 应用样式
    //   5. 根据学习状态禁用对应按钮（已标记认识则禁用认识按钮）
    explicit WordDetailDialog(const QVector<int> &wordIds, int currentIndex,
                              int userId, const QString &apiKey,
                              QWidget *parent = nullptr);

    // 构造函数（单个单词，无导航）— 单单词模式
    // 适用场景：从收藏页、未知词页打开，只展示一个单词，无需导航
    // 参数：
    //   wordId — 单词 ID
    //   userId — 当前登录用户 ID
    //   apiKey — DeepSeek API Key
    //   parent — 父窗口指针
    // 核心逻辑：委托给批量构造函数，传入仅含一个元素的列表
    explicit WordDetailDialog(int wordId, int userId, const QString &apiKey,
                              QWidget *parent = nullptr);

private slots:
    // 点击翻转按钮时触发（也可通过 Space 快捷键触发）
    // 【核心逻辑】通过控制正面控件（单词标题、音标、提示）和
    //   背面控件（释义标题、释义内容、元信息标签）的可见性来实现翻转效果
    void onFlipClicked();

    // 点击 AI 例句按钮时触发
    // 【核心逻辑】
    //   1. 显示"AI 正在生成例句..."等待提示
    //   2. 禁用按钮防止重复请求
    //   3. 展开对话框高度以容纳例句区域
    //   4. 调用 AIService::generateExample() 异步请求
    //   5. 结果通过 AIService 的 exampleReady / errorOccurred 信号回调
    void onAiExampleClicked();

    // 点击"认识"按钮时触发
    // 【核心逻辑】
    //   1. 通过 UserManager 记录学习日志（正确）
    //   2. 从未知单词列表中移除该单词（如果存在）
    //   3. 禁用认识按钮，启用不认识按钮，更新按钮文字
    void onKnownClicked();

    // 点击"不认识"按钮时触发
    // 【核心逻辑】
    //   1. 通过 UserManager 记录学习日志（错误）
    //   2. 将单词加入未知单词列表
    //   3. 禁用不认识按钮，启用认识按钮，更新按钮文字
    void onUnknownClicked();

    // 点击收藏按钮时触发
    // 【核心逻辑】切换收藏状态：已收藏 → 移除收藏；未收藏 → 添加收藏
    void onFavoriteClicked();

    // 上一个单词（← 键或点击按钮）
    // 【核心逻辑】若当前索引 > 0，调用 navigateTo(m_currentIndex - 1)
    void onPrevClicked();

    // 下一个单词（→ 键或点击按钮）
    // 【核心逻辑】若当前索引 < 列表长度 - 1，调用 navigateTo(m_currentIndex + 1)
    void onNextClicked();

private:
    // 设置 UI 布局
    // 【核心逻辑】
    //   1. 创建导航栏（位置指示器、上一个/下一个按钮）
    //   2. 创建快捷键提示条
    //   3. 创建正面控件：单词标题、音标按钮（点击朗读）、提示文字
    //   4. 创建背面控件：释义标题、释义内容（圆角卡片）、元信息标签
    //   5. 创建底部按钮栏：认识、不认识、收藏、翻转、AI例句、关闭
    //   6. 注册 QShortcut 全局快捷键（不依赖焦点，不会被按钮拦截）
    //   7. 连接 AIService 的异步信号（exampleReady、errorOccurred）
    void setupUI();

    // 应用样式表
    // 使用 Qt 样式表 (QSS) 设置统一视觉风格，包括：
    //   对话框背景、单词标题蓝色大字、圆角释义卡片、
    //   导航按钮、操作按钮颜色区分（绿色认识/金色不认识/紫色AI）
    void applyStyle();

    // 加载指定单词到界面（刷新所有控件内容）
    // 参数：wordId — 要加载的单词 ID
    // 【核心逻辑】
    //   1. 通过 WordManager 重新查询单词数据
    //   2. 刷新所有文本标签（标题、音标、释义、元信息）
    //   3. 通过 UserManager 刷新收藏状态和已知/未知状态
    //   4. 根据状态更新按钮文字和启用/禁用
    //   5. 重置例句区域（隐藏并恢复按钮）
    //   6. 重置为正面朝上
    //   7. 更新导航状态
    void loadWord(int wordId);

    // 导航到指定位置的单词
    // 参数：index — 目标单词在 m_wordIds 列表中的位置
    // 【核心逻辑】更新 m_currentIndex，调用 loadWord() 刷新界面
    void navigateTo(int index);

    // 刷新导航按钮和位置指示器状态
    // 【核心逻辑】更新位置指示器文字（"第 X / Y 个"），
    //   根据当前索引启用/禁用上一个和下一个按钮
    void updateNavState();

    // 重置翻转为正面状态（显示单词标题和提示，隐藏释义）
    // 【核心逻辑】正面控件全部可见，背面控件全部隐藏，翻转按钮文字恢复
    void resetToFront();

    // ========== 成员变量 ==========

    // 导航数据
    QVector<int> m_wordIds;        // 当前列表所有单词 ID（批量模式用）
    int m_currentIndex;            // 当前单词在列表中的位置（从 0 开始）

    // 单词与用户数据
    Word m_word;                   // 当前单词的完整信息
    int m_userId;                  // 当前登录用户 ID
    QString m_apiKey;              // DeepSeek API Key

    // 导航控件（批量模式下可见）
    QLabel *m_positionLabel;       // 位置指示器（"第 X / Y 个"）
    QPushButton *m_prevBtn;        // 上一个单词按钮
    QPushButton *m_nextBtn;        // 下一个单词按钮
    QLabel *m_shortcutHint;        // 快捷键提示条（批量模式下显示）

    // 正面控件（单词信息展示）
    QLabel *m_wordTitleLabel;      // 单词标题标签（大号蓝色英文单词）
    QPushButton *m_phoneticLabel;  // 音标按钮（点击调用 Windows TTS 朗读发音）
    QLabel *m_hintLabel;           // 提示标签（"点击「翻转卡片」查看释义"）

    // 背面控件（释义信息展示）
    QLabel *m_meaningTitleLabel;   // 释义标题标签（"中文释义"）
    QLabel *m_meaningLabel;        // 释义内容标签（圆角白色卡片样式）
    QLabel *m_meaningMetaLabel;    // 释义元信息标签（等级 + 编号）

    // AI 例句控件
    QLabel *m_exampleLabel;        // 例句标签（首次隐藏，AI 生成后显示）

    // 操作按钮
    QPushButton *m_flipBtn;        // 翻转卡片按钮（正面/背面切换）
    QPushButton *m_exampleBtn;     // AI 例句按钮（首次"AI 生成例句"，之后"重新生成例句"）
    QPushButton *m_knownBtn;       // "认识"按钮（标记后变为"已标记「认识」"并禁用）
    QPushButton *m_unknownBtn;     // "不认识"按钮（标记后变为"已标记「不认识」"并禁用）
    QPushButton *m_favoriteBtn;    // 收藏按钮（切换"收藏"/"已收藏"）

    // 状态标记
    bool m_isFavorite;             // 当前单词是否已收藏
    bool m_isKnown;                // 当前单词是否已标记认识

    // AI 服务
    AIService *m_aiService;        // AI 服务指针（用于异步生成英文例句）
};

#endif // WORDDETAILDIALOG_H
