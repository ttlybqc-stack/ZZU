# 单词闪卡视图设计

## 目标

在现有 QTableWidget 表格视图基础上，新增闪卡网格视图，用户可一键切换。保留所有现有功能（搜索、分页、AI 例句、打卡等）。

## 交互设计

| 操作 | 行为 |
|---|---|
| 点击切换按钮 | 表格 ↔ 闪卡视图交替 |
| 单击卡片 | 翻转显示释义（正面↔背面） |
| 双击卡片 | 弹出详情窗口（含 AI 例句、发音） |
| 搜索/换页 | 两种视图同步更新 |

## 新增文件

### `flowlayout.h` / `flowlayout.cpp`

Qt 官方 FlowLayout 示例。继承 QLayout，实现子控件的自动换行排列。

- `addItem()` / `removeItem()` 标准布局接口
- `doLayout()` 根据容器宽度逐行排列，放不下就换行
- `heightForWidth()` 返回当前宽度下的总高度

### `flashcard.h` / `flashcard.cpp`

单张闪卡 Widget，继承 QFrame。

- 构造函数接收 `Word` 结构体，初始化正反面 UI
- 正面：英文单词（20px 加粗 #1e3a8a）+ 等级标签（右上角）
- 背面：音标（13px 灰色）+ 中文释义（16px）
- 固定尺寸 160×200，圆角 14px
- 点击切换正反面（`setVisible()`）
- 双击发出 `doubleClicked(int id)` 信号

## 改动文件

### `mainwindow.ui`
- 新增 `viewToggleBtn`（QPushButton）切换按钮
- 新增 `cardScrollArea`（QScrollArea）卡片容器，初始隐藏

### `mainwindow.h`
- 新增槽：`onToggleView()`、`onCardDoubleClicked(int id)`
- 新增函数：`populateCards(const QVector<Word> &words)`
- 新增成员：FlowLayout、当前视图模式枚举

### `mainwindow.cpp`
- 视图切换时交替 `cardScrollArea↔tableWidget` 的 `setVisible()`
- `populateCards()` 清空旧卡片，遍历 words 创建 FlashCard 加入 FlowLayout
- 切换后自动调用 `populateCards()` 同步数据

### `CMakeLists.txt`
- 添加 `flowlayout.h/.cpp`、`flashcard.h/.cpp`

## 不改变的部分

- 数据库操作、搜索、分页逻辑完全不变
- 详情弹窗（onTableCellClicked）完全不变
- 打卡、导入词库、API Key 管理完全不变
