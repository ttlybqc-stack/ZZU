// ================================================================================
// 文件：flashcard.h
// 功能：单词闪卡组件的头文件声明
// 所属：Qt 6.5 英语词汇学习应用 — 自定义控件层
// 概述：
//   FlashCard 是一个自定义 QFrame 子类，模拟物理单词闪卡的行为。
//   正面显示英文单词和等级标签，点击后翻转显示背面（音标 + 中文释义）。
//   双击卡片发出 doubleClicked 信号，通知主窗口打开单词详情弹窗。
//   卡片颜色根据单词等级标签动态编码（A1/A2=薄荷绿, B1/B2=杏色,
//   CET4=雾蓝, CET6=薰衣草紫, 默认=灰蓝）。
//   鼠标悬停时边框使用强调色高亮，增加交互反馈。
// ================================================================================

#ifndef FLASHCARD_H
#define FLASHCARD_H

#include <QFrame>
#include "databasemanager.h"

// 前向声明，减少编译依赖
class QLabel;

// FlashCard 类 — 单张单词闪卡
// 功能：
//   1. 正面显示英文单词（20px 加粗）和等级标签（右上角）
//   2. 单击鼠标左键翻转显示背面（音标 + 中文释义）
//   3. 双击鼠标左键发出 doubleClicked(wordId) 信号，通知主窗口弹出单词详情窗口
//   4. 根据单词等级标签（A1/A2/B1/B2/CET4/CET6）显示不同的配色方案
//   5. 鼠标悬停时边框切换到强调色，增强交互反馈
//   6. 支持 resetToFront() 重置为正面朝上
// 继承自 QFrame，固定尺寸 170×210，带外阴影效果
class FlashCard : public QFrame
{
    Q_OBJECT

public:
    // 构造函数
    // 参数：
    //   word   — 单词信息（包含 ID、英文、音标、释义、等级标签）
    //   parent — 父窗口指针
    // 【核心逻辑】
    //   1. 调用 determineColors(tag) 根据等级标签确定配色
    //   2. 调用 setupUI(word) 创建正面/背面两个容器控件
    //   3. 调用 applyCardStyle() 应用 QSS 样式和阴影
    explicit FlashCard(const Word &word, QWidget *parent = nullptr);

    // 重置为正面朝上
    // 【核心逻辑】将 m_isFront 设为 true，显示正面容器，隐藏背面容器
    void resetToFront();

signals:
    // 双击卡片时发出
    // 参数：wordId — 当前卡片的单词 ID，用于打开详情窗口进行数据库查询
    void doubleClicked(int wordId);

protected:
    // 鼠标按下事件 — 单击翻转卡片
    // 参数：event — 鼠标事件对象
    // 【核心逻辑】左键按下时切换 m_isFront 状态，更新正面/背面容器可见性
    void mousePressEvent(QMouseEvent *event) override;

    // 鼠标双击事件 — 发出打开详情信号
    // 参数：event — 鼠标事件对象
    // 【核心逻辑】左键双击时 emit doubleClicked(m_wordId)
    void mouseDoubleClickEvent(QMouseEvent *event) override;

    // 鼠标进入事件 — 高亮边框
    // 参数：event — 进入事件对象
    // 【核心逻辑】将边框颜色从默认灰色切换为相应的强调色
    void enterEvent(QEnterEvent *event) override;

    // 鼠标离开事件 — 恢复边框
    // 参数：event — 离开事件对象
    // 【核心逻辑】调用 applyCardStyle() 恢复默认样式
    void leaveEvent(QEvent *event) override;

private:
    // 设置 UI 布局
    // 参数：word — 单词信息
    // 【核心逻辑】
    //   创建两个 QWidget 容器（m_frontWidget 和 m_backWidget），
    //   正面包含：等级标签（右上角）+ 英文单词（居中）+ "点击翻转"提示
    //   背面包含：等级标签（右上角）+ 音标 + 中文释义 + "点击翻转"提示
    //   背面默认隐藏（setVisible(false)）
    void setupUI(const Word &word);

    // 应用卡片样式
    // 【核心逻辑】
    //   通过 QSS 样式表设置圆角、颜色、字体等，
    //   使用 m_frontColor/m_backColor/m_accentColor 三个动态颜色变量。
    //   通过 QGraphicsDropShadowEffect 添加卡片外阴影增强立体感。
    void applyCardStyle();

    // 根据单词等级标签决定卡片配色方案
    // 参数：tag — 等级标签（如 "A1", "B2", "CET4", "CET6"）
    // 【核心逻辑】
    //   根据等级标签（不区分大小写）匹配对应的配色方案：
    //     A1/A2      → 薄荷绿系（正面 #a7d1c4, 强调 #4a9e7e）
    //     B1/B2      → 杏色系   （正面 #e8c9a0, 强调 #b8861e）
    //     CET4       → 雾蓝系   （正面 #a8c4e8, 强调 #3b6fb6）
    //     CET6       → 薰衣草紫系（正面 #c4b5e8, 强调 #6b4dba）
    //     默认/其他   → 灰蓝系   （正面 #ccd1e2, 强调 #6b7abf）
    //   每种方案包含三个颜色：正面底色、背面底色（浅色调）、强调色
    void determineColors(const QString &tag);

    // ========== 成员变量 ==========

    int m_wordId;                // 当前卡片的单词 ID（双击信号参数）
    bool m_isFront;              // 当前是否正面朝上（默认 true）

    // 动态颜色（根据等级标签变化）
    QString m_frontColor;        // 正面底色（根据等级变化，如 A1 为薄荷绿）
    QString m_backColor;         // 背面底色（根据等级变化，比正面更浅）
    QString m_accentColor;       // 标签边框和 hover 边框的强调色

    // UI 控件指针
    QWidget *m_frontWidget;      // 正面容器控件（包含单词和标签）
    QWidget *m_backWidget;       // 背面容器控件（包含音标和释义）
    QLabel *m_wordLabel;         // 正面：英文单词标签（20px 加粗）
    QLabel *m_tagLabel;          // 正面/背面：等级标签（右上角小标签）
    QLabel *m_phoneticLabel;     // 背面：音标标签（13px 灰色）
    QLabel *m_meaningLabel;      // 背面：中文释义标签（16px 加粗）
};

#endif // FLASHCARD_H
