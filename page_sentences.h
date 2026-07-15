#ifndef PAGE_SENTENCES_H
#define PAGE_SENTENCES_H

#include <QWidget>
#include <QVector>
#include "sentencemanager.h"

class QListWidget;
class QListWidgetItem;
class QLabel;
class QComboBox;

// PageSentences — 长难句精读功能页面
// 纯 C++ 构建界面（不使用 .ui 文件），左侧句子列表、右侧详情（英文/中文/语法解析）
class PageSentences : public QWidget {
    Q_OBJECT
public:
    explicit PageSentences(QWidget *parent = nullptr);
    ~PageSentences() override;

private slots:
    void onSentenceSelected(QListWidgetItem *item);
    void onFilterChanged(int index);

private:
    void loadSentences();
    void showDetail(const Sentence &s);
    void showPlaceholder();

    QListWidget *m_list = nullptr;
    QLabel *m_metaLabel = nullptr;
    QLabel *m_detailEn = nullptr;
    QLabel *m_detailCn = nullptr;
    QLabel *m_detailGrammar = nullptr;
    QComboBox *m_filterCombo = nullptr;
    QComboBox *m_sortCombo = nullptr;
    QVector<Sentence> m_all;
};

#endif // PAGE_SENTENCES_H
