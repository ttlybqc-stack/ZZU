#ifndef FLASHCARD_H
#define FLASHCARD_H

#include <QFrame>
#include "databasemanager.h"

// 前向声明，减少编译依赖
class QLabel;

// FlashCard 类 — 单张单词闪卡
// 功能：
//   1. 正面显示英文单词和等级标签
//   2. 点击翻转显示背面（音标和中文释义）
//   3. 双击发出信号，通知主窗口弹出单词详情窗口
//   4. 根据单词等级标签显示不同颜色
//   5. 鼠标悬停时边框高亮，增加交互反馈
class FlashCard : public QFrame
{
    Q_OBJECT

public:
    // 构造函数
    // 参数：
    //   word   — 单词信息（包含 ID、英文、音标、释义、等级标签）
    //   parent — 父窗口指针
    explicit FlashCard(const Word &word, QWidget *parent = nullptr);

    // 重置为正面朝上
    // 行为：将卡片翻转回正面，显示英文单词
    void resetToFront();

signals:
    // 双击卡片时发出
    // 参数：wordId — 当前卡片的单词 ID，用于打开详情窗口
    void doubleClicked(int wordId);

protected:
    // 鼠标按下事件
    // 行为：单击卡片时翻转正反面
    void mousePressEvent(QMouseEvent *event) override;

    // 鼠标双击事件
    // 行为：双击卡片时发出 doubleClicked 信号
    void mouseDoubleClickEvent(QMouseEvent *event) override;

    // 鼠标进入事件
    // 行为：鼠标悬停时边框高亮，加深阴影效果
    void enterEvent(QEnterEvent *event) override;

    // 鼠标离开事件
    // 行为：鼠标离开时恢复原有样式
    void leaveEvent(QEvent *event) override;

private:
    // 设置 UI 布局
    // 参数：word — 单词信息
    // 行为：创建正面和背面控件，设置布局
    void setupUI(const Word &word);

    // 应用卡片样式
    // 行为：设置卡片背景色、边框、阴影等样式
    void applyCardStyle();

    // 根据单词等级标签决定卡片颜色
    // 参数：tag — 等级标签（如 A1、B1、CET4、CET6）
    // 行为：根据等级标签设置正面底色、背面底色和强调色
    void determineColors(const QString &tag);

    // ========== 成员变量 ==========

    int m_wordId;                // 当前卡片的单词 ID
    bool m_isFront;              // 当前是否正面朝上（默认 true）

    // 动态颜色（根据等级标签变化）
    QString m_frontColor;        // 正面底色（根据等级变化）
    QString m_backColor;         // 背面底色（根据等级变化）
    QString m_accentColor;       // 标签和边框强调色（根据等级变化）

    // UI 控件指针
    QWidget *m_frontWidget;      // 正面容器控件
    QWidget *m_backWidget;       // 背面容器控件
    QLabel *m_wordLabel;         // 正面：英文单词标签
    QLabel *m_tagLabel;          // 正面/背面：等级标签
    QLabel *m_phoneticLabel;     // 背面：音标标签
    QLabel *m_meaningLabel;      // 背面：中文释义标签
};

#endif // FLASHCARD_H