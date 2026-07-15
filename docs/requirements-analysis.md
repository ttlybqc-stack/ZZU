# 四六级英语词汇学习助手 — 项目需求分析文档

**版本**: 1.0  
**日期**: 2025-07-13  
**作者**: 郑小安  
**项目类型**: 基于 Qt 6.5 的 Windows 桌面应用，面向四六级英语背单词场景

---

## 目录

1. [项目概述](#1-项目概述)
2. [当前功能清单](#2-当前功能清单)
3. [系统架构](#3-系统架构)
4. [数据库设计](#4-数据库设计)
5. [功能模块划分](#5-功能模块划分)
6. [已实现功能详细说明](#6-已实现功能详细说明)
7. [待扩展功能规划](#7-待扩展功能规划)
8. [技术债务与改进点](#8-技术债务与改进点)
9. [开发环境](#9-开发环境)

---

## 1. 项目概述

### 1.1 项目简介

"英语词汇学习助手"是一款面向在校大学生的四六级英语背单词桌面应用。用户可以通过表格或闪卡形式浏览单词、搜索词库、每日打卡，并利用 AI 生成例句辅助记忆。支持登录注册，每位用户有独立的学习记录和打卡统计。

### 1.2 技术栈

| 层次 | 技术选型 |
|------|----------|
| 框架 | Qt 6.5.3（兼容 Qt 5） |
| 语言 | C++17 |
| 数据库 | SQLite（文件型，零配置） |
| AI 接口 | DeepSeek Chat API |
| 构建系统 | CMake 3.16+ |
| 编译器 | MinGW 64-bit (GCC 11.2) |
| 平台 | Windows 10/11 |

### 1.3 部署方式

Release 模式下使用 `windeployqt` 打包，生成绿色免安装文件夹，包含 exe、Qt 运行时 DLL、数据库驱动和词库文件。用户解压即可运行。

---

## 2. 当前功能清单

### 2.1 用户系统

- [x] 用户注册（用户名唯一性校验）
- [x] 用户登录（用户名+密码验证）
- [x] 记住上次登录用户名（QSettings 持久化）
- [x] 密码可见性切换（掩码/明文）
- [x] 无边框可拖拽登录窗口

### 2.2 词库浏览

- [x] 表格视图：4 列（ID、英文单词、中文释义、单词等级）
- [x] 闪卡视图：彩色卡片网格，按单词等级显示不同颜色
- [x] 表格/卡片一键切换
- [x] 实时搜索（LIKE 模糊匹配英文和中文）
- [x] 分页浏览：上一页/下一页、跳转页码、每页条数切换（10/20/50）
- [x] 单词总数统计显示

### 2.3 单词详情弹窗

- [x] 大号单词标题 + 音标显示
- [x] TTS 语音朗读（Windows PowerShell + System.Speech）
- [x] 翻转卡片：正面单词 → 背面释义
- [x] AI 生成例句（DeepSeek API）
- [x] 认识/不认识标记（写入学习记录）

### 2.4 打卡系统

- [x] 每日打卡按钮（用户维度）
- [x] 防止重复打卡（数据库 UNIQUE 约束）
- [x] 累计打卡天数显示

### 2.5 学习统计

- [x] 今日已学单词数
- [x] 已掌握单词数（累计标记"认识"的单词数）
- [x] 当前词库总单词数
- [x] 浏览进度（当前页/总页数）

### 2.6 词库导入

- [x] JSON 格式导入（数组对象，含 word/phonetic/meaning/tag）
- [x] TXT 格式导入（管道分隔：word|phonetic|meaning|tag）
- [x] 导入时替换当前词库（事务保护，失败回滚）
- [x] 文件格式自动识别（按扩展名）
- [x] 导入前确认弹窗

### 2.7 AI 集成

- [x] DeepSeek API 接口对接
- [x] API Key 输入框（主页面，密码掩码）
- [x] API Key 本地持久化（QSettings）
- [x] 环境变量+注册表双重回退机制
- [x] 异步网络请求（不阻塞 UI）

### 2.8 界面设计

- [x] 液态玻璃风格登录界面
- [x] 蓝白色系统一主题
- [x] 日期卡片（日+星期+完整日期）
- [x] 统计信息卡片
- [x] 响应式状态栏提示

---

## 3. 系统架构

### 3.1 模块结构

```
xiaoxueqi791/
├── main.cpp                  # 入口：数据库初始化 → 登录 → 主窗口
├── databasemanager.h/cpp     # 数据库连接单例 + 建表
├── wordmanager.h/cpp         # 词库 CRUD + 搜索 + 分页 + 打卡
├── usermanager.h/cpp         # 用户注册/登录 + 学习记录
├── worddetaildialog.h/cpp    # 单词详情弹窗（翻转+AI+标记）
├── aiservice.h/cpp           # DeepSeek API 异步通信
├── logindialog.h/cpp         # 登录/注册界面
├── mainwindow.h/cpp/ui       # 主窗口：表格/卡片/搜索/分页/统计
├── flashcard.h/cpp           # 单张闪卡组件
├── flowlayout.h/cpp          # 流式布局（卡片网格）
├── resources.qrc             # Qt 资源文件
├── 100.json                  # 示例词库（100个基础单词）
├── japanese_200.txt          # 日语词库（可供导入）
└── CMakeLists.txt            # CMake 构建配置
```

### 3.2 模块依赖图

```
main.cpp
├── databasemanager    ← 数据库连接（单例）
├── logindialog        ← 登录窗口
│     └── usermanager  ← 用户验证
└── mainwindow         ← 主窗口
      ├── wordmanager        ← 词库操作
      ├── usermanager        ← 学习记录
      ├── worddetaildialog   ← 详情弹窗
      │     ├── wordmanager
      │     ├── usermanager
      │     └── aiservice    ← AI 例句
      ├── flashcard          ← 闪卡组件
      └── flowlayout         ← 卡片布局
```

### 3.3 数据流

```
用户操作 → MainWindow → WordManager/UserManager → QSqlQuery → SQLite
                                                          ↑
                                     DataBaseManager::connect() 建立连接
```

---

## 4. 数据库设计

### 4.1 数据库信息

- **类型**: SQLite 3
- **文件路径**: `D:/QT/xiaoxueqi791/build/Desktop_Qt_6_5_3_MinGW_64_bit_Debug/vocabulary.db`
- **连接方式**: 默认连接（`QSqlDatabase::addDatabase("QSQLITE")`）

### 4.2 表结构

**words（单词表）**

| 列名 | 类型 | 约束 | 说明 |
|------|------|------|------|
| id | INTEGER | PRIMARY KEY AUTOINCREMENT | 单词 ID |
| word | TEXT | NOT NULL UNIQUE | 英文单词 |
| phonetic | TEXT | - | 音标 |
| meaning | TEXT | NOT NULL | 中文释义 |
| tag | TEXT | - | 单词等级标签 |

**checkins（打卡表）**

| 列名 | 类型 | 约束 | 说明 |
|------|------|------|------|
| id | INTEGER | PRIMARY KEY AUTOINCREMENT | 打卡 ID |
| user_id | INTEGER | NOT NULL | 用户 ID |
| checkin_date | TEXT | NOT NULL | 打卡日期 (yyyy-MM-dd) |
|  |  | UNIQUE(user_id, checkin_date) | 每天每人只能打卡一次 |

**users（用户表）**

| 列名 | 类型 | 约束 | 说明 |
|------|------|------|------|
| id | INTEGER | PRIMARY KEY AUTOINCREMENT | 用户 ID |
| username | TEXT | NOT NULL UNIQUE | 用户名 |
| password | TEXT | NOT NULL | 密码（明文） |

**study_log（学习记录表）**

| 列名 | 类型 | 约束 | 说明 |
|------|------|------|------|
| id | INTEGER | PRIMARY KEY AUTOINCREMENT | 记录 ID |
| user_id | INTEGER | NOT NULL | 用户 ID |
| word_id | INTEGER | NOT NULL | 单词 ID |
| is_known | INTEGER | NOT NULL | 1=认识, 0=不认识 |
| study_time | TIMESTAMP | DEFAULT CURRENT_TIMESTAMP | 学习时间 |
|  |  | FOREIGN KEY(word_id) REFERENCES words(id) | 外键关联单词表 |

---

## 5. 功能模块划分

按照"高内聚、低耦合"原则，将系统划分为以下 7 个功能模块：

### 模块 A：数据库基础层（databasemanager）

> 已实现 | 文件: `databasemanager.h/cpp`

- 单例模式管理 SQLite 连接
- 建表（4 张表：words / checkins / users / study_log）
- 连接/断开管理

### 模块 B：词库管理模块（wordmanager）

> 已实现 | 文件: `wordmanager.h/cpp`

- 单词 CRUD
- JSON / TXT 导入导出
- 模糊搜索（按英文或中文）
- 分页查询
- 每日打卡
- 今日学习统计

### 模块 C：用户管理模块（usermanager）

> 已实现 | 文件: `usermanager.h/cpp`

- 用户注册
- 用户登录验证
- 学习记录写入
- 已学/已掌握统计

### 模块 D：AI 服务模块（aiservice）

> 已实现 | 文件: `aiservice.h/cpp`

- DeepSeek API 异步请求
- Prompt 构建
- 响应 JSON 解析
- 多级 API Key 回退机制

### 模块 E：登录界面模块（logindialog）

> 已实现 | 文件: `logindialog.h/cpp`

- 登录/注册 Tab 切换
- 视觉效果（液态玻璃风格）
- 记住用户名
- 密码显隐切换

### 模块 F：主窗口模块（mainwindow）

> 已实现 | 文件: `mainwindow.h/cpp/ui`

- 表格/卡片双视图
- 搜索 + 分页
- 统计仪表盘
- 日期卡片
- API Key 管理
- 词库导入
- 状态栏

### 模块 G：单词详情模块（worddetaildialog）

> 已实现 | 文件: `worddetaildialog.h/cpp`

- 单词完整信息展示
- 翻转卡片效果
- TTS 语音朗读
- AI 例句生成
- 认识/不认识标记

### 辅助组件

| 组件 | 文件 | 说明 |
|------|------|------|
| FlashCard | `flashcard.h/cpp` | 单张闪卡，按等级配色 |
| FlowLayout | `flowlayout.h/cpp` | 流式布局，卡片网格 |

---

## 6. 已实现功能详细说明

### 6.1 启动流程

```
启动 exe
  → DataBaseManager 单例连接 SQLite
  → 创建 4 张数据表（如不存在）
  → 显示 LoginDialog（登录/注册）
  → 登录成功 → 创建 MainWindow（传入当前用户）
  → 用户关闭 → 程序退出
```

### 6.2 登录/注册

- 用户名和密码不可为空
- 注册时检查用户名唯一性
- 登录成功后，用户名写入 QSettings，下次自动回填
- 密码以明文存储（安全风险，见 8.1）

### 6.3 主界面

- 顶部：标题栏 + 日期卡片
- 打卡栏：打卡按钮 + 累计天数 + API Key 输入 + 导入按钮
- 统计栏：5 个信息卡片（词库总数、浏览进度、搜索状态、今日已学、已掌握）
- 搜索栏：搜索框 + 表格/卡片切换按钮
- 内容区：QTableWidget / QScrollArea + FlashCard
- 分页栏：页码跳转 + 上下页 + 总页数 + 每页条数

### 6.4 单词详情弹窗

- 点击表格行或双击闪卡触发
- 正面：大号英文单词 + 音标按钮（点击朗读） + "点击翻转卡片查看释义"
- 反面：中文释义标题 + 释义正文 + 等级/编号信息
- 底部：认识 / 不认识 / 翻转 / AI 生成例句 / 关闭
- AI 例句生成后弹窗高度自动扩展

### 6.5 打卡机制

- 每天每个用户只能打卡一次（UNIQUE(user_id, checkin_date)）
- INSERT OR IGNORE 保证不重复
- 打卡成功后刷新累计天数

### 6.6 词库导入

- 支持 `.json` 和 `.txt` 两种格式
- 导入 = 清空旧词库 + 导入新词库（事务保护）
- 重置自增 ID 从 1 开始

### 6.7 AI 例句

- 调用 DeepSeek Chat API（`deepseek-chat` 模型，temperature 0.7）
- Prompt：生成适合大学生的英文例句，附带中文翻译
- 异步请求，不阻塞 UI
- 失败时显示错误信息，可重试

---

## 7. 待扩展功能规划

以下功能在需求分析阶段确定，按优先级分为三期：

### 第一期：核心学习体验（优先级：高）

| 编号 | 功能 | 说明 | 依赖 |
|------|------|------|------|
| F1 | 复习模式 | 随机抽取未掌握的单词，显示英文让用户回忆释义 | 模块 G（详情弹窗） |
| F2 | 学习计划 | 用户设定每日新学和复习数量 | 模块 C（用户管理） |
| F3 | 艾宾浩斯遗忘曲线 | 按遗忘曲线间隔安排复习 | 模块 C + 模块 B |
| F4 | 密码加密存储 | 使用 SHA-256 哈希替代明文密码 | 模块 C（用户管理） |

### 第二期：学习辅助（优先级：中）

| 编号 | 功能 | 说明 | 依赖 |
|------|------|------|------|
| F5 | 单词本/收藏夹 | 用户可收藏重点单词，单独浏览 | 新增收藏表 |
| F6 | 错题本 | 自动收集标记"不认识"的单词，集中复习 | 模块 C |
| F7 | 学习进度报告 | 每日/每周学习统计图表 | 模块 C + 模块 F |
| F8 | 自定义词库管理 | 支持新建/编辑/删除词库，不局限于导入 | 模块 B |
| F9 | 批量导入优化 | 支持 CSV、Excel 格式，支持追加/合并模式 | 模块 B |

### 第三期：体验优化与扩展（优先级：低）

| 编号 | 功能 | 说明 | 依赖 |
|------|------|------|------|
| F10 | 单词测试模式 | 选择题/拼写题测验 | 模块 G |
| F11 | 学习提醒 | 系统托盘通知，定时提醒背单词 | 模块 F |
| F12 | 数据导出 | 导出学习报告为 PDF 或 Excel | 模块 C |
| F13 | 多语言支持 | 界面国际化（中/英） | 全局 |
| F14 | 云端同步 | 学习数据同步到云端，多设备共享 | 新增后端 |
| F15 | 暗色模式 | 深色主题切换 | 模块 F |

---

## 8. 技术债务与改进点

### 8.1 安全性

| 问题 | 严重程度 | 建议 |
|------|----------|------|
| 密码明文存储 | 高 | 使用 QCryptographicHash 做 SHA-256 哈希 |
| 数据库路径硬编码 | 中 | 使用 QStandardPaths 获取应用数据目录 |
| API Key 存储在 QSettings 明文 | 低 | 可选加密存储 |

### 8.2 代码质量

| 问题 | 说明 | 建议 |
|------|------|------|
| mainwindow.ui 控件命名不统一 | 部分控件英文命名，部分中文 | 统一为英文驼峰命名 |
| 首页统计刷新逻辑分散 | refreshTable / refreshCheckinCount / refreshStudyStats 多处调用 | 统一为一个 refreshAll() |
| flashcard 配色硬编码 | determineColors 中颜色值写死在代码里 | 抽取为配置文件或 QSS 主题 |
| 音标 TTS 依赖 PowerShell | 仅 Windows 可用 | 可考虑 Qt Multimedia 方案 |

### 8.3 用户体验

| 问题 | 建议 |
|------|------|
| 登录界面无法最小化 | 增加最小化按钮或任务栏图标 |
| 导入词库后无预览 | 导入前显示前 5 条预览 |
| 单词详情弹窗无键盘快捷键 | 支持 Esc 关闭、Enter 翻转 |
| 搜索无清除按钮 | 搜索框右侧加清除按钮 |

---

## 9. 开发环境

### 9.1 环境要求

| 组件 | 版本 |
|------|------|
| Qt | 6.5.3 (MinGW 64-bit) |
| CMake | 3.16+ |
| 编译器 | MinGW 11.2.0 64-bit (gcc 11.2.0) |
| 操作系统 | Windows 10/11 |

### 9.2 Qt 安装路径

```
C:\Qt\6.5.3\mingw_64\
C:\Qt\Tools\mingw1120_64\
```

### 9.3 构建命令

```bash
# Debug 构建
cd d:\QT\xiaoxueqi791
mingw32-make -C build\Desktop_Qt_6_5_3_MinGW_64_bit_Debug

# Release 打包
cd d:\QT\xiaoxueqi791\release
windeployqt EnglishVocabularyHelper\xiaoxueqi791.exe
```

---

> **文档维护说明**: 每次重大功能变更后，更新本文档对应章节并升级版本号。
