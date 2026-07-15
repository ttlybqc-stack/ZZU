#ifndef FLOWLAYOUT_H
#define FLOWLAYOUT_H

#include <QLayout>
#include <QStyle>

// FlowLayout 类 — Qt 流式布局
// 功能：
//   1. 子控件从左到右排列，一行放不下时自动换行
//   2. 支持水平和垂直间距设置
//   3. 支持动态添加/移除子控件
//   4. 放在 QScrollArea 中使用时，能正确计算高度，配合滚动条
// 特点：
//   - 继承自 QLayout，是自定义布局管理器
//   - 子控件大小固定（使用 sizeHint），不支持拉伸
//   - 常用于卡片列表、标签云等场景
class FlowLayout : public QLayout
{
public:
    // 构造函数
    // 参数：
    //   parent    — 父窗口指针（布局会自动成为父窗口的布局）
    //   margin    — 布局外边距（默认为 -1，使用系统默认值）
    //   hSpacing  — 水平间距（默认为 -1，使用系统默认值）
    //   vSpacing  — 垂直间距（默认为 -1，使用系统默认值）
    explicit FlowLayout(QWidget *parent = nullptr, int margin = -1, int hSpacing = -1, int vSpacing = -1);

    // 析构函数
    // 行为：释放所有子控件和布局项
    ~FlowLayout();

    // 添加布局项
    // 参数：item — 要添加的布局项
    // 行为：将布局项添加到内部列表中
    void addItem(QLayoutItem *item) override;

    // 获取水平间距
    // 返回：水平间距值
    int horizontalSpacing() const;

    // 获取垂直间距
    // 返回：垂直间距值
    int verticalSpacing() const;

    // 获取布局的扩展方向
    // 返回：空（FlowLayout 不扩展）
    Qt::Orientations expandingDirections() const override;

    // 是否支持高度随宽度变化
    // 返回：true（FlowLayout 需要根据宽度计算高度）
    bool hasHeightForWidth() const override;

    // 根据宽度计算高度
    // 参数：width — 布局宽度
    // 返回：对应的高度
    int heightForWidth(int) const override;

    // 获取子控件数量
    // 返回：子控件数量
    int count() const override;

    // 获取指定索引的布局项
    // 参数：index — 索引位置
    // 返回：布局项指针（超出范围返回 nullptr）
    QLayoutItem *itemAt(int index) const override;

    // 获取最小尺寸
    // 返回：所有子控件最小尺寸的最大值加上边距
    QSize minimumSize() const override;

    // 设置布局几何
    // 参数：rect — 布局区域矩形
    // 行为：重新排列所有子控件
    void setGeometry(const QRect &rect) override;

    // 获取布局大小提示
    // 返回：最小尺寸
    QSize sizeHint() const override;

    // 移除指定索引的布局项
    // 参数：index — 索引位置
    // 返回：被移除的布局项指针（超出范围返回 nullptr）
    QLayoutItem *takeAt(int index) override;

    // 清空所有子控件
    // 行为：移除并删除所有子控件和布局项
    void clear();

private:
    // 实际执行布局计算
    // 参数：
    //   rect     — 布局区域矩形
    //   testOnly — 是否仅测试（不实际设置控件位置）
    // 返回：布局所需的高度
    int doLayout(const QRect &rect, bool testOnly) const;

    // 智能间距计算
    // 参数：pm — 像素度量类型（水平或垂直间距）
    // 返回：间距值（如果父窗口是控件则使用控件样式，否则使用父布局间距）
    int smartSpacing(QStyle::PixelMetric pm) const;

    // 子控件列表
    QList<QLayoutItem *> m_itemList;

    // 水平和垂直间距（-1 表示使用系统默认值）
    int m_hSpace;
    int m_vSpace;
};

#endif // FLOWLAYOUT_H