// ================================================================================
// 文件：circularprogress.h
// 功能：环形进度条组件的头文件声明
// 所属：Qt 6.5 英语词汇学习应用 — 自定义控件层
// 概述：
//   CircularProgress 是一个自定义 QWidget，通过 paintEvent 中 QPainter
//   绘制环形（圆环）进度条。用于结果页展示学习正确率等指标。
//   核心视觉特性：外圈光晕效果 → 灰色背景圆环 → 锥形渐变彩色进度弧 →
//   内圈径向渐变填充 → 百分比文字 + "正确率"小字标注。
// ================================================================================

#ifndef CIRCULARPROGRESS_H
#define CIRCULARPROGRESS_H

#include <QWidget>

// CircularProgress — 环形进度条组件
// 功能：
//   1. 通过 paintEvent 自定义绘制圆环进度条，从 12 点钟方向顺时针绘制
//   2. 支持设置百分比（0-100），超出范围自动 clamp
//   3. 支持自定义内圈文字（如 "80%"）
//   4. 支持自定义进度条颜色
//   5. 内置多层视觉效果：外圈光晕、锥形渐变、径向渐变内圈
// 继承自 QWidget，不依赖任何外部样式表
class CircularProgress : public QWidget
{
    Q_OBJECT

public:
    // 构造函数
    // 参数：parent — 父窗口指针
    // 行为：设置最小尺寸为 140x140
    explicit CircularProgress(QWidget *parent = nullptr);

    // 设置进度百分比
    // 参数：percent — 百分比值（0-100），超出范围自动 clamp
    // 行为：更新 m_percentage 并触发 repaint
    void setPercentage(int percent);

    // 设置内圈文字
    // 参数：text — 显示在圆环中心的文字（如 "80%"）
    // 行为：更新 m_innerText 并触发 repaint
    void setInnerText(const QString &text);

    // 设置进度颜色
    // 参数：color — 进度弧的颜色（同时影响光晕和文字颜色）
    // 行为：更新 m_progressColor 并触发 repaint
    void setProgressColor(const QColor &color);

protected:
    // 重写 paintEvent 实现自定义绘制
    // 【核心逻辑】
    //   1. 计算绘制区域（正方形，取宽高中较小值）
    //   2. 计算线宽（side / 8，最小 10px）
    //   3. 从外到内逐层绘制：
    //      a. 外圈光晕（径向渐变，从进度色 30 透明度到完全透明）
    //      b. 灰色背景圆环（#e8eaf0，作为进度未完成部分）
    //      c. 锥形渐变进度弧（从 12 点方向顺时针，仅进度 > 0 时绘制）
    //      d. 内圈填充（径向渐变白到浅灰，模拟凹凸感）
    //      e. 百分比文字（颜色随进度变化，使用进度色或深色）
    //      f. "正确率"小字标注
    void paintEvent(QPaintEvent *event) override;

private:
    // 进度百分比（0-100）
    int m_percentage = 0;

    // 内圈显示文字（默认 "0%"）
    QString m_innerText = "0%";

    // 进度条颜色（默认蓝色 #2563eb）
    QColor m_progressColor = QColor("#2563eb");

    // 背景圆环颜色（灰色 #e5e7eb，当前未使用，背景环直接硬编码为 #e8eaf0）
    QColor m_bgColor = QColor("#e5e7eb");
};

#endif // CIRCULARPROGRESS_H
