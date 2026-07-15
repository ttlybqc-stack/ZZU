# 英语词汇学习助手

基于 Qt 框架开发的英语词汇学习桌面应用，支持单词浏览、每日打卡、生词收藏、AI 例句生成等功能。

---

## 项目功能

### ✅ 已完成功能

| 功能模块 | 功能说明 | 页面位置 |
|---------|---------|---------|
| **用户认证** | 登录/注册，密码 SHA-256 加密存储 | 登录界面 |
| **单词浏览** | 表格视图/闪卡视图切换，搜索，分页 | 首页概览 |
| **单词详情** | 翻转卡片效果，AI 例句生成（DeepSeek API），标记认识/不认识 | 弹窗 |
| **每日打卡** | 打卡功能，防止同一天重复打卡 | 首页概览 |
| **生词本** | 收藏单词，取消收藏 | 生词本页面 |
| **导入导出** | JSON/TXT 文件导入词库，PDF 导出（全部/收藏单词） | 导入导出页面 |
| **学习统计** | 今日学习数量、已掌握数量、累计打卡天数 | 首页概览 |
| **退出登录** | 返回登录界面 | 侧边栏 |
| **管理员功能** | 重置其他用户密码（默认账号 `a1`，密码 `admin123`） | 首页概览 |

### 🔄 待开发功能

- [ ] 复习巩固页面（根据遗忘曲线智能复习）
- [ ] 学习统计页面（图表展示学习进度）

---

## 技术栈

- **框架**: Qt 6.5.3
- **语言**: C++17
- **数据库**: SQLite（文件路径：`build/Desktop_Qt_6_5_3_MinGW_64_bit_Debug/vocabulary.db`）
- **构建工具**: CMake
- **AI 接口**: DeepSeek API

---

## 项目结构

```
xiaoxueqi791/
├── main.cpp                    # 程序入口
├── mainwindow.h/cpp/ui         # 主窗口（侧边栏 + 页面切换）
├── page_home.h/cpp/ui          # 首页概览（单词浏览、打卡、统计）
├── page_import.h/cpp/ui        # 导入导出页面
├── page_words.h/cpp            # 生词本页面
├── page_review.ui              # 复习巩固页面（空壳）
├── page_stats.ui               # 学习统计页面（空壳）
├── wordmanager.h/cpp           # 词库管理（CRUD、导入、打卡）
├── usermanager.h/cpp           # 用户管理（登录、注册、收藏）
├── databasemanager.h/cpp       # 数据库连接管理（单例模式）
├── logindialog.h/cpp           # 登录/注册对话框
├── worddetaildialog.h/cpp      # 单词详情弹窗
├── flashcard.h/cpp             # 闪卡组件
├── aiservice.h/cpp             # AI 例句服务
├── flowlayout.h/cpp            # 流式布局
├── 100.json                    # 默认词库（100个基础单词）
└── CMakeLists.txt              # CMake 配置
```

---

## 开发环境

### 安装要求

1. **Qt 6.5.3**（或更高版本）
   - 安装时勾选 `Desktop Qt 6.5.3 MinGW 64-bit`
2. **CMake**
3. **Git**

### 编译运行

```bash
# 克隆项目
git clone https://gitee.com/ttlybqc-wu/zzU.git
cd zzU

# 使用 Qt Creator 打开项目
# 或使用命令行：
mkdir build && cd build
cmake .. -G "MinGW Makefiles"
cmake --build .
./xiaoxueqi791.exe
```

---

## Gitee 新手使用说明

### 第一次使用

```bash
# 1. 克隆仓库到本地
git clone https://gitee.com/ttlybqc-wu/zzU.git
cd zzU

# 2. 查看当前状态
git status

# 3. 修改代码后提交
git add .
git commit -m "描述你改了什么"
git push
```

### 日常开发流程

```bash
# 开工前：拉取队友最新代码
git pull

# 写代码...

# 收工后：提交并推送
git add .
git commit -m "feat: 添加XXX功能"
git push
```

### 提交信息规范

```
feat: 添加新功能（如：feat: 实现单词搜索）
fix: 修复bug（如：fix: 修复登录失败）
docs: 更新文档（如：docs: 更新README）
refactor: 重构代码（如：refactor: 拆分页面组件）
style: 样式调整（如：style: 优化导入导出页面UI）
```

### 常见问题

**Q: 拉取代码时提示冲突怎么办？**

```bash
# 打开冲突文件，找到标记：
<<<<<<< HEAD
你的代码
=======
队友的代码
>>>>>>> 

# 跟队友商量留谁的，删除标记行和不要的代码，然后：
git add .
git commit -m "merge: 解决冲突"
git push
```

**Q: 改代码前要注意什么？**

在群里说一声你要改哪个模块，比如："我今天改导入导出页面，涉及 page_import.cpp 和 page_import.ui"，队友就会绕开这些文件。

---

## 默认账号

| 用户名 | 密码 | 角色 |
|-------|------|------|
| `a1` | `admin123` | 管理员 |

普通用户可自行注册。

---

## 许可证

MIT License
