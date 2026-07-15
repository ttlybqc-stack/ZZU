#include "circularprogress.h"
#include <QPainter>
#include <QRadialGradient>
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
    painter.setRenderHint(QPainter::SmoothPixmapTransform);

    int side = qMin(width(), height());
    int penWidth = qMax(side / 8, 10);
    int margin = penWidth / 2 + 4;
    QRectF rect(margin, margin, side - margin * 2, side - margin * 2);

    // ===== 外圈阴影（光晕效果） =====
    QRectF shadowRect = rect.adjusted(-6, -6, 6, 6);
    QRadialGradient glowGradient(shadowRect.center(), shadowRect.width() / 2);
    QColor glowColor = m_progressColor;
    glowColor.setAlpha(30);
    glowGradient.setColorAt(0.0, glowColor);
    glowColor.setAlpha(0);
    glowGradient.setColorAt(1.0, glowColor);
    painter.setPen(Qt::NoPen);
    painter.setBrush(glowGradient);
    painter.drawEllipse(shadowRect);

    // ===== 背景圆环 =====
    painter.setPen(QPen(QColor("#e8eaf0"), penWidth, Qt::SolidLine, Qt::RoundCap));
    painter.setBrush(Qt::NoBrush);
    painter.drawArc(rect, 0, 360 * 16);

    // ===== 进度圆环（从12点钟方向开始，顺时针） =====
    int startAngle = 90 * 16;
    int spanAngle = -m_percentage * 360.0 / 100.0 * 16;

    // 使用渐变色增强视觉效果
    QColor gradStart = m_progressColor;
    QColor gradEnd = m_progressColor.lighter(140);
    QConicalGradient gradient(rect.center(), -90);
    gradient.setColorAt(0.0, gradEnd);
    gradient.setColorAt(0.4, m_progressColor);
    gradient.setColorAt(1.0, gradStart);

    painter.setPen(QPen(QBrush(gradient), penWidth, Qt::SolidLine, Qt::RoundCap));

    // 如果进度 > 0 才画弧
    if (m_percentage > 0) {
        painter.drawArc(rect, startAngle, spanAngle);
    }

    // ===== 内圈填充（柔和的径向渐变，模拟凹凸感） =====
    QRectF innerRect = rect.adjusted(penWidth * 0.5, penWidth * 0.5,
                                     -penWidth * 0.5, -penWidth * 0.5);

    QRadialGradient innerGrad(innerRect.center(), innerRect.width() / 2);
    innerGrad.setColorAt(0.0, QColor("#ffffff"));
    innerGrad.setColorAt(0.85, QColor("#ffffff"));
    innerGrad.setColorAt(1.0, QColor("#f1f4f9"));

    painter.setPen(Qt::NoPen);
    painter.setBrush(innerGrad);
    painter.drawEllipse(innerRect);

    // ===== 百分比文字 =====
    QColor textColor = m_percentage >= 50 ? m_progressColor : m_progressColor.darker(120);
    painter.setPen(textColor);
    QFont font = painter.font();
    font.setPixelSize(side / 5);
    font.setBold(true);
    painter.setFont(font);
    painter.drawText(innerRect, Qt::AlignCenter, m_innerText);

    // ===== 小字标注 =====
    painter.setPen(QColor("#94a3b8"));
    QFont smallFont = font;
    smallFont.setPixelSize(qMax(side / 11, 10));
    smallFont.setBold(false);
    painter.setFont(smallFont);

    // 在正圆下方显示"正确率"小字
    QRectF labelRect(0, height() * 0.70, width(), height() * 0.12);
    painter.drawText(labelRect, Qt::AlignCenter, "正确率");
}
