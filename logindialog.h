#ifndef LOGINDIALOG_H
#define LOGINDIALOG_H

#include <QDialog>
#include "databasemanager.h"

// 前向声明，减少编译依赖
class QLineEdit;
class QPushButton;

// LoginDialog 类 — 登录/注册对话框
// 功能：
//   1. 用户登录（支持记住上次登录用户名）
//   2. 用户注册（用户名唯一约束）
//   3. 密码可见性切换（点击小眼睛图标）
//   4. 窗口拖拽（无边框窗口支持拖动）
//   5. 登录/注册标签页切换
class LoginDialog : public QDialog
{
    Q_OBJECT

public:
    // 构造函数
    // 参数：parent — 父窗口指针，默认为 nullptr
    explicit LoginDialog(QWidget *parent = nullptr);

    // 析构函数
    ~LoginDialog();

    // 获取当前登录的用户信息
    // 返回值：登录成功后的 User 对象（含 ID、用户名、角色）
    User getCurrentUser() const;

protected:
    // 鼠标按下事件 — 实现窗口拖拽
    void mousePressEvent(QMouseEvent *event) override;

    // 鼠标移动事件 — 实现窗口拖拽
    void mouseMoveEvent(QMouseEvent *event) override;

    // 鼠标释放事件 — 结束窗口拖拽
    void mouseReleaseEvent(QMouseEvent *event) override;

private slots:
    // 登录按钮点击事件
    void onLoginClicked();

    // 注册按钮点击事件
    void onRegisterClicked();

    // 切换密码可见性（小眼睛按钮点击）
    void togglePasswordVisibility();

private:
    // 设置 UI 界面布局
    void setupUI();

    // 应用样式表（液态玻璃效果）
    void applyStyle();

    // 创建带图标的输入框
    // 参数：
    //   icon        — 图标 Emoji
    //   placeholder — 占位符文本
    //   isPassword  — 是否为密码框
    // 返回值：创建的 QLineEdit 指针
    QLineEdit *createInputField(const QString &icon, const QString &placeholder, bool isPassword);

    User m_currentUser;        // 当前登录用户信息
    bool m_isDragging;         // 是否正在拖拽窗口
    QPoint m_dragStartPos;     // 拖拽起始位置

    QLineEdit *m_usernameEdit; // 用户名输入框
    QLineEdit *m_passwordEdit; // 密码输入框
    QPushButton *m_togglePwdBtn; // 密码可见性切换按钮
    bool m_pwdVisible;         // 密码当前是否可见
    bool m_loginInProgress = false; // 防止登录重复触发
};

#endif // LOGINDIALOG_H