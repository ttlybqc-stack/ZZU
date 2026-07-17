// ================================================================================
// 文件：logindialog.cpp
// 功能：登录/注册对话框类的实现
//
// 包含以下核心模块：
//   1. 构造函数与析构函数 — 初始化 UI 和成员变量
//   2. 窗口拖拽功能 — 无边框窗口的手动拖拽实现
//   3. UI 组件创建 — 创建带图标的输入框（用户名/密码）
//   4. 界面布局 setupUI() — 头图区域 + 白色玻璃卡片 + 登录/注册表单
//   5. 密码可见性切换 — 小眼睛按钮在明文/密文间切换
//   6. 样式表 applyStyle() — 液态玻璃效果 QSS
//   7. 登录逻辑 onLoginClicked() — 表单验证 + 调用 UserManager + 记住用户名
//   8. 注册逻辑 onRegisterClicked() — 表单验证 + 调用 UserManager 创建账户
//   9. 用户信息获取 getCurrentUser() — 返回已登录用户信息
//
// 安全设计要点：
//   - m_loginInProgress 防重入锁：防止信号/槽的重复触发（如事件冒泡）
//   - 密码加密在 UserManager 层通过 SHA-256 完成，UI 层不接触明文密码的存储
//   - 使用 QSettings 持久化上次登录用户名，密码不保存（安全考虑）
// ================================================================================

#include "logindialog.h"
#include "usermanager.h"
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QGraphicsDropShadowEffect>
#include <QMouseEvent>
#include <QPixmap>
#include <QPainter>
#include <QPainterPath>
#include <QFont>
#include <QSettings>

// ============================================================================
// 构造函数与析构函数
// ============================================================================

// 【功能】LoginDialog 构造函数 — 初始化登录/注册对话框
// 【参数】parent — 父窗口指针
// 【核心逻辑】
//   1. 初始化列表：设置所有成员变量为默认值（m_isDragging=false, 指针=nullptr 等）
//   2. 调用 setupUI() 创建界面布局（液态玻璃效果窗口 + 表单）
//   3. 调用 applyStyle() 应用 QSS 样式表
LoginDialog::LoginDialog(QWidget *parent) : QDialog(parent),
    m_isDragging(false),                    // 初始未拖拽
    m_usernameEdit(nullptr),                // 用户名输入框（在 setupUI 中创建）
    m_passwordEdit(nullptr),                // 密码输入框（在 setupUI 中创建）
    m_togglePwdBtn(nullptr),                // 密码切换按钮（在 setupUI 中创建）
    m_pwdVisible(false)                     // 密码初始为密文（不可见）
{
    setupUI();      // 构建界面布局
    applyStyle();   // 应用液态玻璃效果样式表
}

// 【功能】析构函数 — 资源清理
// 【核心逻辑】无需手动 delete 子控件，Qt 的父对象机制会自动释放
//   — 当 LoginDialog 被销毁时，所有以 this 为 parent 的 QWidget 子对象会被自动级联删除
LoginDialog::~LoginDialog()
{
}

// ============================================================================
// 窗口拖拽功能（无边框窗口拖拽实现）
//
// 设计背景：由于窗口设置了 Qt::FramelessWindowHint 标志，去掉了操作系统的
// 标题栏和边框，失去了默认的拖拽移动能力。因此需要手动实现通过鼠标拖拽
// 窗口内容区域来移动窗口的功能。
//
// 实现原理：
//   - mousePressEvent：记录鼠标相对于窗口左上角的偏移量
//   - mouseMoveEvent：根据当前鼠标位置和偏移量计算新窗口位置
//   - mouseReleaseEvent：清除拖拽标记
// ============================================================================

// 【功能】鼠标按下事件 — 开始拖拽窗口
// 【参数】event — 鼠标事件对象，含坐标和按键信息
// 【核心逻辑】
//   1. 判断是否为左键按下（右键不做拖拽响应）
//   2. 记录鼠标按下时相对于窗口左上角的偏移量（m_dragStartPos）
//   3. 设置 m_isDragging = true，开启拖拽模式
//   4. accept() 接受事件，阻止事件继续传播
void LoginDialog::mousePressEvent(QMouseEvent *event)
{
    // 只处理左键按下事件（鼠标左键是标准拖拽触发键）
    if (event->button() == Qt::LeftButton) {
        m_isDragging = true;                                            // 标记进入拖拽状态
        // 计算并保存偏移量：鼠标全局坐标 - 窗口当前左上角坐标
        // frameGeometry().topLeft() 返回窗口框架（含阴影等）的左上角
        m_dragStartPos = event->globalPosition().toPoint() - frameGeometry().topLeft();
        event->accept();                                                // 接受事件，阻止父控件处理
    }
    // 调用父类实现，确保父类的事件处理逻辑也能执行
    QDialog::mousePressEvent(event);
}

// 【功能】鼠标移动事件 — 拖拽窗口
// 【参数】event — 鼠标事件对象
// 【核心逻辑】
//   1. 检查是否处于拖拽状态且左键仍按住
//   2. 计算新窗口位置：当前鼠标全局坐标 - 初始偏移量
//   3. 调用 move() 移动窗口到新位置
void LoginDialog::mouseMoveEvent(QMouseEvent *event)
{
    // 检查拖拽状态：m_isDragging=true 且左键仍在按下
    // event->buttons() 检查当前按住的按钮（与 button() 不同，button() 返回触发此事件的按钮）
    if (m_isDragging && (event->buttons() & Qt::LeftButton)) {
        // 根据鼠标当前位置和初始偏移量计算窗口新位置
        move(event->globalPosition().toPoint() - m_dragStartPos);
        event->accept();                                                // 接受事件
    }
    // 调用父类实现
    QDialog::mouseMoveEvent(event);
}

// 【功能】鼠标释放事件 — 结束拖拽窗口
// 【参数】event — 鼠标事件对象
// 【核心逻辑】清除拖拽状态标志 m_isDragging = false
void LoginDialog::mouseReleaseEvent(QMouseEvent *event)
{
    m_isDragging = false;   // 结束拖拽状态
    // 调用父类实现
    QDialog::mouseReleaseEvent(event);
}

// ============================================================================
// createInputField() — 工厂方法：创建带图标的输入框
// ============================================================================

// 【功能】创建带图标的输入框组件（用户名或密码）
// 【参数】
//   icon        — 图标 Emoji 字符串（👤=用户名, 🔒=密码）
//   placeholder — 占位符文本（输入框为空时显示）
//   isPassword  — true=创建密码型输入框（密文显示 + 小眼睛切换按钮）
//                 false=创建普通输入框
// 【返回值】创建的 QLineEdit 输入框指针（调用方负责管理生命周期，通过 Qt 父对象机制）
// 【核心逻辑】
//   1. 创建 QWidget 容器（带图标 + 输入框的水平布局）
//   2. 创建图标 QLabel（固定 22x22，居中对齐）
//   3. 创建 QLineEdit 输入框（占满剩余空间）
//   4. 如果是密码框：
//      — 设置 echoMode 为 Password（输入内容以圆点显示）
//      — 添加小眼睛按钮（👁），点击可切换密码可见性
//      — 连接按钮的 clicked 信号到 togglePasswordVisibility 槽
//   5. 返回输入框指针
QLineEdit *LoginDialog::createInputField(const QString &icon, const QString &placeholder, bool isPassword)
{
    // 创建输入框的整体容器
    QWidget *field = new QWidget;
    field->setObjectName("inputField");       // 对象名，用于 QSS 样式选择器
    QHBoxLayout *lay = new QHBoxLayout(field);
    lay->setContentsMargins(14, 0, 14, 0);    // 左右内边距 14px，上下无内边距
    lay->setSpacing(10);                      // 图标和输入框间距 10px

    // 创建图标标签（Emoji 图标）
    QLabel *iconLabel = new QLabel(icon);
    iconLabel->setObjectName("fieldIcon");    // 对象名
    iconLabel->setFixedSize(22, 22);          // 固定图标大小
    iconLabel->setAlignment(Qt::AlignCenter); // 图标居中
    lay->addWidget(iconLabel);                // 图标加入布局

    // 创建输入框
    QLineEdit *edit = new QLineEdit;
    // 根据是否为密码框设置不同的对象名（用于 QSS 差异化样式）
    edit->setObjectName(isPassword ? "passwordEdit" : "usernameEdit");
    edit->setPlaceholderText(placeholder);     // 设置占位符提示文本
    lay->addWidget(edit, 1);                  // stretch=1：输入框占满剩余空间

    // 密码框特殊处理：添加密码可见性切换按钮
    if (isPassword) {
        // 设置为密码模式：输入字符以圆点显示
        edit->setEchoMode(QLineEdit::Password);

        // 创建小眼睛切换按钮（👁 的 UTF-8 编码）
        m_togglePwdBtn = new QPushButton(QString::fromUtf8("\xF0\x9F\x91\x81"));
        m_togglePwdBtn->setObjectName("togglePwdBtn");        // 对象名
        m_togglePwdBtn->setCursor(Qt::PointingHandCursor);    // 鼠标悬停显示手型
        m_togglePwdBtn->setFixedSize(28, 28);                 // 固定按钮大小
        lay->addWidget(m_togglePwdBtn);                       // 加入布局

        // 连接小眼睛按钮点击信号到密码可见性切换槽函数
        connect(m_togglePwdBtn, &QPushButton::clicked, this, &LoginDialog::togglePasswordVisibility);
    }

    return edit;   // 返回输入框指针，由调用方管理
}

// ============================================================================
// setupUI() — 界面布局初始化
// ============================================================================

// 【功能】初始化登录对话框的完整界面布局
// 【核心逻辑】
//   1. 设置窗口属性：无边框、固定大小、透明背景
//   2. 创建主容器（液态玻璃效果背景）
//   3. 顶部头图区域：
//      — 加载背景图片 login_bg.png 并添加圆角裁剪
//      — 放置关闭按钮（✕）
//      — 显示标语文字（"让记忆更轻松"、"让单词与你更近"）
//   4. 白色玻璃卡片区域：
//      — 添加阴影效果（QGraphicsDropShadowEffect）
//      — 登录/注册标签切换栏
//      — 用户名输入框（👤 图标）
//      — 密码输入框（🔒 图标 + 小眼睛按钮）
//      — 忘记密码链接（仅登录态显示）
//      — 提交按钮（登录/注册）
//   5. 绑定交互逻辑：
//      — 登录/注册标签切换（lambda 表达式动态修改按钮行为）
//      — 忘记密码弹窗
//      — 回车键快捷操作
//      — 读取 QSettings 恢复上次用户名
//
// 【设计说明】
//   - 登录/注册切换通过 lambda 信号槽动态修改：
//     切换标签时交换两个标签按钮的 objectName（loginTab ↔ registerTab），
//     利用 QSS 的 ID 选择器（#loginTab/#registerTab）自动切换样式
//   - 提交按钮也动态切换：登录态绑定 onLoginClicked，注册态绑定 onRegisterClicked
void LoginDialog::setupUI()
{
    // ===== 窗口基本属性 =====
    setWindowTitle("智能词汇系统");
    setFixedSize(420, 680);          // 固定窗口大小，不允许缩放
    // 设置为无边框对话框（自定义标题栏需要自己实现窗口拖拽和关闭）
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    // 开启透明背景属性，用于实现窗口圆角和液态玻璃效果
    setAttribute(Qt::WA_TranslucentBackground);

    // ===== 根布局 =====
    QVBoxLayout *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);  // 无边距，让内容填满窗口
    rootLayout->setSpacing(0);                    // 无间距

    // ===== 主容器（液态玻璃效果的载体） =====
    QWidget *mainWidget = new QWidget;
    mainWidget->setObjectName("mainWidget");     // QSS 选择器对应
    QVBoxLayout *mainLayout = new QVBoxLayout(mainWidget);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);

    /* ==================== 顶部头图区域 ==================== */
    QWidget *headerWidget = new QWidget;
    headerWidget->setObjectName("headerWidget");  // QSS 选择器对应
    headerWidget->setFixedSize(420, 320);         // 固定头图区域大小

    // 加载背景图片 login_bg.png（Qt 资源文件）
    QPixmap bg(QString::fromUtf8(":/login_bg.png"));
    if (!bg.isNull()) {
        // 创建透明 pixmap 用于绘制圆角背景
        QPixmap rounded(420, 320);
        rounded.fill(Qt::transparent);

        QPainter p(&rounded);
        p.setRenderHint(QPainter::Antialiasing);      // 开启抗锯齿，圆角边缘更平滑

        QPainterPath path;
        path.addRoundedRect(0, 0, 420, 320, 18, 18); // 添加 18px 圆角的矩形路径

        p.setClipPath(path);                          // 设置裁剪路径，超出圆角范围的不绘制
        // 缩放背景图片填满区域（保持比例，超出部分裁剪）
        p.drawPixmap(0, 0, bg.scaled(420, 320, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));

        // 创建标签显示圆角背景图片
        QLabel *bgLabel = new QLabel(headerWidget);
        bgLabel->setPixmap(rounded);
        bgLabel->setGeometry(0, 0, 420, 320);
    }

    // 顶部区域布局
    QVBoxLayout *headerLayout = new QVBoxLayout(headerWidget);
    headerLayout->setContentsMargins(0, 0, 0, 0);
    headerLayout->setSpacing(0);

    // 顶部栏：关闭按钮（右上角 ✕ 按钮）
    QHBoxLayout *topBar = new QHBoxLayout;
    topBar->setContentsMargins(8, 8, 8, 0);
    topBar->addStretch();  // 左侧拉伸弹簧，将关闭按钮推到右边

    QPushButton *closeBtn = new QPushButton(QString::fromUtf8("\xE2\x9C\x95")); // ✕ 符号
    closeBtn->setObjectName("closeBtn");
    closeBtn->setCursor(Qt::PointingHandCursor);   // 鼠标悬停时显示手型
    closeBtn->setFixedSize(36, 36);
    topBar->addWidget(closeBtn);

    headerLayout->addLayout(topBar);
    headerLayout->addStretch();  // 弹性空间，将标语文字推到中间

    // 标语文字 1："让记忆更轻松"
    QLabel *slogan1 = new QLabel("让记忆更轻松");
    slogan1->setObjectName("slogan1");
    slogan1->setAlignment(Qt::AlignCenter);
    headerLayout->addWidget(slogan1);

    // 标语文字 2："让单词与你更近"
    QLabel *slogan2 = new QLabel("让单词与你更近");
    slogan2->setObjectName("slogan2");
    slogan2->setAlignment(Qt::AlignCenter);
    headerLayout->addWidget(slogan2);

    // 副标题："科学记忆，高效学习"
    QLabel *subDesc = new QLabel("科学记忆，高效学习");
    subDesc->setObjectName("subDesc");
    subDesc->setAlignment(Qt::AlignCenter);
    headerLayout->addWidget(subDesc);

    headerLayout->addStretch();  // 底部弹性空间

    mainLayout->addWidget(headerWidget);
    // 关闭按钮连接到窗口关闭操作
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::close);

    /* ==================== 白色玻璃卡片（登录/注册表单） ==================== */
    QWidget *cardWidget = new QWidget;
    cardWidget->setObjectName("cardWidget");
    QVBoxLayout *cardLayout = new QVBoxLayout(cardWidget);
    cardLayout->setContentsMargins(32, 28, 32, 28);  // 卡片内边距
    cardLayout->setSpacing(16);                       // 各组件的垂直间距

    // 添加阴影效果：给卡片增加深度感
    QGraphicsDropShadowEffect *shadow = new QGraphicsDropShadowEffect(this);
    shadow->setBlurRadius(35);                     // 阴影模糊半径
    shadow->setOffset(0, 8);                       // 阴影向下偏移 8px
    shadow->setColor(QColor(0, 0, 0, 25));         // 黑色阴影，透明度约 10%
    cardWidget->setGraphicsEffect(shadow);

    // ===== 登录/注册标签切换栏 =====
    QHBoxLayout *tabLayout = new QHBoxLayout;
    tabLayout->setSpacing(0);

    // "登录"标签按钮
    QPushButton *loginTab = new QPushButton("登录");
    loginTab->setObjectName("loginTab");           // 初始为激活态，objectName="loginTab"
    loginTab->setCursor(Qt::PointingHandCursor);
    tabLayout->addWidget(loginTab);

    // "注册"标签按钮
    QPushButton *registerTab = new QPushButton("注册");
    registerTab->setObjectName("registerTab");     // 初始为非激活态，objectName="registerTab"
    registerTab->setCursor(Qt::PointingHandCursor);
    tabLayout->addWidget(registerTab);

    cardLayout->addLayout(tabLayout);

    // ===== 用户名输入框（👤 图标） =====
    m_usernameEdit = createInputField(QString::fromUtf8("\xF0\x9F\x91\xA4"), "请输入用户名", false);
    cardLayout->addWidget(m_usernameEdit);

    // ===== 密码输入框（🔒 图标 + 小眼睛切换按钮） =====
    m_passwordEdit = createInputField(QString::fromUtf8("\xF0\x9F\x94\x92"), "请输入密码", true);
    cardLayout->addWidget(m_passwordEdit);

    // ===== 忘记密码链接（仅登录态显示） =====
    QHBoxLayout *forgotLayout = new QHBoxLayout;
    forgotLayout->setContentsMargins(4, 0, 4, 0);
    forgotLayout->addStretch();  // 左推，让链接靠右
    QPushButton *forgotLabel = new QPushButton("忘记密码?");
    forgotLabel->setObjectName("forgotLabel");
    forgotLabel->setCursor(Qt::PointingHandCursor);
    forgotLayout->addWidget(forgotLabel);
    cardLayout->addLayout(forgotLayout);

    // ===== 提交按钮（登录/注册） =====
    QPushButton *submitBtn = new QPushButton("登录");     // 默认显示"登录"
    submitBtn->setObjectName("submitBtn");
    submitBtn->setCursor(Qt::PointingHandCursor);
    cardLayout->addWidget(submitBtn);

    // 初始状态绑定登录逻辑
    connect(submitBtn, &QPushButton::clicked, this, &LoginDialog::onLoginClicked);

    mainLayout->addWidget(cardWidget);
    rootLayout->addWidget(mainWidget);

    // ===== 设置全局字体 =====
    // 使用微软雅黑字体，确保中英文显示清晰
    QFont yhFont(QString::fromUtf8("Microsoft YaHei"));
    yhFont.setStyleStrategy(QFont::PreferAntialias);  // 启用抗锯齿，文字边缘更平滑
    this->setFont(yhFont);

    // ===== 登录/注册标签切换逻辑 =====
    // 设计思路：通过交换按钮的 objectName 触发 QSS 样式表自动切换
    // #loginTab 样式 = 激活态（深紫色 + 下划线），#registerTab 样式 = 非激活态（灰色）
    // 切换时：直接交换两个按钮的 objectName，QSS 自动应用对应的样式

    // "登录"标签被点击 → 切换到登录模式
    connect(loginTab, &QPushButton::clicked, [this, loginTab, registerTab, submitBtn, forgotLabel]() {
        loginTab->setObjectName("loginTab");        // 登录标签设为激活态
        registerTab->setObjectName("registerTab");  // 注册标签设为非激活态
        submitBtn->setText("登录");                 // 提交按钮文字改为"登录"

        // 断开当前连接，重新绑定到登录槽函数
        submitBtn->disconnect();
        connect(submitBtn, &QPushButton::clicked, this, &LoginDialog::onLoginClicked);

        forgotLabel->setVisible(true);              // 显示"忘记密码"链接
        applyStyle();                               // 重新应用样式
    });

    // "注册"标签被点击 → 切换到注册模式
    connect(registerTab, &QPushButton::clicked, [this, loginTab, registerTab, submitBtn, forgotLabel]() {
        loginTab->setObjectName("registerTab");     // 登录标签设为非激活态
        registerTab->setObjectName("loginTab");     // 注册标签设为激活态
        submitBtn->setText("注册");                 // 提交按钮文字改为"注册"

        // 断开当前连接，重新绑定到注册槽函数
        submitBtn->disconnect();
        connect(submitBtn, &QPushButton::clicked, this, &LoginDialog::onRegisterClicked);

        forgotLabel->setVisible(false);             // 隐藏"忘记密码"链接（注册态不需要）
        applyStyle();                               // 重新应用样式
    });

    // ===== 忘记密码弹窗 =====
    // 点击"忘记密码?"链接，显示提示消息框
    connect(forgotLabel, &QPushButton::clicked, this, [this]() {
        QMessageBox msgBox(this);
        msgBox.setWindowTitle("重置密码");
        msgBox.setText("请联系管理员重置密码。");     // 当前版本无在线重置功能
        msgBox.setIcon(QMessageBox::Information);
        msgBox.setStyleSheet(
            "QMessageBox { background-color: white; border-radius: 8px; }"
            "QPushButton { padding: 6px 20px; border-radius: 6px; background-color: #6366f1; color: white; }");
        msgBox.exec();
    });

    // ===== 回车键快捷操作 =====
    // 密码框按回车 → 直接触发登录（提升用户体验）
    connect(m_passwordEdit, &QLineEdit::returnPressed, this, &LoginDialog::onLoginClicked);
    // 用户名框按回车 → 跳转到密码框（Tab 键的替代方案）
    connect(m_usernameEdit, &QLineEdit::returnPressed, [this]() {
        m_passwordEdit->setFocus();
    });

    // ===== 记住上次登录用户名 =====
    // 读取 QSettings 中保存的上次成功登录的用户名
    // 使用组织名 "ZhengXiaoAn" 和应用名 "SmartVocab" 作为存储路径
    QSettings settings("ZhengXiaoAn", "SmartVocab");
    QString lastUser = settings.value("lastUsername").toString();  // 获取上次用户名
    if (!lastUser.isEmpty()) {
        m_usernameEdit->setText(lastUser);      // 自动填入用户名
        m_passwordEdit->setFocus();             // 光标直接跳到密码框，方便快速登录
    }
}

// ============================================================================
// togglePasswordVisibility() — 密码可见性切换
// ============================================================================

// 【功能】切换密码输入框的明文/密文显示状态
// 【核心逻辑】
//   1. 翻转 m_pwdVisible 标志
//   2. 根据标志设置 echoMode：Normal（明文）或 Password（密文/圆点）
//   3. 更新小眼睛按钮图标：
//      — 密码可见时显示 🙈（暗示点击可隐藏）
//      — 密码不可见时显示 👁（暗示点击可查看）
//
// 【设计意图】兼顾效率和便捷：输入时可以快速查看密码是否正确
void LoginDialog::togglePasswordVisibility()
{
    m_pwdVisible = !m_pwdVisible;   // 翻转可见性状态
    // 根据状态切换输入框显示模式
    m_passwordEdit->setEchoMode(m_pwdVisible ? QLineEdit::Normal : QLineEdit::Password);

    // 更新小眼睛按钮的图标（用 Emoji 实现视觉反馈）
    if (m_togglePwdBtn) {
        m_togglePwdBtn->setText(m_pwdVisible
            ? QString::fromUtf8("\xF0\x9F\x99\x88")   // 🙈 密码已显示，点击隐藏
            : QString::fromUtf8("\xF0\x9F\x91\x81"));  // 👁 密码已隐藏，点击查看
    }
}

// ============================================================================
// applyStyle() — 液态玻璃效果样式表
// ============================================================================

// 【功能】应用液态玻璃效果的全局样式表
// 【核心逻辑】通过 setStyleSheet() 设置 QSS，覆盖窗口和所有子控件的视觉样式
//
// 【样式设计说明】
//   - 主容器：淡紫色半透明背景（rgba(238,234,250,0.55)）+ 圆角 + 细边框 ≈ 毛玻璃效果
//   - 头图区域：淡蓝色背景，圆角顶部裁剪
//   - 白色卡片：白色半透明背景 + 圆角 + 阴影 + 负上方边距（-40px）实现与头图重叠
//   - 登录/注册标签：激活态 = 深紫色 + 底部下划线，非激活态 = 灰色 + 无下划线
//   - 输入框：淡灰蓝色背景 + 圆角 + 聚焦时紫色边框高亮
//   - 提交按钮：紫色圆角按钮，hover/pressed 状态颜色加深
void LoginDialog::applyStyle()
{
    setStyleSheet(R"(
        /* ===== 主容器（液态玻璃效果） ===== */
        #mainWidget {
            background-color: rgba(238, 234, 250, 0.55);   /* 淡紫色半透明背景 */
            border: 1px solid rgba(210, 205, 235, 0.5);    /* 淡紫色边框 */
            border-radius: 18px;                            /* 大圆角 */
            font-family: "Microsoft YaHei";                  /* 字体 */
        }

        /* ===== 顶部头图区域 ===== */
        #headerWidget {
            background-color: #cfe3f7;                      /* 淡蓝色背景 */
            border-top-left-radius: 18px;                   /* 左上角圆角 */
            border-top-right-radius: 18px;                  /* 右上角圆角 */
        }

        /* 关闭按钮：白色半透明背景，hover 时加深 */
        #closeBtn {
            font-size: 16px;
            color: rgba(40, 50, 70, 0.75);
            background-color: rgba(255, 255, 255, 0.45);   /* 半透明白色背景 */
            border: none;
            border-radius: 8px;                             /* 小圆角 */
        }
        #closeBtn:hover {
            color: #1f2937;                                /* 悬停时文字颜色加深 */
            background-color: rgba(255, 255, 255, 0.8);    /* 悬停时背景更不透明 */
        }

        /* 标语文字样式 */
        #slogan1, #slogan2 {
            font-size: 30px;
            font-weight: bold;
            color: #4338CA;                                /* 深紫色 */
            margin-bottom: 4px;
        }
        #slogan2 {
            margin-bottom: 16px;                            /* 第二个标语下方间距更大 */
        }
        #subDesc {
            font-size: 14px;
            color: #475569;                                /* 灰蓝色副标题 */
        }

        /* ===== 白色玻璃卡片 ===== */
        #cardWidget {
            background-color: rgba(255, 255, 255, 0.92);   /* 白色半透明（毛玻璃感） */
            border: 1px solid rgba(255, 255, 255, 0.7);    /* 白色边框 */
            border-radius: 22px;                            /* 大圆角 */
            margin-top: -40px;                              /* 向上偏移，与头图区域重叠 */
            margin-left: 18px;                              /* 左右留白使卡片悬浮在背景中 */
            margin-right: 18px;
            margin-bottom: 18px;
        }

        /* ===== 登录/注册标签切换 ===== */
        /* 激活态标签：深紫色文字 + 底部紫色下划线 */
        #loginTab {
            font-size: 18px;
            font-weight: bold;
            color: #4338CA;                                /* 深紫色 */
            background-color: transparent;                  /* 透明背景 */
            border: none;
            border-bottom: 3px solid #818cf8;               /* 紫色底部下划线 */
            padding: 12px;
            text-align: center;
        }
        /* 非激活态标签：灰色文字 + 透明下划线 */
        #registerTab {
            font-size: 18px;
            font-weight: 500;
            color: #999999;                                /* 灰色 */
            background-color: transparent;                  /* 透明背景 */
            border: none;
            border-bottom: 3px solid transparent;           /* 透明下划线（占位保持高度一致） */
            padding: 12px;
            text-align: center;
        }
        /* 标签悬停效果 */
        #loginTab:hover, #registerTab:hover {
            color: #6366f1;                                /* 悬停时变为浅紫色 */
        }

        /* ===== 输入框容器（带图标） ===== */
        #inputField {
            background-color: rgba(248, 248, 252, 0.95);   /* 淡灰蓝色半透明背景 */
            border: 2px solid rgba(180, 180, 200, 0.5);    /* 灰色半透明边框 */
            border-radius: 14px;                            /* 圆角 */
            min-height: 52px;                               /* 固定高度 */
            max-height: 52px;
        }
        #inputField:focus {
            border-color: #818cf8;                          /* 聚焦时边框变为紫色 */
        }
        /* 图标样式 */
        #fieldIcon {
            font-size: 18px;
            color: #8b8ba7;                                 /* 灰色图标 */
        }
        /* 输入框样式（去边框，背景继承容器） */
        #usernameEdit, #passwordEdit {
            font-size: 15px;
            border: none;                                   /* 无边框 */
            background: transparent;                       /* 透明背景，继承容器颜色 */
            padding: 0px;
            color: #374151;                                 /* 深灰色文字 */
        }
        #usernameEdit:focus, #passwordEdit:focus {
            background: transparent;                       /* 聚焦时仍保持透明 */
        }
        /* 占位符文字颜色 */
        #usernameEdit::placeholder, #passwordEdit::placeholder {
            color: #bbbbbb;                                 /* 浅灰色占位符 */
        }

        /* 密码可见性切换按钮（小眼睛） */
        #togglePwdBtn {
            font-size: 16px;
            color: #8b8ba7;                                 /* 灰色图标 */
            background: transparent;                       /* 透明背景 */
            border: none;
        }
        #togglePwdBtn:hover {
            color: #6366f1;                                 /* 悬停时变紫色 */
        }

        /* 忘记密码链接 */
        #forgotLabel {
            font-size: 13px;
            color: #4338CA;
            text-decoration: underline;
            background: transparent;
            border: none;
        }

        /* ===== 提交按钮（登录/注册） ===== */
        #submitBtn {
            font-size: 17px;
            font-weight: bold;
            padding: 15px;
            color: white;                                   /* 白色文字 */
            border: none;
            border-radius: 25px;                            /* 大圆角（胶囊形状） */
            background-color: #6366f1;                      /* 紫色背景 */
            margin-top: 8px;
        }
        #submitBtn:hover {
            background-color: #4f46e5;                      /* 悬停时颜色加深 */
        }
        #submitBtn:pressed {
            background-color: #4338ca;                      /* 按下时颜色更深 */
        }
    )");
}

// ============================================================================
// onLoginClicked() — 登录逻辑
// ============================================================================

// 【功能】处理登录按钮点击事件
// 【核心逻辑】
//   1. 防重入检查（m_loginInProgress）：防止按钮短时间内重复触发
//      原因：信号/槽机制中，槽函数执行期间如果事件循环继续处理事件，
//      同一个按钮的 clicked 信号可能在函数返回前再次触发
//   2. 表单验证：用户名和密码不能为空
//   3. 调用 UserManager::loginUser() 进行身份验证
//      — UserManager 内部使用 SHA-256 对密码进行加密后与数据库比对
//      — 密码以哈希值形式存储，不保存明文
//   4. 登录成功：
//      — 通过 QSettings 保存用户名（下次登录自动填入）
//      — 调用 accept() 关闭对话框并返回 QDialog::Accepted
//   5. 登录失败：
//      — 显示错误提示
//      — 清空密码框并聚焦，方便用户重新输入
//
// 【安全说明】
//   - 密码加密：SHA-256 哈希在 UserManager 层完成，UI 层只传递原始密码字符串
//   - 防重入锁：m_loginInProgress 防止因事件冒泡导致的重复提交
//   - 密码不持久化：只通过 QSettings 保存用户名，不保存密码
void LoginDialog::onLoginClicked()
{
    // ===== 防重入锁 =====
    // 如果登录逻辑正在执行中（但尚未返回），则忽略本次调用
    // 防止因事件冒泡或快速双击导致重复触发登录请求
    if (m_loginInProgress) return;
    m_loginInProgress = true;   // 加锁

    // ===== 获取并清理用户输入 =====
    QString username = m_usernameEdit->text().trimmed();  // trimmed() 去除首尾空格
    QString password = m_passwordEdit->text();            // 密码不 trim，允许空格作为密码字符

    // ===== 表单验证：非空检查 =====
    if (username.isEmpty() || password.isEmpty()) {
        QMessageBox msgBox(this);
        msgBox.setWindowTitle("提示");
        msgBox.setText("请输入用户名和密码！");
        msgBox.setIcon(QMessageBox::Warning);
        msgBox.setStyleSheet(
            "QMessageBox { background-color: white; border-radius: 8px; }"
            "QPushButton { padding: 6px 20px; border-radius: 6px; background-color: #6366f1; color: white; }");
        msgBox.exec();
        m_loginInProgress = false;  // 解锁
        return;
    }

    // ===== 调用 UserManager 进行登录验证 =====
    // UserManager 内部流程：
    //   1. 对密码进行 SHA-256 哈希
    //   2. 查询数据库比对哈希值
    //   3. 验证通过则将用户信息写入 m_currentUser（输出参数）
    bool success = UserManager().loginUser(username, password, m_currentUser);

    if (success) {
        // ===== 登录成功 =====
        // 通过 QSettings 持久化用户名，下次启动自动填入
        QSettings settings("ZhengXiaoAn", "SmartVocab");
        settings.setValue("lastUsername", username);

        // accept() 关闭对话框并返回 QDialog::Accepted
        // 调用方（main.cpp）通过检查 exec() 返回值判断是否登录成功
        accept();
    } else {
        // ===== 登录失败 =====
        QMessageBox msgBox(this);
        msgBox.setWindowTitle("登录失败");
        msgBox.setText("用户名或密码错误，请检查后重试！");
        msgBox.setIcon(QMessageBox::Warning);
        msgBox.setStyleSheet(
            "QMessageBox { background-color: white; border-radius: 8px; }"
            "QPushButton { padding: 6px 20px; border-radius: 6px; background-color: #6366f1; color: white; }");
        msgBox.exec();

        // 清空密码框并聚焦，提升用户体验（避免用户手动删除错误密码再输入）
        m_passwordEdit->clear();
        m_passwordEdit->setFocus();
    }

    m_loginInProgress = false;  // 解锁
}

// ============================================================================
// onRegisterClicked() — 注册逻辑
// ============================================================================

// 【功能】处理注册按钮点击事件
// 【核心逻辑】
//   1. 表单验证：用户名和密码分别检查是否为空（分别提示，便于定位问题）
//   2. 调用 UserManager::registerUser() 创建新账户
//      — UserManager 内部检查用户名唯一性
//      — 密码经过 SHA-256 哈希后存入数据库
//   3. 注册成功：
//      — 显示成功提示
//      — 清空密码框，聚焦用户名框（便于用户立即切换到登录流程）
//      — 注意：注册成功后不自动登录，需要用户手动切换到登录标签登录
//   4. 注册失败：
//      — 显示"用户名已被注册"错误提示
void LoginDialog::onRegisterClicked()
{
    // ===== 获取并清理用户输入 =====
    QString username = m_usernameEdit->text().trimmed();
    QString password = m_passwordEdit->text();

    // ===== 表单验证：用户名非空 =====
    if (username.isEmpty()) {
        QMessageBox msgBox(this);
        msgBox.setWindowTitle("提示");
        msgBox.setText("请输入用户名！");
        msgBox.setIcon(QMessageBox::Warning);
        msgBox.setStyleSheet(
            "QMessageBox { background-color: white; border-radius: 8px; }"
            "QPushButton { padding: 6px 20px; border-radius: 6px; background-color: #6366f1; color: white; }");
        msgBox.exec();
        return;
    }

    // ===== 表单验证：密码非空 =====
    if (password.isEmpty()) {
        QMessageBox msgBox(this);
        msgBox.setWindowTitle("提示");
        msgBox.setText("请输入密码！");
        msgBox.setIcon(QMessageBox::Warning);
        msgBox.setStyleSheet(
            "QMessageBox { background-color: white; border-radius: 8px; }"
            "QPushButton { padding: 6px 20px; border-radius: 6px; background-color: #6366f1; color: white; }");
        msgBox.exec();
        return;
    }

    // ===== 调用 UserManager 注册新用户 =====
    // 内部流程：
    //   1. 检查用户名是否已存在（唯一性约束）
    //   2. 对密码进行 SHA-256 哈希
    //   3. 将用户信息写入数据库
    bool success = UserManager().registerUser(username, password);

    if (success) {
        // ===== 注册成功 =====
        QMessageBox msgBox(this);
        msgBox.setWindowTitle("注册成功");
        msgBox.setText("注册成功！现在可以使用该账户登录了。");
        msgBox.setIcon(QMessageBox::Information);
        msgBox.setStyleSheet(
            "QMessageBox { background-color: white; border-radius: 8px; }"
            "QPushButton { padding: 6px 20px; border-radius: 6px; background-color: #6366f1; color: white; }");
        msgBox.exec();

        // 清空密码框，聚焦用户名框
        // 用户可能需要手动切换到登录模式后再登录
        m_passwordEdit->clear();
        m_usernameEdit->setFocus();
    } else {
        // ===== 注册失败（用户名已存在） =====
        QMessageBox msgBox(this);
        msgBox.setWindowTitle("注册失败");
        msgBox.setText("该用户名已被注册，请换一个试试！");
        msgBox.setIcon(QMessageBox::Warning);
        msgBox.setStyleSheet(
            "QMessageBox { background-color: white; border-radius: 8px; }"
            "QPushButton { padding: 6px 20px; border-radius: 6px; background-color: #6366f1; color: white; }");
        msgBox.exec();
    }
}

// ============================================================================
// getCurrentUser() — 用户信息获取
// ============================================================================

// 【功能】获取登录成功后的用户信息
// 【返回值】包含 ID、用户名、角色等信息的 User 对象
// 【使用场景】由 main.cpp 在 exec() 返回 Accepted 后调用，传递给 MainWindow 构造函数
// 【安全说明】m_currentUser 只在登录成功时通过 UserManager 的引用参数写入，
//   登录失败或被拒绝时 m_currentUser 保持默认值（空用户）
User LoginDialog::getCurrentUser() const
{
    return m_currentUser;
}
