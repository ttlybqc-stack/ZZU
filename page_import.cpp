// ===================================================================
// page_import.cpp — 导入导出页实现
// 功能：
//   1. 导入 JSON/TXT 词库文件（替换模式）
//   2. 导出 PDF（全词库或收藏词），使用 QPrinter + HTML 表格生成
//   3. 内联状态提示（绿色成功/红色失败），不弹模态框
// ===================================================================
#include "page_import.h"
#include "./ui_page_import.h"
#include "usermanager.h"
#include <QFileDialog>
#include <QMessageBox>
#include <QPrinter>
#include <QPageSize>
#include <QTextDocument>
#include <QDateTime>

// ===================================================================
// 构造函数
// 【功能】初始化导入导出页面，绑定按钮信号，设置 UI
// 【参数】userId — 当前用户 ID（用于导出收藏单词）
//        parent — 父窗口
// ===================================================================
PageImport::PageImport(int userId, QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::PageImport)
    , m_userId(userId)
{
    ui->setupUi(this);

    // 绑定导入/导出按钮点击事件到对应槽函数
    connect(ui->importBtn, &QPushButton::clicked,
            this, &PageImport::onImportBtnClicked);
    connect(ui->exportBtn, &QPushButton::clicked,
            this, &PageImport::onExportBtnClicked);
}

// ===================================================================
// 析构函数
// ===================================================================
PageImport::~PageImport()
{
    delete ui;
}

// ===================================================================
// onImportBtnClicked — 导入按钮点击处理
// 【功能】打开文件对话框选择 JSON/TXT 文件，确认后替换当前词库
// 【核心逻辑】
//   1. QFileDialog 打开文件选择（过滤器限定 .json/.txt）
//   2. 用户确认 → QMessageBox 警告清空提示
//   3. 根据扩展名调用 WordManager::replaceWordsFromTxt/Json
//   4. 成功：statusLabel 绿色提示 + emit importCompleted()
//   5. 失败：statusLabel 红色提示
// ===================================================================
void PageImport::onImportBtnClicked()
{
    // 打开文件选择对话框，限定 JSON 和 TXT 格式
    QString filePath = QFileDialog::getOpenFileName(
        this,
        "选择词汇文件（JSON 或 TXT）",
        QString(),
        "词汇文件 (*.json *.txt);;JSON文件 (*.json);;TXT文件 (*.txt);;所有文件 (*.*)"
    );

    if (filePath.isEmpty()) {
        return;  // 用户取消选择
    }

    // 确认导入 — 警告会清空当前词库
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
        // TXT 格式：每行一个单词，行为"word\tmeaning\tphonetic\ttag"
        count = wm.replaceWordsFromTxt(filePath);
    } else {
        // JSON 格式：数组 [{word, meaning, phonetic, tag}, ...]
        count = wm.replaceWordsFromJson(filePath);
    }

    // 检查导入结果（count < 0 表示失败）
    if (count < 0) {
        // 内联红色错误提示
        ui->statusLabel->setStyleSheet("font-size: 13px; color: #dc2626; padding-left: 4px;");
        ui->statusLabel->setText("导入失败：文件格式不正确，或导入过程中出现错误。");
        return;
    }

    // 内联绿色成功提示
    ui->statusLabel->setStyleSheet("font-size: 13px; color: #059669; padding-left: 4px;");
    ui->statusLabel->setText(QString("已成功导入 %1 个单词。").arg(count));

    // 发出信号，通知主窗口刷新首页数据
    emit importCompleted();
}

// ===================================================================
// onExportBtnClicked — 导出按钮点击处理
// 【功能】根据用户选择（全部/收藏）将单词导出为 PDF 文件
// 【核心逻辑】
//   1. QFileDialog 选择保存路径
//   2. 根据 radio button 选择：全词库 or 收藏单词
//   3. 构造 HTML 表格（带 CSS 样式）
//   4. QTextDocument → QPrinter 生成 PDF（A4 纸张）
//   5. statusLabel 内联提示结果
// ===================================================================
void PageImport::onExportBtnClicked()
{
    // 选择 PDF 保存路径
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
        // 导出全部单词
        words = wm.getAllWords();
    } else {
        // 导出当前用户的收藏单词
        words = um.getFavoriteWords(m_userId);
    }

    // 检查是否有可导出的单词
    if (words.isEmpty()) {
        ui->statusLabel->setStyleSheet("font-size: 13px; color: #dc2626; padding-left: 4px;");
        ui->statusLabel->setText("导出失败：没有可导出的单词。");
        return;
    }

    // ===== 配置 QPrinter 生成 PDF =====
    QPrinter printer(QPrinter::HighResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setOutputFileName(filePath);
    printer.setPageSize(QPageSize(QPageSize::A4));       // A4 纸张
    printer.setPageMargins(QMarginsF(20, 20, 20, 20));   // 四边各 20mm 页边距

    // 创建 HTML 格式的文档内容，包含内联 CSS 样式
    QTextDocument doc;
    QString html = QString("<html><head><meta charset='UTF-8'>"
                           "<style>"
                           "table { border-collapse: collapse; width: 100%; }"
                           "th, td { border: 1px solid #ddd; padding: 8px; text-align: left; }"
                           "th { background-color: #f8fafc; font-weight: bold; }"
                           "tr:nth-child(even) { background-color: #f8fafc; }"
                           "h1 { text-align: center; color: #1f2937; }"
                           ".subtitle { text-align: center; color: #6b7280; font-size: 14px; }"
                           "</style></head><body>");

    // 标题行：应用名称 + 导出时间 + 单词总数
    html += QString("<h1>英语词汇学习助手</h1>"
                    "<p class='subtitle'>导出时间：%1 | 共 %2 个单词</p>"
                    "<br>").arg(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss")).arg(words.size());

    // 单词表格：单词 | 音标 | 释义
    html += "<table><tr><th>单词</th><th>音标</th><th>释义</th></tr>";
    for (const Word &w : words) {
        html += QString("<tr><td>%1</td><td>%2</td><td>%3</td></tr>")
                .arg(w.word)
                .arg(w.phonetic.isEmpty() ? "-" : w.phonetic)
                .arg(w.meaning);
    }
    html += "</table></body></html>";

    // 将 HTML 渲染到 QPrinter 生成 PDF
    doc.setHtml(html);
    doc.print(&printer);

    // 内联绿色成功提示
    ui->statusLabel->setStyleSheet("font-size: 13px; color: #059669; padding-left: 4px;");
    ui->statusLabel->setText(QString("PDF 已导出：%1").arg(filePath));
}
