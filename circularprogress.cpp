// ================================================================================
// 文件：circularprogress.cpp
// 功能：环形进度条组件的实现
// 所属：Qt 6.5 英语词汇学习应用 — 自定义控件层
// 概述：
//   通过 paintEvent 中 QPainter 逐层绘制环形进度条。
//   绘制层次（从外到内）：
//     第 1 层：外圈光晕（QRadialGradient 径向渐变，进度色 → 透明）
//     第 2 层：灰色背景圆环（使用 drawArc 绘制整圆，表示未完成部分）
//     第 3 层：锥形渐变进度弧（QConicalGradient，从 12 点方向顺时针）
//     第 4 层：内圈填充（径向渐变白 → 浅灰，模拟凹凸 3D 效果）
//     第 5 层：百分比大号文字（颜色随进度变色：>=50% 进度色，<50% 深色）
//     第 6 层："正确率"小字标注（灰色 #94a3b8）
//   坐标系统：Qt 绘制角度中，0° = 3 点钟方向，正值为逆时针。
//   本组件从 12 点钟方向（90°）开始，使用负角度实现顺时针绘制。
// ================================================================================

#include "circularprogress.h"
#include <QPainter>
#include <QRadialGradient>
#include <QPainterPath>

// 【功能】构造函数
// 【参数】parent — 父窗口指针
// 【核心逻辑】设置最小尺寸为 140x140，确保圆环有足够的绘制空间
CircularProgress::CircularProgress(QWidget *parent)
    : QWidget(parent)
{
    // 最小 140x140，确保圆环 + 光晕 + 文字有足够空间
    setMinimumSize(140, 140);
}

// 【功能】设置进度百分比
// 【参数】percent — 百分比值（0-100）
// 【核心逻辑】
//   1. 使用 qBound(0, percent, 100) 将值 clamp 到 [0, 100] 范围
//   2. 更新 m_percentage
//   3. 调用 update() 触发重绘
void CircularProgress::setPercentage(int percent)
{
    m_percentage = qBound(0, percent, 100);  // clamp 到有效范围
    update();                                  // 触发 paintEvent
}

// 【功能】设置内圈文字
// 【参数】text — 显示在圆环中心的文字（如 "80%"）
// 【核心逻辑】更新 m_innerText 并触发重绘
void CircularProgress::setInnerText(const QString &text)
{
    m_innerText = text;
    update();
}

// 【功能】设置进度颜色
// 【参数】color — 进度弧的颜色
// 【核心逻辑】更新 m_progressColor 并触发重绘（同时影响光晕和文字颜色）
void CircularProgress::setProgressColor(const QColor &color)
{
    m_progressColor = color;
    update();
}

// 【功能】自定义绘制 — 核心绘制逻辑
// 【核心逻辑】逐层绘制，从外到内共 6 层：
//
//   第 1 层 — 外圈光晕效果：
//     使用 QRadialGradient 径向渐变，从圆心向外扩散。
//     内圈：进度色 30 alpha（半透明光晕），外圈：完全透明。
//     填充一个比圆环稍大的椭圆，营造发光感。
//
//   第 2 层 — 灰色背景圆环：
//     使用纯色 QColor("#e8eaf0") 绘制完整的 360° 圆弧，
//     表示未完成的进度部分。线宽 = side / 8（最小 10px）。
//     使用 RoundCap 圆头端点，使圆环两端平滑。
//
//   第 3 层 — 锥形渐变进度弧：
//     使用 QConicalGradient 锥形渐变，从 -90°（12 点方向）开始，
//     颜色从亮色 → 原色 → 亮色渐变，增强视觉层次。
//     startAngle = 90 * 16（12 点钟方向，Qt 角度单位 = 1/16°）
//     spanAngle = -percentage / 100 * 360 * 16（负值 = 顺时针）
//     仅当 m_percentage > 0 时绘制（避免绘制 0 长度弧线）。
//
//   第 4 层 — 内圈填充（模拟凹凸感）：
//     计算内圈矩形（比圆环内缩半个线宽），
//     使用径向渐变填充：中心白色 → 85% 白色 → 100% 浅灰 (#f1f4f9)，
//     制造从中心到边缘的柔和过渡，增强立体凹凸视觉效果。
//
//   第 5 层 — 百分比大号文字：
//     文字颜色随百分比变化：
//       >= 50%：使用进度色本身（如绿色），表示良好
//       < 50%：使用进度色的 darker(120)（如深红），表示需努力
//     字体大小 = side / 5，加粗，居中对齐。
//
//   第 6 层 — "正确率"小字标注：
//     灰色 (#94a3b8)，小号字体（side / 11，最小 10px），不加粗。
//     固定在控件下方约 70% 位置。
void CircularProgress::paintEvent(QPaintEvent * /*event*/)
{
    QPainter painter(this);
    // 开启抗锯齿 + 平滑像素变换，使圆环边缘平滑
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);

    // 取宽和高的较小值作为正方形边长
    int side = qMin(width(), height());

    // 计算线宽：side 的 1/8，最小 10px
    int penWidth = qMax(side / 8, 10);

    // 边距：半个线宽 + 4px 额外空间（用于光晕）
    int margin = penWidth / 2 + 4;

    // 圆环绘制区域的矩形（正方形，居中）
    QRectF rect(margin, margin, side - margin * 2, side - margin * 2);

    // ===== 第 1 层：外圈光晕效果 =====
    // 在圆环外围扩大 6px 的区域绘制径向渐变光晕
    QRectF shadowRect = rect.adjusted(-6, -6, 6, 6);  // 向外扩大 6px
    QRadialGradient glowGradient(shadowRect.center(), shadowRect.width() / 2);

    // 光晕颜色：从进度色（30 alpha）渐变到完全透明
    QColor glowColor = m_progressColor;
    glowColor.setAlpha(30);                              // 内圈：进度色 30% 透明度
    glowGradient.setColorAt(0.0, glowColor);
    glowColor.setAlpha(0);                               // 外圈：完全透明
    glowGradient.setColorAt(1.0, glowColor);

    painter.setPen(Qt::NoPen);
    painter.setBrush(glowGradient);
    painter.drawEllipse(shadowRect);                     // 绘制光晕椭圆

    // ===== 第 2 层：灰色背景圆环 =====
    // 使用浅灰色绘制完整圆环作为未完成部分的背景
    // Qt::RoundCap 圆头端点使弧的两端为圆形，视觉更友好
    painter.setPen(QPen(QColor("#e8eaf0"), penWidth, Qt::SolidLine, Qt::RoundCap));
    painter.setBrush(Qt::NoBrush);
    painter.drawArc(rect, 0, 360 * 16);                  // 绘制完整的 360° 弧（整圆）

    // ===== 第 3 层：锥形渐变进度弧 =====
    // 起始角度：90 * 16 = 12 点钟方向（Qt 中 0°=3点，90°=6点...需要特殊映射）
    // 实际上 Qt 的 0° 是 3 点钟，90° 是 6 点，而 drawArc 中 startAngle=90*16 对应 6 点
    // 但这里通过锥形渐变的 -90° 起始，结合视觉上从 12 点开始
    int startAngle = 90 * 16;     // 从 12 点方向开始（Qt 坐标）
    int spanAngle = -m_percentage * 360.0 / 100.0 * 16;  // 负值 = 顺时针方向

    // 创建锥形渐变：起始角度 -90°（12 点方向）
    QColor gradStart = m_progressColor;
    QColor gradEnd = m_progressColor.lighter(140);       // 亮 140% 的浅色
    QConicalGradient gradient(rect.center(), -90);        // 锥形渐变中心在圆心，起始 -90°
    gradient.setColorAt(0.0, gradEnd);                    // 起始：亮色
    gradient.setColorAt(0.4, m_progressColor);            // 40%：原色
    gradient.setColorAt(1.0, gradStart);                  // 结束：原色

    painter.setPen(QPen(QBrush(gradient), penWidth, Qt::SolidLine, Qt::RoundCap));

    // 仅当进度 > 0 时才绘制进度弧（避免绘制无效的 0 长度弧线）
    if (m_percentage > 0) {
        painter.drawArc(rect, startAngle, spanAngle);
    }

    // ===== 第 4 层：内圈填充（模拟凹凸感） =====
    // 内圈矩形：比圆环内缩半个线宽，留出圆环的绘制空间
    QRectF innerRect = rect.adjusted(penWidth * 0.5, penWidth * 0.5,
                                     -penWidth * 0.5, -penWidth * 0.5);

    // 径向渐变：从中心白色向外渐变到浅灰色
    QRadialGradient innerGrad(innerRect.center(), innerRect.width() / 2);
    innerGrad.setColorAt(0.0, QColor("#ffffff"));        // 中心：纯白
    innerGrad.setColorAt(0.85, QColor("#ffffff"));       // 85% 处：仍为白色（平滑过渡）
    innerGrad.setColorAt(1.0, QColor("#f1f4f9"));        // 边缘：浅灰蓝

    painter.setPen(Qt::NoPen);
    painter.setBrush(innerGrad);
    painter.drawEllipse(innerRect);                       // 绘制内圈实心圆

    // ===== 第 5 层：百分比大号文字 =====
    // 文字颜色：>= 50% 使用进度色本身，< 50% 使用加深 120% 的暗色
    QColor textColor = m_percentage >= 50 ? m_progressColor : m_progressColor.darker(120);
    painter.setPen(textColor);

    // 字体设置：大小为 side 的 1/5，加粗
    QFont font = painter.font();
    font.setPixelSize(side / 5);
    font.setBold(true);
    painter.setFont(font);

    // 在内圈矩形中居中绘制百分比文字（如 "80%"）
    painter.drawText(innerRect, Qt::AlignCenter, m_innerText);

    // ===== 第 6 层："正确率"小字标注 =====
    painter.setPen(QColor("#94a3b8"));                   // 灰色文字

    // 小号字体：side / 11，最小 10px，不加粗
    QFont smallFont = font;
    smallFont.setPixelSize(qMax(side / 11, 10));
    smallFont.setBold(false);
    painter.setFont(smallFont);

    // 在控件下方约 70% 处居中绘制"正确率"标注文字
    QRectF labelRect(0, height() * 0.70, width(), height() * 0.12);
    painter.drawText(labelRect, Qt::AlignCenter, "正确率");
}
