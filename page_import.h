#ifndef PAGE_IMPORT_H
#define PAGE_IMPORT_H

#include <QWidget>
#include "wordmanager.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class PageImport;
}
QT_END_NAMESPACE

// PageImport — 导入导出页面
// 功能：
//   1. 导入 JSON/TXT 词库文件
//   2. 导出 PDF（全部单词 / 收藏单词）
class PageImport : public QWidget
{
    Q_OBJECT

public:
    explicit PageImport(int userId, QWidget *parent = nullptr);
    ~PageImport() override;

    // 刷新统计数据（主窗口切换到此页面或导入完成后调用）
    void refresh();

signals:
    // 导入完成后通知主窗口刷新首页
    void importCompleted();

private slots:
    // 导入按钮点击
    void onImportBtnClicked();
    // 导出按钮点击
    void onExportBtnClicked();
    // 导出选项切换时更新统计数据
    void onExportOptionChanged();

private:
    Ui::PageImport *ui;
    int m_userId;  // 当前用户 ID
};

#endif // PAGE_IMPORT_H