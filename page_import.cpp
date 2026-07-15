#include "page_import.h"
#include "./ui_page_import.h"
#include "usermanager.h"
#include <QFileDialog>
#include <QMessageBox>
#include <QPrinter>
#include <QPageSize>
#include <QTextDocument>
#include <QDateTime>

// ============================================================
// PageImport — 导入导出页面
// 提供 JSON/TXT 词库导入和 PDF 导出功能
// ============================================================

PageImport::PageImport(int userId, QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::PageImport)
    , m_userId(userId)
{
    ui->setupUi(this);

    // 绑定导入导出按钮事件
    connect(ui->importBtn, &QPushButton::clicked,
            this, &PageImport::onImportBtnClicked);
    connect(ui->exportBtn, &QPushButton::clicked,
            this, &PageImport::onExportBtnClicked);

    // 绑定导出选项切换事件（更新统计数据）
    connect(ui->exportAllBtn, &QRadioButton::toggled,
            this, &PageImport::onExportOptionChanged);
    connect(ui->exportFavoritesBtn, &QRadioButton::toggled,
            this, &PageImport::onExportOptionChanged);

    // 初始刷新统计数据
    refresh();
}

PageImport::~PageImport()
{
    delete ui;
}

// ============================================================
// 刷新导出统计数据
// ============================================================
void PageImport::refresh()
{
    WordManager wm;
    UserManager um;

    int totalWords = wm.getWordCount();
    int favoritesCount = um.getFavoriteWords(m_userId).size();

    ui->statTotalValue->setText(QString::number(totalWords));
    ui->statFavValue->setText(QString::number(favoritesCount));

    // 根据当前选中的导出范围更新"待导出"数量
    if (ui->exportAllBtn->isChecked()) {
        ui->statExportValue->setText(QString::number(totalWords));
    } else {
        ui->statExportValue->setText(QString::number(favoritesCount));
    }
}

// ============================================================
// 导出范围切换时更新统计数据
// ============================================================
void PageImport::onExportOptionChanged()
{
    refresh();
}

// ============================================================
// 导入功能 — 选择 JSON/TXT 文件替换当前词库
// ============================================================
void PageImport::onImportBtnClicked()
{
    // 打开文件选择对话框
    QString filePath = QFileDialog::getOpenFileName(
        this,
        "选择词汇文件（JSON 或 TXT）",
        QString(),
        "词汇文件 (*.json *.txt);;JSON文件 (*.json);;TXT文件 (*.txt);;所有文件 (*.*)"
    );

    if (filePath.isEmpty()) {
        return;  // 用户取消选择
    }

    // 确认导入（会清空当前词库）
    int ret = QMessageBox::question(
        this,
        "确认导入",
        "导入后会清空当前词库，并使用所选文件中的单词重新生成词库。\n确定继续吗？",
        QMessageBox::Yes | QMessageBox::No
    );

    if (ret != QMessageBox::Yes) {
        return;  // 用户取消
    }

    // 根据文件扩展名选择导入方式
    int count = -1;
    WordManager wm;
    if (filePath.endsWith(".txt", Qt::CaseInsensitive)) {
        count = wm.replaceWordsFromTxt(filePath);  // TXT 文件导入
    } else {
        count = wm.replaceWordsFromJson(filePath); // JSON 文件导入
    }

    // 检查导入结果
    if (count < 0) {
        ui->statusLabel->setStyleSheet("font-size: 13px; color: #dc2626; padding-left: 4px;");
        ui->statusLabel->setText("导入失败：文件格式不正确，或导入过程中出现错误。");
        return;
    }

    // 刷新统计数据
    refresh();

    // 内联提示导入成功（不再弹模态框）
    ui->statusLabel->setStyleSheet("font-size: 13px; color: #059669; padding-left: 4px;");
    ui->statusLabel->setText(QString("已成功导入 %1 个单词。").arg(count));

    // 发出信号通知主窗口刷新
    emit importCompleted();
}

// ============================================================
// 导出功能 — 根据用户选择（全部/收藏）生成 PDF 文件
// ============================================================
void PageImport::onExportBtnClicked()
{
    // 选择保存路径
    QString filePath = QFileDialog::getSaveFileName(
        this,
        "导出 PDF",
        QString(),
        "PDF文件 (*.pdf);;所有文件 (*.*)"
    );

    if (filePath.isEmpty()) {
        return;  // 用户取消选择
    }

    // 确保文件名以 .pdf 结尾
    if (!filePath.endsWith(".pdf", Qt::CaseInsensitive)) {
        filePath += ".pdf";
    }

    // 根据用户选择获取要导出的单词列表
    QVector<Word> words;
    WordManager wm;
    UserManager um;

    if (ui->exportAllBtn->isChecked()) {
        words = wm.getAllWords();  // 导出全部单词
    } else {
        words = um.getFavoriteWords(m_userId);  // 导出收藏单词
    }

    // 检查是否有可导出的单词
    if (words.isEmpty()) {
        ui->statusLabel->setStyleSheet("font-size: 13px; color: #dc2626; padding-left: 4px;");
        ui->statusLabel->setText("导出失败：没有可导出的单词。");
        return;
    }

    // ===== PDF 生成 =====
    QPrinter printer(QPrinter::HighResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(filePath);
    printer.setPageSize(QPageSize(QPageSize::A4));       // A4 纸张
    printer.setPageMargins(QMarginsF(20, 20, 20, 20));   // 页边距

    // 创建 HTML 格式的文档内容
    QTextDocument doc;
    QString html = QString("<html><head><meta charset='UTF-8'>"
                           "<style>table { border-collapse: collapse; width: 100%; }"
                           "th, td { border: 1px solid #ddd; padding: 8px; text-align: left; }"
                           "th { background-color: #f8fafc; font-weight: bold; }"
                           "tr:nth-child(even) { background-color: #f8fafc; }"
                           "h1 { text-align: center; color: #1f2937; }"
                           ".subtitle { text-align: center; color: #6b7280; font-size: 14px; }"
                           "</style></head><body>");

    // 添加标题和副标题
    html += QString("<h1>英语词汇学习助手</h1>"
                    "<p class='subtitle'>导出时间：%1 | 共 %2 个单词</p>"
                    "<br>").arg(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss")).arg(words.size());

    // 添加表格
    html += "<table><tr><th>单词</th><th>音标</th><th>释义</th></tr>";
    for (const Word &w : words) {
        html += QString("<tr><td>%1</td><td>%2</td><td>%3</td></tr>")
                .arg(w.word)
                .arg(w.phonetic.isEmpty() ? "-" : w.phonetic)
                .arg(w.meaning);
    }
    html += "</table></body></html>";

    // 打印生成 PDF
    doc.setHtml(html);
    doc.print(&printer);

    // 内联提示导出成功（不再弹模态框）
    ui->statusLabel->setStyleSheet("font-size: 13px; color: #059669; padding-left: 4px;");
    ui->statusLabel->setText(QString("PDF 已导出：%1").arg(filePath));
}
