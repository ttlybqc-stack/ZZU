// ================================================================================
// 文件：reviewdialog.h
// 功能：单词复习弹窗的头文件声明
// 所属：Qt 6.5 英语词汇学习应用 — 对话框层
// 概述：
//   ReviewDialog 是一个用于单词复习的模态对话框。
//   它从数据库加载用户的未知单词列表，逐个展示给用户进行复习。
//   用户可以对每个单词选择"认识"或"不认识"：
//   - 认识：从未知列表中移除该单词，记录正确学习日志
//   - 不认识：保留在未知列表，记录错误学习日志
//   复习完所有单词后显示完成页面。
//   对话框采用无边框 + 半透明背景 + 阴影卡片的设计风格。
// ================================================================================

#ifndef REVIEWDIALOG_H
#define REVIEWDIALOG_H

#include <QDialog>
#include <QLabel>
#include <QPushButton>
#include <QGraphicsOpacityEffect>

// ReviewDialog — 单词复习弹窗
// 功能：
//   1. 加载用户的未知单词列表
//   2. 逐个展示单词（英文、ID、音标、释义、等级标签）
//   3. 用户点击"认识"或"不认识"进行标记
//   4. 认识 → 从未知列表移除 + 记录正确日志，自动跳下一个
//   5. 不认识 → 保留在未知列表 + 记录错误日志，自动跳下一个
//   6. 显示进度（"进度: X/Y"）
//   7. 所有单词复习完毕后显示"恭喜！复习完成"完成页
//   8. 单词切换时有淡入动画效果（QPropertyAnimation + QGraphicsOpacityEffect）
// 继承自 QDialog，作为模态对话框使用
class ReviewDialog : public QDialog
{
    Q_OBJECT

public:
    // 构造函数
    // 参数：
    //   userId — 当前登录用户 ID（用于加载未知单词列表和记录学习日志）
    //   parent — 父窗口指针（用于对话框居中定位）
    // 【核心逻辑】
    //   1. 从 UserManager 获取未知单词列表
    //   2. 构建 UI 界面（单词展示区 + 认识/不认识按钮）
    //   3. 调用 showNextWord() 显示第一个单词
    explicit ReviewDialog(int userId, QWidget *parent = nullptr);

    // 析构函数
    ~ReviewDialog();

private slots:
    // 点击"认识"按钮时触发
    // 【核心逻辑】从未知列表移除该单词，记录正确日志，自动跳下一个
    void onKnownClicked();

    // 点击"不认识"按钮时触发
    // 【核心逻辑】保留在未知列表，记录错误日志，自动跳下一个
    void onUnknownClicked();

private:
    // 显示下一个单词（或完成页）
    // 【核心逻辑】
    //   1. 若已超出列表范围 → 调用 showCompletionPage() 显示完成页
    //   2. 否则加载当前单词数据到各个标签
    //   3. 更新进度文字（"进度: X/Y"）
    //   4. 确保认识/不认识按钮可见
    //   5. 通过 QPropertyAnimation 对单词标签做淡入动画（300ms, 0→1 透明度）
    void showNextWord();

    // 显示完成页
    // 【核心逻辑】
    //   1. 隐藏进度标签、ID 标签、音标标签、分隔线
    //   2. 隐藏单词标签
    //   3. 释义标签改为"恭喜！复习完成"
    //   4. 等级标签改为"已完成所有单词复习"
    //   5. 隐藏认识/不认识按钮，添加"关闭"按钮
    void showCompletionPage();

    // ========== 成员变量 ==========

    int m_userId;                                        // 当前登录用户 ID
    QVector<QMap<QString, QVariant>> m_reviewWords;      // 待复习的单词列表（每个元素是一个单词的键值对）
    int m_currentIndex;                                  // 当前单词在列表中的位置

    // UI 控件指针
    QWidget *m_card;             // 主卡片容器
    QLabel *m_wordLabel;         // 英文单词标签（32px 加粗大字）
    QLabel *m_idLabel;           // 单词 ID 标签
    QLabel *m_phoneticLabel;     // 音标标签
    QLabel *m_meaningLabel;      // 中文释义标签
    QLabel *m_tagLabel;          // 等级标签
    QLabel *m_progressLabel;     // 进度标签（"进度: X/Y"）
    QPushButton *m_knownBtn;     // "认识"按钮（绿色渐变）
    QPushButton *m_unknownBtn;   // "不认识"按钮（红色渐变）
    QPushButton *m_closeBtn;     // 关闭按钮（×）
};

#endif // REVIEWDIALOG_H
