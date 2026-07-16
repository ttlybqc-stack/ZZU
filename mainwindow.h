#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QButtonGroup>
#include "databasemanager.h"

// 前向声明各个页面组件
class PageHome;
class PageWords;
class PageImport;
class PageQuiz;
class PageReview;
class PageStats;
class PageSentences;
class PageTagFilter;
class PageEbbinghaus;

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

// MainWindow 类 — 主窗口（重构后只负责侧边栏导航和页面切换）
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(const User &user, QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void onNavButtonClicked(int index);
    void onImportCompleted();
    void onLogoutClicked();

private:
    void init();
    void applyMainStyle();

    Ui::MainWindow *ui;
    User m_currentUser;
    QButtonGroup *m_navGroup;

    PageHome  *m_pageHome;
    PageWords *m_pageWords;
    PageImport *m_pageImport;
    PageQuiz  *m_pageQuiz;
    PageReview *m_pageReview;
    PageStats *m_pageStats;
    PageSentences *m_pageSentences;
    PageTagFilter *m_pageTagFilter;
    PageEbbinghaus *m_pageEbbinghaus;
};

#endif // MAINWINDOW_H
