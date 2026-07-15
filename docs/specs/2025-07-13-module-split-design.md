# 模块拆分设计

**日期**: 2025-07-13  
**目标**: 提升代码可维护性，适度拆分职责过重的文件

## 拆分方案

### databasemanager (582行) → 拆为 3 部分

| 文件 | 职责 |
|------|------|
| `databasemanager.h/cpp` | 保留，仅负责数据库连接(`connect`)和建表(`createTables`) |
| `wordmanager.h/cpp` | 词库管理：导入JSON、搜索、分页、打卡 |
| `usermanager.h/cpp` | 用户管理：注册、登录、学习记录 |

### mainwindow (967行) → 拆出 1 部分

| 文件 | 职责 |
|------|------|
| `mainwindow.h/cpp/ui` | 精简，保留表格展示、搜索绑定、分页控制、统计栏 |
| `worddetaildialog.h/cpp` | 单词详情弹窗：显示单词信息、翻转卡片、AI例句、认识/不认识按钮 |

### 不动

`aiservice`、`logindialog`、`flashcard`、`flowlayout` — 职责单一，不拆。

## 依赖关系

```
wordmanager ──→ databasemanager (拿 QSqlDatabase)
usermanager ──→ databasemanager (拿 QSqlDatabase)
worddetaildialog ──→ wordmanager + usermanager + aiservice
mainwindow ──→ wordmanager + usermanager + worddetaildialog
```

## 文件结构（平铺，不分子目录）
