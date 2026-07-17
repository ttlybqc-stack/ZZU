// ===================================================================
// page_sentences.h — 长难句精读页头文件
// 功能概述：
//   1. 使用 QSplitter 实现左右分栏布局
//   2. 左侧：真题长难句列表，支持考试类型过滤和排序切换
//   3. 右侧：选中句子的英语原文、中文翻译、语法解析三栏显示
//   4. 过滤/排序偏好自动持久化（QSettings）
//   5. 纯 C++ 代码构建界面（不使用 .ui 文件）
// ===================================================================
#ifndef PAGE_SENTENCES_H
#define PAGE_SENTENCES_H

#include <QWidget>
#include <QVector>
#include "sentencemanager.h"

// 前向声明
class QListWidget;
class QListWidgetItem;
class QLabel;
class QPushButton;
class QButtonGroup;

class PageSentences : public QWidget {
    Q_OBJECT
public:
    // 构造函数（纯 C++ 构建 UI，不使用 .ui 文件）
    explicit PageSentences(QWidget *parent = nullptr);
    ~PageSentences() override;

private slots:
    // 左侧列表项被点击 → 右侧显示对应句子详情
    void onSentenceSelected(QListWidgetItem *item);

    // 考试类型过滤按钮组点击 → 重新加载列表
    void onFilterChanged(int index);

private:
    // ===== 数据加载 =====
    void loadSentences();                              // 从 SentenceManager 获取全部句子，按过滤/排序重构列表

    // ===== 右侧详情 =====
    void showDetail(const Sentence &s);                // 在右侧面板显示句子的英文/中文/语法解析
    void showPlaceholder();                            // 无数据时显示占位提示

    // ===== 排序 =====
    void updateSortBtn();                              // 更新排序按钮文字（按词数 / 按年份）

    // ===== 偏好持久化 =====
    void saveView();                                   // 保存当前过滤/排序状态到 QSettings
    void loadView();                                   // 从 QSettings 恢复上次的过滤/排序状态

    // ===== UI 组件 =====
    QListWidget *m_list = nullptr;                     // 左侧句子列表
    QLabel *m_metaLabel = nullptr;                     // 右上角元信息（考试年份/类型/卷别/词数）
    QLabel *m_detailEn = nullptr;                      // 右侧英语原文
    QLabel *m_detailCn = nullptr;                      // 右侧中文翻译
    QLabel *m_detailGrammar = nullptr;                 // 右侧语法解析
    QButtonGroup *m_filterGroup = nullptr;             // 考试类型过滤按钮组（互斥）
    QPushButton *m_sortBtn = nullptr;                  // 排序切换按钮（按词数 / 按年份）

    // ===== 数据 =====
    bool m_sortByYear = false;                         // 排序模式：false=按词数降序, true=按年份降序
    QVector<Sentence> m_all;                           // 全部句子缓存（未过滤）
};

#endif // PAGE_SENTENCES_H
