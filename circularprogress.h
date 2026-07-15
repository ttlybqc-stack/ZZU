#ifndef CIRCULARPROGRESS_H
#define CIRCULARPROGRESS_H

#include <QWidget>

// CircularProgress — 环形进度条组件
// 用于结果页展示正确率，支持自定义颜色、大小、文字
class CircularProgress : public QWidget
{
    Q_OBJECT

public:
    explicit CircularProgress(QWidget *parent = nullptr);

    // 设置进度百分比 (0-100)
    void setPercentage(int percent);
    // 设置内圈文字（如 "80%"）
    void setInnerText(const QString &text);
    // 设置进度颜色
    void setProgressColor(const QColor &color);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    int m_percentage = 0;
    QString m_innerText = "0%";
    QColor m_progressColor = QColor("#2563eb");  // 默认蓝色
    QColor m_bgColor = QColor("#e5e7eb");          // 灰色背景
};

#endif // CIRCULARPROGRESS_H
