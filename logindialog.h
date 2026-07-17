// ================================================================================
// 文件：logindialog.h
// 功能：登录/注册对话框类声明 — 提供用户认证和注册的 UI 界面
//
// 核心功能概述：
//   1. 用户登录：输入用户名和密码，调用 UserManager 验证后返回
//   2. 用户注册：输入新用户名和密码，调用 UserManager 创建账户（用户名唯一约束）
//   3. 密码可见性切换：点击小眼睛按钮在明文/密文模式间切换
//   4. 无边框窗口拖拽：通过重写 mousePressEvent/mouseMoveEvent/mouseReleaseEvent 实现
//   5. 登录/注册标签页切换：通过 lambda 信号槽动态切换提交按钮的行为
//   6. 记住用户名：登录成功后将用户名写入 QSettings，下次自动填入
//   7. 忘记密码弹窗：显示提示信息，引导用户联系管理员
//
// 架构设计要点：
//   - LoginDialog 独立于业务逻辑，只负责 UI 交互
//   - 认证逻辑委托给 UserManager，UI 层与数据访问层分离
//   - 使用 QDialog::exec() 实现模态对话框，阻塞主程序流直到用户完成操作
// ================================================================================

#ifndef LOGINDIALOG_H
#define LOGINDIALOG_H

#include <QDialog>
#include "databasemanager.h"

// 前向声明，减少编译依赖（只需要指针或引用时无需包含完整头文件）
class QLineEdit;    // Qt 输入框组件
class QPushButton;  // Qt 按钮组件

// ================================================================================
// LoginDialog 类
// 职责：登录/注册对话框，提供液态玻璃效果的无边框窗口
// 继承：QDialog — Qt 对话框基类（模态/非模态）
// ================================================================================
class LoginDialog : public QDialog
{
    Q_OBJECT  // Qt 元对象系统宏，启用信号/槽机制

public:
    // 【功能】构造函数 — 初始化登录对话框
    // 【参数】parent — 父窗口指针，默认为 nullptr（独立顶层窗口）
    explicit LoginDialog(QWidget *parent = nullptr);

    // 【功能】析构函数 — 资源清理
    ~LoginDialog();

    // 【功能】获取当前登录用户信息
    // 【返回值】登录成功后的 User 对象（包含 ID、用户名、角色）
    // 【使用场景】main.cpp 中 exec() 返回 Accepted 后调用，获取已认证的用户信息
    User getCurrentUser() const;

protected:
    // —— 窗口拖拽支持 ——
    // 由于登录窗口使用了 Qt::FramelessWindowHint（无边框），没有了操作系统默认的
    // 标题栏拖拽功能，因此需要重写三个鼠标事件来手动实现窗口拖拽：
    //   - mousePressEvent：记录拖拽起始点
    //   - mouseMoveEvent：计算偏移量并移动窗口
    //   - mouseReleaseEvent：结束拖拽状态

    // 【功能】鼠标按下事件 — 记录拖拽起始位置，开始拖拽
    // 【参数】event — 鼠标事件对象，提供鼠标坐标和按键信息
    void mousePressEvent(QMouseEvent *event) override;

    // 【功能】鼠标移动事件 — 根据鼠标位置移动窗口
    // 【参数】event — 鼠标事件对象
    void mouseMoveEvent(QMouseEvent *event) override;

    // 【功能】鼠标释放事件 — 结束拖拽状态
    // 【参数】event — 鼠标事件对象
    void mouseReleaseEvent(QMouseEvent *event) override;

private slots:
    // 【槽函数】登录按钮点击处理
    // 【功能】验证用户名密码非空 → 调用 UserManager::loginUser → 成功则 accept()
    void onLoginClicked();

    // 【槽函数】注册按钮点击处理
    // 【功能】验证用户名密码非空 → 调用 UserManager::registerUser → 提示结果
    void onRegisterClicked();

    // 【槽函数】密码可见性切换（小眼睛按钮点击）
    // 【功能】在密码明文/密文模式间切换，并更新小眼睛图标（👁 ↔ 🙈）
    void togglePasswordVisibility();

private:
    // 【功能】初始化界面布局（头图 + 白色卡片 + 登录/注册表单）
    // 【核心逻辑】创建液态玻璃效果窗口：背景图 → 卡片覆盖 → 阴影效果 → 表单控件 → 标签切换
    void setupUI();

    // 【功能】应用液态玻璃效果样式表
    // 【核心逻辑】通过 QSS 设置窗口圆角、半透明背景、卡片阴影、输入框样式等
    void applyStyle();

    // 【功能】工厂方法 — 创建带图标的输入框
    // 【参数】
    //   icon        — 图标 Emoji（👤 表示用户名，🔒 表示密码）
    //   placeholder — 输入框占位符文本
    //   isPassword  — 是否为密码输入框（决定是否设置密码模式和添加小眼睛按钮）
    // 【返回值】创建的 QLineEdit 输入框指针
    // 【核心逻辑】
    //   创建 QWidget 容器 → 水平布局 → 图标 QLabel + QLineEdit + (可选)小眼睛按钮
    //   密码框额外设置 setEchoMode(Password) 并添加可见性切换按钮
    QLineEdit *createInputField(const QString &icon, const QString &placeholder, bool isPassword);

    // ===== 成员变量 =====

    User m_currentUser;          // 当前登录成功后的用户信息（登录失败时为空）
    bool m_isDragging;           // 是否正在拖拽窗口（鼠标左键按下时为 true）
    QPoint m_dragStartPos;       // 拖拽起始位置 — 鼠标相对于窗口左上角的偏移量

    QLineEdit *m_usernameEdit;   // 用户名输入框
    QLineEdit *m_passwordEdit;   // 密码输入框
    QPushButton *m_togglePwdBtn; // 密码可见性切换按钮（小眼睛图标）
    bool m_pwdVisible;           // 密码当前是否可见（true=明文, false=密文）
    bool m_loginInProgress = false; // 防重入锁：防止短时间内多次触发登录请求
                                    // 当 onLoginClicked 正在执行但尚未返回时，
                                    // 可能因事件冒泡再次触发此槽函数，此标志防止重入
};

#endif // LOGINDIALOG_H
