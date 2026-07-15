#include "circularprogress.h"
#include <QPainter>
#include <QPainterPath>

CircularProgress::CircularProgress(QWidget *parent)
    : QWidget(parent)
{
    setMinimumSize(140, 140);
}

void CircularProgress::setPercentage(int percent)
{
    m_percentage = qBound(0, percent, 100);
    update();
}

void CircularProgress::setInnerText(const QString &text)
{
    m_innerText = text;
    update();
}

void CircularProgress::setProgressColor(const QColor &color)
{
    m_progressColor = color;
    update();
}

void CircularProgress::paintEvent(QPaintEvent * /*event*/)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);

    int side = qMin(width(), height());
    int penWidth = side / 8;            // 环形粗细自适应
    int margin = penWidth / 2 + 4;
    QRectF rect(margin, margin, side - margin * 2, side - margin * 2);

    // ===== 背景圆环 =====
    painter.setPen(QPen(m_bgColor, penWidth, Qt::SolidLine, Qt::RoundCap));
    painter.setBrush(Qt::NoBrush);
    painter.drawArc(rect, 0, 360 * 16);

    // ===== 进度圆环 =====
    int startAngle = 90 * 16;  // 从12点钟方向开始
    int spanAngle = -m_percentage * 360.0 / 100.0 * 16;

    // 使用渐变色增强视觉效果
    QColor gradStart = m_progressColor;
    QColor gradEnd = m_progressColor.lighter(130);
    QConicalGradient gradient(rect.center(), -90);
    gradient.setColorAt(0.0, gradEnd);
    gradient.setColorAt(1.0, gradStart);

    painter.setPen(QPen(QBrush(gradient), penWidth, Qt::SolidLine, Qt::RoundCap));
    painter.drawArc(rect, startAngle, spanAngle);

    // ===== 内圈文字 =====
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor("#ffffff"));  // 白色填充中心区域
    QRectF innerRect = rect.adjusted(penWidth, penWidth, -penWidth, -penWidth);
    painter.drawEllipse(innerRect);

    painter.setPen(m_progressColor);
    QFont font = painter.font();
    font.setPixelSize(side / 5);
    font.setBold(true);
    painter.setFont(font);
    painter.drawText(innerRect, Qt::AlignCenter, m_innerText);

    // ===== 小字标注 =====
    painter.setPen(QColor("#9ca3af"));
    QFont smallFont = font;
    smallFont.setPixelSize(side / 10);
    smallFont.setBold(false);
    painter.setFont(smallFont);

    // 在正圆下方显示"正确率"小字
    QRectF labelRect(0, height() * 0.68, width(), height() * 0.15);
    painter.drawText(labelRect, Qt::AlignCenter, "正确率");
}
