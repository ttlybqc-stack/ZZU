// ================================================================================
// 文件：flowlayout.cpp
// 功能：流式布局管理器的实现
// 所属：Qt 6.5 英语词汇学习应用 — 自定义控件层
// 概述：
//   实现自定义 QLayout 子类 FlowLayout 的全部布局逻辑。
//   核心算法在 doLayout() 中：从左到右逐行排列子控件，
//   超出可用宽度时自动换行，每行高度取该行最高控件的高度。
//   关键设计：
//   - hasHeightForWidth() 返回 true：布局高度取决于宽度
//   - heightForWidth() 通过 testOnly=true 模拟布局计算高度
//   - smartSpacing() 智能选择间距来源（显式设定 > 控件样式 > 父布局默认值）
//   - clear() 使用 deleteLater 安全删除控件，避免信号/槽时序问题
// ================================================================================

#include "flowlayout.h"
#include <QWidget>

// ================================================================================
// 构造函数与析构函数
// ================================================================================

// 【功能】构造流式布局
// 【参数】
//   parent    — 父窗口指针（布局会自动成为父窗口的布局）
//   margin    — 布局外边距（默认为 -1，使用系统默认值）
//   hSpacing  — 水平间距（默认为 -1，使用系统默认值）
//   vSpacing  — 垂直间距（默认为 -1，使用系统默认值）
// 【核心逻辑】保存间距参数，设置外边距（若 margin < 0 则使用系统默认值）
FlowLayout::FlowLayout(QWidget *parent, int margin, int hSpacing, int vSpacing)
    : QLayout(parent), m_hSpace(hSpacing), m_vSpace(vSpacing)
{
    // 设置布局外边距（如果 margin >= 0 显式设定，否则使用系统默认值）
    setContentsMargins(margin, margin, margin, margin);
}

// 【功能】析构函数 — 释放所有子控件
// 【核心逻辑】循环调用 takeAt(0) 获取并删除所有布局项，
//   takeAt 将项从列表移除，delete 释放该项及其关联控件
FlowLayout::~FlowLayout()
{
    QLayoutItem *item;

    // 循环移除并删除所有布局项
    while ((item = takeAt(0)))
        delete item;
}

// ================================================================================
// 布局项管理
// ================================================================================

// 【功能】添加布局项到布局中
// 【参数】item — 要添加的布局项（由 addWidget / addLayout 间接调用）
// 【核心逻辑】将布局项追加到内部 m_itemList 列表末尾
void FlowLayout::addItem(QLayoutItem *item)
{
    m_itemList.append(item);
}

// 【功能】获取水平间距
// 【返回值】水平间距值（像素）
// 【核心逻辑】
//   若 m_hSpace >= 0（显式设定），返回设定值；
//   否则调用 smartSpacing(QStyle::PM_LayoutHorizontalSpacing) 取系统默认值
int FlowLayout::horizontalSpacing() const
{
    if (m_hSpace >= 0) {
        return m_hSpace;        // 使用显式设定值
    } else {
        return smartSpacing(QStyle::PM_LayoutHorizontalSpacing);  // 使用系统默认
    }
}

// 【功能】获取垂直间距
// 【返回值】垂直间距值（像素）
// 【核心逻辑】
//   若 m_vSpace >= 0（显式设定），返回设定值；
//   否则调用 smartSpacing(QStyle::PM_LayoutVerticalSpacing) 取系统默认值
int FlowLayout::verticalSpacing() const
{
    if (m_vSpace >= 0) {
        return m_vSpace;        // 使用显式设定值
    } else {
        return smartSpacing(QStyle::PM_LayoutVerticalSpacing);  // 使用系统默认
    }
}

// 【功能】获取子控件数量
// 【返回值】m_itemList 中的布局项数量
int FlowLayout::count() const
{
    return m_itemList.size();
}

// 【功能】获取指定索引的布局项
// 【参数】index — 索引位置
// 【返回值】布局项指针（超出范围返回 nullptr）
QLayoutItem *FlowLayout::itemAt(int index) const
{
    return m_itemList.value(index);  // QList::value 在越界时返回默认值 nullptr
}

// 【功能】移除指定索引的布局项
// 【参数】index — 索引位置
// 【返回值】被移除的布局项指针（超出范围返回 nullptr）
// 【注意】调用者负责释放返回的布局项
QLayoutItem *FlowLayout::takeAt(int index)
{
    if (index >= 0 && index < m_itemList.size())
        return m_itemList.takeAt(index);  // takeAt 移除并返回
    return nullptr;
}

// ================================================================================
// 布局属性
// ================================================================================

// 【功能】获取布局的扩展方向
// 【返回值】空 Orientations
// 【核心逻辑】FlowLayout 中子控件大小固定（使用 sizeHint），不扩展填充空间
Qt::Orientations FlowLayout::expandingDirections() const
{
    return {};  // 空集合 = 不向任何方向扩展
}

// 【功能】是否支持高度随宽度变化
// 【返回值】true
// 【核心逻辑】流式布局中，当宽度缩小时可能需要更多行，高度随之增加，
//   因此必须实现 heightForWidth 供 QScrollArea 等容器正确计算高度
bool FlowLayout::hasHeightForWidth() const
{
    return true;
}

// 【功能】根据宽度计算布局所需高度
// 【参数】width — 可用布局宽度
// 【返回值】该宽度下布局所需的总高度
// 【核心逻辑】调用 doLayout 进行模拟布局（testOnly=true），
//   仅计算不实际设置子控件位置
int FlowLayout::heightForWidth(int width) const
{
    int height = doLayout(QRect(0, 0, width, 0), true);  // testOnly=true：仅计算高度
    return height;
}

// 【功能】设置布局几何并排列子控件
// 【参数】rect — 分配给布局的矩形区域
// 【核心逻辑】
//   1. 调用父类 QLayout::setGeometry(rect) 保存布局区域
//   2. 调用 doLayout(rect, false) 实际设置所有子控件的位置和大小
void FlowLayout::setGeometry(const QRect &rect)
{
    QLayout::setGeometry(rect);   // 保存布局区域
    doLayout(rect, false);        // testOnly=false：实际排列子控件
}

// 【功能】获取布局大小提示
// 【返回值】最小尺寸
// 【核心逻辑】FlowLayout 的大小提示就是最小尺寸（不支持扩展）
QSize FlowLayout::sizeHint() const
{
    return minimumSize();
}

// 【功能】获取最小尺寸
// 【返回值】所有子控件最小尺寸的最大值加上外边距
// 【核心逻辑】
//   1. 遍历所有子控件，用 expandedTo 取最小尺寸的最大值
//   2. 加上布局的左右外边距（宽度）和上下外边距（高度）
QSize FlowLayout::minimumSize() const
{
    QSize size;

    // 遍历所有子控件，取最小尺寸的最大值
    for (const QLayoutItem *item : m_itemList)
        size = size.expandedTo(item->minimumSize());

    // 加上外边距
    const QMargins margins = contentsMargins();
    size += QSize(margins.left() + margins.right(), margins.top() + margins.bottom());

    return size;
}

// ================================================================================
// 核心布局算法
// ================================================================================

// 【功能】实际执行流式布局计算的核心算法
// 【参数】
//   rect     — 布局区域矩形（包含外边距的完整区域）
//   testOnly — true=仅计算高度不设置控件位置，false=实际设置子控件位置
// 【返回值】布局所需的总高度（包含底部外边距）
// 【核心逻辑】
//   贪心式逐行填充算法：
//   1. 初始化：获取外边距，计算有效布局区域
//   2. 初始化光标位置：(x, y) = 有效区域左上角，lineHeight = 0
//   3. 遍历每个子控件：
//      a. 获取当前子控件的 sizeHint（建议尺寸）
//      b. 计算如果放在当前行末尾的 X 坐标：nextX = x + 控件宽 + 水平间距
//      c. 判断是否需要换行：
//         条件：nextX - spaceX > 右边界 且 lineHeight > 0
//         换行：x 重置为左边界，y += lineHeight + 垂直间距，nextX 重新计算
//      d. 若 testOnly=false：调用 item->setGeometry() 设置控件实际位置
//      e. 更新 x = nextX
//      f. 更新当前行高 lineHeight = max(lineHeight, 当前控件高度)
//   4. 返回总高度 = 最后一行 y + 最后一行高度 - rect.y() + 底部外边距
//   注意：换行条件中加入 lineHeight > 0 是为了确保至少有一个控件在当前行
//   空间获取：优先使用显式设定的间距，否则使用控件样式的间距
int FlowLayout::doLayout(const QRect &rect, bool testOnly) const
{
    int left, top, right, bottom;

    // 获取布局的外边距（上下左右）
    getContentsMargins(&left, &top, &right, &bottom);

    // 计算有效布局区域（减去外边距后的可用空间）
    QRect effectiveRect = rect.adjusted(+left, +top, -right, -bottom);

    int x = effectiveRect.x();   // 当前 X 位置（当前行的起始 X）
    int y = effectiveRect.y();   // 当前 Y 位置（当前行的顶部）
    int lineHeight = 0;          // 当前行中所有控件的最大高度

    // 遍历所有子控件，逐行填充
    for (QLayoutItem *item : m_itemList) {
        const QWidget *wid = item->widget();

        // 获取水平间距：优先显式设定，兜底取控件样式
        int spaceX = horizontalSpacing();
        if (spaceX == -1 && wid) {
            // -1 表示未显式设定，从控件样式中获取
            spaceX = wid->style()->layoutSpacing(
                QSizePolicy::PushButton, QSizePolicy::PushButton, Qt::Horizontal);
        }

        // 获取垂直间距：优先显式设定，兜底取控件样式
        int spaceY = verticalSpacing();
        if (spaceY == -1 && wid) {
            spaceY = wid->style()->layoutSpacing(
                QSizePolicy::PushButton, QSizePolicy::PushButton, Qt::Vertical);
        }

        // 计算如果放在当前行末尾的 X 坐标
        int nextX = x + item->sizeHint().width() + spaceX;

        // 判断是否需要换行：
        // nextX - spaceX（不含最后间距的控件右边界）> 右边界 且 当前行有控件
        if (nextX - spaceX > effectiveRect.right() && lineHeight > 0) {
            x = effectiveRect.x();                  // X 回到行首
            y = y + lineHeight + spaceY;            // Y 下移：当前行高 + 垂直间距
            nextX = x + item->sizeHint().width() + spaceX;  // 重新计算 nextX
            lineHeight = 0;                         // 重置行高
        }

        // 如果不是仅测试模式，实际设置控件位置和大小
        if (!testOnly)
            item->setGeometry(QRect(QPoint(x, y), item->sizeHint()));

        // 更新当前 X 位置（移到下一个控件的起始位置）
        x = nextX;

        // 更新当前行的最高高度（取控件高度与当前行高的较大值）
        lineHeight = qMax(lineHeight, item->sizeHint().height());
    }

    // 返回布局所需的总高度：
    // 最后一行 y + 最后一行高度 - 区域起始 y + 底部外边距
    return y + lineHeight - rect.y() + bottom;
}

// 【功能】智能间距计算 — 根据父对象类型选择间距来源
// 【参数】pm — 像素度量类型（QStyle::PM_LayoutHorizontalSpacing 或 PM_LayoutVerticalSpacing）
// 【返回值】间距值（像素），-1 表示无父对象
// 【核心逻辑】三级优先级：
//   1. 若父对象为空 → 返回 -1
//   2. 若父对象是 QWidget（直接作为窗口的子控件）→ 使用该控件的 style()->pixelMetric()
//   3. 若父对象是 QLayout（嵌套在另一个布局中）→ 使用父布局的 spacing()
int FlowLayout::smartSpacing(QStyle::PixelMetric pm) const
{
    QObject *parent = this->parent();

    if (!parent) {
        // 没有父对象，无法确定样式
        return -1;
    } else if (parent->isWidgetType()) {
        // 父对象是控件，如 QWidget，使用控件的样式系统获取间距
        QWidget *pw = static_cast<QWidget *>(parent);
        return pw->style()->pixelMetric(pm, nullptr, pw);
    } else {
        // 父对象是另一个布局，使用该布局的默认 spacing
        return static_cast<QLayout *>(parent)->spacing();
    }
}

// ================================================================================
// 扩展功能：清空布局
// ================================================================================

// 【功能】清空所有子控件和布局项
// 【核心逻辑】
//   1. 循环调用 takeAt(0) 从列表中取出布局项
//   2. 如果布局项包含控件（widget），调用 widget->deleteLater() 安全删除
//      （deleteLater 会在事件循环下一轮才真正删除，避免信号/槽时序问题）
//   3. delete 释放布局项本身
void FlowLayout::clear()
{
    QLayoutItem *item;

    // 循环移除并删除所有布局项
    while ((item = takeAt(0))) {
        // 如果布局项包含控件，先安全删除控件
        if (item->widget())
            item->widget()->deleteLater();  // 延迟删除，避免信号/槽问题

        // 删除布局项本身
        delete item;
    }
}
