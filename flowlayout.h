// ================================================================================
// 文件：flowlayout.h
// 功能：流式布局管理器的头文件声明
// 所属：Qt 6.5 英语词汇学习应用 — 自定义控件层
// 概述：
//   FlowLayout 是一个自定义 QLayout 子类，实现类似 CSS Flexbox /
//   flex-wrap: wrap 风格的流式布局。子控件从左到右排列，
//   当一行放不下时自动换到下一行。
//   适用于卡片列表、标签云、搜索结果网格等需要自适应换行的场景。
//   当放置在 QScrollArea 中使用时，能正确计算高度并配合滚动条。
// ================================================================================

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
//   5. 支持 hasHeightForWidth 和 heightForWidth，使布局高度自动适应宽度变化
// 特点：
//   - 继承自 QLayout，是自定义布局管理器
//   - 子控件大小固定（使用 sizeHint），不支持拉伸
//   - 常用于卡片列表、标签云等场景
// 核心算法（doLayout）：
//   1. 从左上角开始，取第一个控件放到 (x, y)
//   2. 计算 nextX = x + 控件宽度 + 水平间距
//   3. 如果 nextX 超出布局右边界 → 换行：x 回到左边，y += 行高 + 垂直间距
//   4. 如果 nextX 未超出 → 继续当前行
//   5. 每行高度取该行最高控件的高度
class FlowLayout : public QLayout
{
public:
    // 构造函数
    // 参数：
    //   parent    — 父窗口指针（布局会自动成为父窗口的布局）
    //   margin    — 布局外边距（默认为 -1，使用系统默认值）
    //   hSpacing  — 水平间距（默认为 -1，使用系统默认值）
    //   vSpacing  — 垂直间距（默认为 -1，使用系统默认值）
    // 【核心逻辑】设置外边距并保存间距参数
    explicit FlowLayout(QWidget *parent = nullptr, int margin = -1, int hSpacing = -1, int vSpacing = -1);

    // 析构函数
    // 【核心逻辑】循环调用 takeAt(0) 释放所有子控件和布局项
    ~FlowLayout();

    // 添加布局项
    // 参数：item — 要添加的布局项（由 addWidget 等间接调用）
    // 【核心逻辑】将布局项追加到内部 m_itemList 列表末尾
    void addItem(QLayoutItem *item) override;

    // 获取水平间距
    // 返回：水平间距值
    // 【核心逻辑】若 m_hSpace >= 0 返回设定值，否则调用 smartSpacing 取系统默认
    int horizontalSpacing() const;

    // 获取垂直间距
    // 返回：垂直间距值
    // 【核心逻辑】若 m_vSpace >= 0 返回设定值，否则调用 smartSpacing 取系统默认
    int verticalSpacing() const;

    // 获取布局的扩展方向
    // 返回：空 Orientations（FlowLayout 中子控件大小固定，不扩展）
    Qt::Orientations expandingDirections() const override;

    // 是否支持高度随宽度变化
    // 返回：true（FlowLayout 高度取决于可用宽度，因此需要实现 heightForWidth）
    bool hasHeightForWidth() const override;

    // 根据宽度计算布局所需高度
    // 参数：width — 可用布局宽度
    // 返回：该宽度下布局所需的高度
    // 【核心逻辑】调用 doLayout(QRect, true) 进行模拟布局计算（testOnly=true）
    int heightForWidth(int) const override;

    // 获取子控件数量
    // 返回：m_itemList 的大小
    int count() const override;

    // 获取指定索引的布局项
    // 参数：index — 索引位置
    // 返回：布局项指针（超出范围返回 nullptr）
    QLayoutItem *itemAt(int index) const override;

    // 获取最小尺寸
    // 返回：所有子控件最小尺寸的最大值加上边距
    // 【核心逻辑】遍历所有子控件，取最小尺寸的最大值，加上外边距
    QSize minimumSize() const override;

    // 设置布局几何（核心方法）
    // 参数：rect — 分配给布局的矩形区域
    // 【核心逻辑】调用父类 setGeometry 然后调用 doLayout(rect, false) 实际排列子控件
    void setGeometry(const QRect &rect) override;

    // 获取布局大小提示
    // 返回：minimumSize()（FlowLayout 的大小提示就是最小尺寸）
    QSize sizeHint() const override;

    // 移除指定索引的布局项
    // 参数：index — 索引位置
    // 返回：被移除的布局项指针（超出范围返回 nullptr）
    // 注意：调用者负责释放返回的布局项
    QLayoutItem *takeAt(int index) override;

    // 清空所有子控件
    // 【核心逻辑】循环移除并删除所有布局项及其中的控件（通过 deleteLater 安全删除）
    void clear();

private:
    // 实际执行布局计算的核心算法
    // 参数：
    //   rect     — 布局区域矩形
    //   testOnly — true=仅计算高度不设置位置，false=实际设置子控件位置
    // 返回：布局所需的总高度
    // 【核心逻辑】
    //   1. 获取外边距，计算有效区域
    //   2. 初始化 x=有效区域左边界, y=有效区域上边界, lineHeight=0
    //   3. 遍历所有子控件：
    //      a. 计算 nextX = x + 控件宽度 + 水平间距
    //      b. 若 nextX 超出右边界且 lineHeight > 0：换行（x 回左，y += lineHeight+间距）
    //      c. 若非 testOnly：调用 item->setGeometry() 设置控件位置
    //      d. 更新 x = nextX
    //      e. 更新 lineHeight = max(lineHeight, 控件高度)
    //   4. 返回 y + lineHeight - rect.y() + 底部边距
    int doLayout(const QRect &rect, bool testOnly) const;

    // 智能间距计算
    // 参数：pm — 像素度量类型（水平或垂直间距）
    // 返回：间距值
    // 【核心逻辑】
    //   1. 若父对象为空 → 返回 -1
    //   2. 若父对象是 QWidget → 使用控件的 style()->pixelMetric()
    //   3. 若父对象是 QLayout → 使用父布局的 spacing()
    int smartSpacing(QStyle::PixelMetric pm) const;

    // 子控件布局项列表
    QList<QLayoutItem *> m_itemList;

    // 水平和垂直间距（-1 表示使用系统默认值）
    int m_hSpace;
    int m_vSpace;
};

#endif // FLOWLAYOUT_H
