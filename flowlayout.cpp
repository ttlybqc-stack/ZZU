#include "flowlayout.h"
#include <QWidget>

// ================================================================================
// 构造函数与析构函数
// ================================================================================

// 构造函数
// 参数：
//   parent    — 父窗口指针（布局会自动成为父窗口的布局）
//   margin    — 布局外边距（默认为 -1，使用系统默认值）
//   hSpacing  — 水平间距（默认为 -1，使用系统默认值）
//   vSpacing  — 垂直间距（默认为 -1，使用系统默认值）
// 行为：设置布局外边距，保存水平和垂直间距
FlowLayout::FlowLayout(QWidget *parent, int margin, int hSpacing, int vSpacing)
    : QLayout(parent), m_hSpace(hSpacing), m_vSpace(vSpacing)
{
    // 设置布局外边距（如果 margin >= 0，否则使用系统默认值）
    setContentsMargins(margin, margin, margin, margin);
}

// 析构函数
// 行为：释放所有子控件和布局项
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

// 添加布局项
// 参数：item — 要添加的布局项
// 行为：将布局项添加到内部列表末尾
void FlowLayout::addItem(QLayoutItem *item)
{
    m_itemList.append(item);
}

// 获取水平间距
// 返回：水平间距值
// 逻辑：如果 m_hSpace >= 0 使用设置值，否则使用系统默认值
int FlowLayout::horizontalSpacing() const
{
    if (m_hSpace >= 0) {
        return m_hSpace;
    } else {
        return smartSpacing(QStyle::PM_LayoutHorizontalSpacing);
    }
}

// 获取垂直间距
// 返回：垂直间距值
// 逻辑：如果 m_vSpace >= 0 使用设置值，否则使用系统默认值
int FlowLayout::verticalSpacing() const
{
    if (m_vSpace >= 0) {
        return m_vSpace;
    } else {
        return smartSpacing(QStyle::PM_LayoutVerticalSpacing);
    }
}

// 获取子控件数量
// 返回：子控件数量
int FlowLayout::count() const
{
    return m_itemList.size();
}

// 获取指定索引的布局项
// 参数：index — 索引位置
// 返回：布局项指针（超出范围返回 nullptr）
QLayoutItem *FlowLayout::itemAt(int index) const
{
    return m_itemList.value(index);
}

// 移除指定索引的布局项
// 参数：index — 索引位置
// 返回：被移除的布局项指针（超出范围返回 nullptr）
// 注意：调用者负责释放返回的布局项
QLayoutItem *FlowLayout::takeAt(int index)
{
    if (index >= 0 && index < m_itemList.size())
        return m_itemList.takeAt(index);
    return nullptr;
}

// ================================================================================
// 布局属性
// ================================================================================

// 获取布局的扩展方向
// 返回：空（FlowLayout 不扩展，子控件大小固定）
Qt::Orientations FlowLayout::expandingDirections() const
{
    return {};
}

// 是否支持高度随宽度变化
// 返回：true（FlowLayout 需要根据宽度计算高度）
bool FlowLayout::hasHeightForWidth() const
{
    return true;
}

// 根据宽度计算高度
// 参数：width — 布局宽度
// 返回：对应的高度
// 行为：调用 doLayout 进行计算，但不实际设置控件位置
int FlowLayout::heightForWidth(int width) const
{
    int height = doLayout(QRect(0, 0, width, 0), true);
    return height;
}

// 设置布局几何
// 参数：rect — 布局区域矩形
// 行为：调用父类设置几何，然后调用 doLayout 排列子控件
void FlowLayout::setGeometry(const QRect &rect)
{
    QLayout::setGeometry(rect);
    doLayout(rect, false);
}

// 获取布局大小提示
// 返回：最小尺寸
QSize FlowLayout::sizeHint() const
{
    return minimumSize();
}

// 获取最小尺寸
// 返回：所有子控件最小尺寸的最大值加上边距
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

// 实际执行布局计算
// 参数：
//   rect     — 布局区域矩形
//   testOnly — 是否仅测试（true=不实际设置控件位置，false=实际设置）
// 返回：布局所需的高度
// 算法：
//   1. 从左到右排列子控件
//   2. 如果当前行放不下，换行到下一行
//   3. 每行高度取该行最高控件的高度
int FlowLayout::doLayout(const QRect &rect, bool testOnly) const
{
    int left, top, right, bottom;

    // 获取布局外边距
    getContentsMargins(&left, &top, &right, &bottom);

    // 计算有效区域（减去外边距）
    QRect effectiveRect = rect.adjusted(+left, +top, -right, -bottom);

    int x = effectiveRect.x();  // 当前 X 位置（行首）
    int y = effectiveRect.y();  // 当前 Y 位置（当前行顶部）
    int lineHeight = 0;         // 当前行最高控件的高度

    // 遍历所有子控件
    for (QLayoutItem *item : m_itemList) {
        const QWidget *wid = item->widget();

        // 获取水平间距
        int spaceX = horizontalSpacing();
        if (spaceX == -1 && wid) {
            // 使用控件样式的水平间距
            spaceX = wid->style()->layoutSpacing(
                QSizePolicy::PushButton, QSizePolicy::PushButton, Qt::Horizontal);
        }

        // 获取垂直间距
        int spaceY = verticalSpacing();
        if (spaceY == -1 && wid) {
            // 使用控件样式的垂直间距
            spaceY = wid->style()->layoutSpacing(
                QSizePolicy::PushButton, QSizePolicy::PushButton, Qt::Vertical);
        }

        // 计算下一个控件的 X 位置
        int nextX = x + item->sizeHint().width() + spaceX;

        // 如果下一个控件超出当前行宽度，换行
        if (nextX - spaceX > effectiveRect.right() && lineHeight > 0) {
            x = effectiveRect.x();      // 重置 X 到行首
            y = y + lineHeight + spaceY;  // Y 下移到下一行
            nextX = x + item->sizeHint().width() + spaceX;
            lineHeight = 0;            // 重置行高
        }

        // 如果不是仅测试，设置控件位置
        if (!testOnly)
            item->setGeometry(QRect(QPoint(x, y), item->sizeHint()));

        // 更新当前 X 位置
        x = nextX;

        // 更新当前行最高高度
        lineHeight = qMax(lineHeight, item->sizeHint().height());
    }

    // 返回布局所需的总高度
    return y + lineHeight - rect.y() + bottom;
}

// 智能间距计算
// 参数：pm — 像素度量类型（水平或垂直间距）
// 返回：间距值
// 逻辑：
//   1. 如果父对象为空，返回 -1
//   2. 如果父对象是控件，使用控件样式的间距
//   3. 如果父对象是布局，使用父布局的间距
int FlowLayout::smartSpacing(QStyle::PixelMetric pm) const
{
    QObject *parent = this->parent();

    if (!parent) {
        return -1;
    } else if (parent->isWidgetType()) {
        // 父对象是控件，使用控件样式的间距
        QWidget *pw = static_cast<QWidget *>(parent);
        return pw->style()->pixelMetric(pm, nullptr, pw);
    } else {
        // 父对象是布局，使用父布局的间距
        return static_cast<QLayout *>(parent)->spacing();
    }
}

// ================================================================================
// 扩展功能：清空布局
// ================================================================================

// 清空所有子控件
// 行为：移除并删除所有子控件和布局项
void FlowLayout::clear()
{
    QLayoutItem *item;

    // 循环移除并删除所有布局项
    while ((item = takeAt(0))) {
        // 如果布局项包含控件，先删除控件
        if (item->widget())
            item->widget()->deleteLater();

        // 删除布局项本身
        delete item;
    }
}