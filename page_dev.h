#ifndef PAGE_DEV_H
#define PAGE_DEV_H

#include <QWidget>
#include <QVector>
#include "sentencemanager.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class PageDev1;
class PageDev2;
class PageDev3;
}
QT_END_NAMESPACE

class QListWidget;
class QListWidgetItem;
class QLabel;
class QPushButton;
class QButtonGroup;

class PageDev1 : public QWidget {
    Q_OBJECT
public:
    explicit PageDev1(QWidget *parent = nullptr);
    ~PageDev1() override;
private:
    Ui::PageDev1 *ui;
};

class PageDev2 : public QWidget {
    Q_OBJECT
public:
    explicit PageDev2(QWidget *parent = nullptr);
    ~PageDev2() override;
private:
    Ui::PageDev2 *ui;
};

class PageDev3 : public QWidget {
    Q_OBJECT
public:
    explicit PageDev3(QWidget *parent = nullptr);
    ~PageDev3() override;
private:
    Ui::PageDev3 *ui;
};

// PageDev4 — 长难句精读功能
// 纯 C++ 构建界面（不使用 .ui 文件），左侧句子列表、右侧详情（英文/中文/语法解析）
class PageDev4 : public QWidget {
    Q_OBJECT
public:
    explicit PageDev4(QWidget *parent = nullptr);
    ~PageDev4() override;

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
    QButtonGroup *m_filterGroup = nullptr;
    QPushButton *m_sortBtn = nullptr;
    bool m_sortByYear = false;
    QVector<Sentence> m_all;

    void updateSortBtn();
    void saveSentenceView();
    void loadSentenceView();
};

#endif // PAGE_DEV_H
