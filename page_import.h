// ===================================================================
// page_import.h — 导入导出页头文件
// 功能概述：
//   1. 导入 JSON/TXT 词库文件（替换模式：清空旧词库，写入新数据）
//   2. 导出 PDF：支持「全部单词」和「收藏单词」两种范围
//   3. 内联状态提示（不再弹模态框），绿色成功 / 红色失败
//   4. 导入完成后发出 importCompleted 信号通知主窗口刷新
// ===================================================================
#ifndef PAGE_IMPORT_H
#define PAGE_IMPORT_H

#include <QWidget>
#include "wordmanager.h"

QT_BEGIN_NAMESPACE
namespace Ui {
class PageImport;  // Qt Designer 生成的 UI 类
}
QT_END_NAMESPACE

class PageImport : public QWidget
{
    Q_OBJECT

public:
    // 构造函数
    // @param userId  当前登录用户 ID（用于导出收藏单词）
    // @param parent  父窗口
    explicit PageImport(int userId, QWidget *parent = nullptr);
    ~PageImport() override;

signals:
    // 导入成功完成后发出，通知主窗口（如首页）刷新词库数据
    void importCompleted();

private slots:
    void onImportBtnClicked();  // 导入按钮：打开文件对话框 → 选择 JSON/TXT → 替换词库
    void onExportBtnClicked();  // 导出按钮：选择保存路径 → 根据选项生成 PDF

private:
    Ui::PageImport *ui;   // UI 对象
    int m_userId;         // 当前用户 ID（用于获取收藏单词列表）
};

#endif // PAGE_IMPORT_H
