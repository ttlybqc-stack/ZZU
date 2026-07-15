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
// ======================== 构造函数与析构函数 ================================
// ============================================================================

// 构造函数
// 初始化成员变量，设置 UI 布局和样式
// 参数：parent — 父窗口指针
LoginDialog::LoginDialog(QWidget *parent) : QDialog(parent),
    m_isDragging(false),                    // 初始状态未拖拽
    m_usernameEdit(nullptr),                // 用户名输入框初始为空
    m_passwordEdit(nullptr),                // 密码输入框初始为空
    m_togglePwdBtn(nullptr),                // 密码切换按钮初始为空
    m_pwdVisible(false)                     // 密码初始不可见
{
    setupUI();      // 设置界面布局
    applyStyle();   // 应用样式表
}

// 析构函数
// 无需额外清理，Qt 的父对象机制会自动释放子控件
LoginDialog::~LoginDialog()
{
}

// ============================================================================
// ======================== 窗口拖拽功能 ======================================
// ============================================================================

// 鼠标按下事件处理 — 开始拖拽窗口
// 参数：event — 鼠标事件对象
void LoginDialog::mousePressEvent(QMouseEvent *event)
{
    // 只处理左键按下事件
    if (event->button() == Qt::LeftButton) {
        m_isDragging = true;                                            // 标记正在拖拽
        // 计算鼠标相对于窗口左上角的偏移量
        m_dragStartPos = event->globalPosition().toPoint() - frameGeometry().topLeft();
        event->accept();                                                // 接受事件，不传递给父控件
    }
    // 调用父类的鼠标按下事件处理
    QDialog::mousePressEvent(event);
}

// 鼠标移动事件处理 — 拖拽窗口
// 参数：event — 鼠标事件对象
void LoginDialog::mouseMoveEvent(QMouseEvent *event)
{
    // 如果正在拖拽且左键按下
    if (m_isDragging && (event->buttons() & Qt::LeftButton)) {
        // 根据鼠标位置和偏移量移动窗口
        move(event->globalPosition().toPoint() - m_dragStartPos);
        event->accept();                                                // 接受事件
    }
    // 调用父类的鼠标移动事件处理
    QDialog::mouseMoveEvent(event);
}

// 鼠标释放事件处理 — 结束拖拽窗口
// 参数：event — 鼠标事件对象
void LoginDialog::mouseReleaseEvent(QMouseEvent *event)
{
    m_isDragging = false;   // 结束拖拽状态
    // 调用父类的鼠标释放事件处理
    QDialog::mouseReleaseEvent(event);
}

// ============================================================================
// ======================== UI 组件创建 =======================================
// ============================================================================

// 创建带图标的输入框
// 参数：
//   icon        — 图标 Emoji（如 👤 表示用户名，🔒 表示密码）
//   placeholder — 输入框占位符文本
//   isPassword  — 是否为密码输入框（决定是否添加小眼睛按钮）
// 返回值：创建的 QLineEdit 输入框指针
QLineEdit *LoginDialog::createInputField(const QString &icon, const QString &placeholder, bool isPassword)
{
    // 创建输入框容器（用于放置图标和输入框）
    QWidget *field = new QWidget;
    field->setObjectName("inputField");       // 设置对象名，用于样式表
    QHBoxLayout *lay = new QHBoxLayout(field);
    lay->setContentsMargins(14, 0, 14, 0);    // 设置内边距
    lay->setSpacing(10);                      // 设置间距

    // 创建图标标签
    QLabel *iconLabel = new QLabel(icon);
    iconLabel->setObjectName("fieldIcon");    // 设置对象名
    iconLabel->setFixedSize(22, 22);          // 固定大小
    iconLabel->setAlignment(Qt::AlignCenter); // 居中对齐
    lay->addWidget(iconLabel);                // 添加到布局

    // 创建输入框
    QLineEdit *edit = new QLineEdit;
    // 根据是否为密码框设置不同的对象名
    edit->setObjectName(isPassword ? "passwordEdit" : "usernameEdit");
    edit->setPlaceholderText(placeholder);     // 设置占位符
    lay->addWidget(edit, 1);                  // 添加到布局，占满剩余空间

    // 如果是密码框，添加小眼睛按钮用于切换可见性
    if (isPassword) {
        edit->setEchoMode(QLineEdit::Password);                // 设置为密码模式（隐藏输入）
        m_togglePwdBtn = new QPushButton(QString::fromUtf8("\xF0\x9F\x91\x81")); // 👁 图标
        m_togglePwdBtn->setObjectName("togglePwdBtn");        // 设置对象名
        m_togglePwdBtn->setCursor(Qt::PointingHandCursor);    // 鼠标悬停显示手型
        m_togglePwdBtn->setFixedSize(28, 28);                 // 固定大小
        lay->addWidget(m_togglePwdBtn);                       // 添加到布局
        // 连接按钮点击信号到切换密码可见性槽函数
        connect(m_togglePwdBtn, &QPushButton::clicked, this, &LoginDialog::togglePasswordVisibility);
    }

    return edit;   // 返回输入框指针
}

// 设置 UI 界面布局
// 包括：顶部头图区域、白色卡片区域（登录/注册表单）
void LoginDialog::setupUI()
{
    // 设置窗口标题
    setWindowTitle("智能词汇系统");
    // 设置固定窗口大小（420x680 像素）
    setFixedSize(420, 680);
    // 设置窗口标志：对话框 + 无边框（自定义标题栏）
    setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
    // 设置窗口背景透明（用于实现圆角和玻璃效果）
    setAttribute(Qt::WA_TranslucentBackground);

    // 创建根布局
    QVBoxLayout *rootLayout = new QVBoxLayout(this);
    rootLayout->setContentsMargins(0, 0, 0, 0);  // 无边距
    rootLayout->setSpacing(0);                    // 无间距

    // 创建主容器（液态玻璃效果）
    QWidget *mainWidget = new QWidget;
    mainWidget->setObjectName("mainWidget");     // 设置对象名
    QVBoxLayout *mainLayout = new QVBoxLayout(mainWidget);
    mainLayout->setContentsMargins(0, 0, 0, 0);  // 无边距
    mainLayout->setSpacing(0);                    // 无间距

    /* ========== 顶部头图区域 ========== */
    QWidget *headerWidget = new QWidget;
    headerWidget->setObjectName("headerWidget"); // 设置对象名
    headerWidget->setFixedSize(420, 320);        // 固定大小

    // 加载背景图片并添加圆角效果
    QPixmap bg(QString::fromUtf8(":/login_bg.png"));
    if (!bg.isNull()) {
        // 创建一个透明的 pixmap 用于绘制圆角背景
        QPixmap rounded(420, 320);
        rounded.fill(Qt::transparent);
        QPainter p(&rounded);
        p.setRenderHint(QPainter::Antialiasing);      // 开启抗锯齿
        QPainterPath path;
        path.addRoundedRect(0, 0, 420, 320, 18, 18); // 添加圆角矩形路径
        p.setClipPath(path);                          // 设置裁剪路径
        // 绘制缩放后的背景图片
        p.drawPixmap(0, 0, bg.scaled(420, 320, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation));
        // 创建标签显示背景图片
        QLabel *bgLabel = new QLabel(headerWidget);
        bgLabel->setPixmap(rounded);
        bgLabel->setGeometry(0, 0, 420, 320);
    }

    // 创建顶部区域布局
    QVBoxLayout *headerLayout = new QVBoxLayout(headerWidget);
    headerLayout->setContentsMargins(0, 0, 0, 0);
    headerLayout->setSpacing(0);

    // 顶部栏：关闭按钮
    QHBoxLayout *topBar = new QHBoxLayout;
    topBar->setContentsMargins(8, 8, 8, 0);
    topBar->addStretch();  // 左侧拉伸，使关闭按钮靠右

    QPushButton *closeBtn = new QPushButton(QString::fromUtf8("\xE2\x9C\x95")); // ✕ 图标
    closeBtn->setObjectName("closeBtn");
    closeBtn->setCursor(Qt::PointingHandCursor);
    closeBtn->setFixedSize(36, 36);
    topBar->addWidget(closeBtn);

    headerLayout->addLayout(topBar);
    headerLayout->addStretch();  // 顶部拉伸

    // 添加标语 1：让记忆更轻松
    QLabel *slogan1 = new QLabel("让记忆更轻松");
    slogan1->setObjectName("slogan1");
    slogan1->setAlignment(Qt::AlignCenter);
    headerLayout->addWidget(slogan1);

    // 添加标语 2：让单词与你更近
    QLabel *slogan2 = new QLabel("让单词与你更近");
    slogan2->setObjectName("slogan2");
    slogan2->setAlignment(Qt::AlignCenter);
    headerLayout->addWidget(slogan2);

    // 添加副标题：科学记忆，高效学习
    QLabel *subDesc = new QLabel("科学记忆，高效学习");
    subDesc->setObjectName("subDesc");
    subDesc->setAlignment(Qt::AlignCenter);
    headerLayout->addWidget(subDesc);

    headerLayout->addStretch();  // 底部拉伸

    mainLayout->addWidget(headerWidget);
    // 连接关闭按钮到窗口关闭槽函数
    connect(closeBtn, &QPushButton::clicked, this, &QDialog::close);

    /* ========== 白色玻璃卡片（登录/注册表单） ========== */
    QWidget *cardWidget = new QWidget;
    cardWidget->setObjectName("cardWidget");
    QVBoxLayout *cardLayout = new QVBoxLayout(cardWidget);
    cardLayout->setContentsMargins(32, 28, 32, 28);  // 设置内边距
    cardLayout->setSpacing(16);                       // 设置间距

    // 添加阴影效果
    QGraphicsDropShadowEffect *shadow = new QGraphicsDropShadowEffect(this);
    shadow->setBlurRadius(35);       // 模糊半径
    shadow->setOffset(0, 8);         // 阴影偏移
    shadow->setColor(QColor(0, 0, 0, 25));  // 阴影颜色（黑色，透明度 25/255）
    cardWidget->setGraphicsEffect(shadow);

    // 创建登录/注册标签切换栏
    QHBoxLayout *tabLayout = new QHBoxLayout;
    tabLayout->setSpacing(0);

    QPushButton *loginTab = new QPushButton("登录");
    loginTab->setObjectName("loginTab");
    loginTab->setCursor(Qt::PointingHandCursor);
    tabLayout->addWidget(loginTab);

    QPushButton *registerTab = new QPushButton("注册");
    registerTab->setObjectName("registerTab");
    registerTab->setCursor(Qt::PointingHandCursor);
    tabLayout->addWidget(registerTab);

    cardLayout->addLayout(tabLayout);

    // 创建用户名输入框（图标：👤）
    m_usernameEdit = createInputField(QString::fromUtf8("\xF0\x9F\x91\xA4"), "请输入用户名", false);
    cardLayout->addWidget(m_usernameEdit);

    // 创建密码输入框（图标：🔒）
    m_passwordEdit = createInputField(QString::fromUtf8("\xF0\x9F\x94\x92"), "请输入密码", true);
    cardLayout->addWidget(m_passwordEdit);

    // 忘记密码链接（仅登录态显示）
    QHBoxLayout *forgotLayout = new QHBoxLayout;
    forgotLayout->setContentsMargins(4, 0, 4, 0);
    forgotLayout->addStretch();  // 左侧拉伸，使链接靠右
    QPushButton *forgotLabel = new QPushButton("忘记密码?");
    forgotLabel->setObjectName("forgotLabel");
    forgotLabel->setCursor(Qt::PointingHandCursor);
    forgotLayout->addWidget(forgotLabel);
    cardLayout->addLayout(forgotLayout);

    // 创建提交按钮（登录/注册）
    QPushButton *submitBtn = new QPushButton("登录");
    submitBtn->setObjectName("submitBtn");
    submitBtn->setCursor(Qt::PointingHandCursor);
    cardLayout->addWidget(submitBtn);

    // 初始状态默认是登录模式，绑定登录逻辑
    connect(submitBtn, &QPushButton::clicked, this, &LoginDialog::onLoginClicked);

    mainLayout->addWidget(cardWidget);
    rootLayout->addWidget(mainWidget);

    // 统一设置字体为微软雅黑（中英文显示清晰）
    QFont yhFont(QString::fromUtf8("Microsoft YaHei"));
    yhFont.setStyleStrategy(QFont::PreferAntialias);  // 启用抗锯齿
    this->setFont(yhFont);

    // ========== 登录 / 注册切换逻辑 ==========

    // 切换到登录模式
    connect(loginTab, &QPushButton::clicked, [this, loginTab, registerTab, submitBtn, forgotLabel]() {
        loginTab->setObjectName("loginTab");           // 设置登录标签为激活状态
        registerTab->setObjectName("registerTab");     // 设置注册标签为未激活状态
        submitBtn->setText("登录");                     // 按钮文字改为"登录"
        submitBtn->disconnect();                       // 断开之前的连接
        // 连接到登录槽函数
        connect(submitBtn, &QPushButton::clicked, this, &LoginDialog::onLoginClicked);
        forgotLabel->setVisible(true);                 // 显示忘记密码链接
        applyStyle();                                  // 重新应用样式
    });

    // 切换到注册模式
    connect(registerTab, &QPushButton::clicked, [this, loginTab, registerTab, submitBtn, forgotLabel]() {
        loginTab->setObjectName("registerTab");        // 设置登录标签为未激活状态
        registerTab->setObjectName("loginTab");        // 设置注册标签为激活状态
        submitBtn->setText("注册");                     // 按钮文字改为"注册"
        submitBtn->disconnect();                       // 断开之前的连接
        // 连接到注册槽函数
        connect(submitBtn, &QPushButton::clicked, this, &LoginDialog::onRegisterClicked);
        forgotLabel->setVisible(false);                // 隐藏忘记密码链接（注册时不需要）
        applyStyle();                                  // 重新应用样式
    });

    // 忘记密码链接点击处理
    connect(forgotLabel, &QPushButton::clicked, this, [this]() {
        QMessageBox::information(this, "提示", "请联系管理员重置密码，或重新注册一个账户。");
    });

    // 密码框回车触发登录
    connect(m_passwordEdit, &QLineEdit::returnPressed, this, &LoginDialog::onLoginClicked);
    // 用户名框回车跳转到密码框
    connect(m_usernameEdit, &QLineEdit::returnPressed, [this]() {
        m_passwordEdit->setFocus();
    });

    // 读取上次成功登录的用户名，自动填入并让光标跳到密码框
    QSettings settings("ZhengXiaoAn", "SmartVocab");   // 创建设置对象
    QString lastUser = settings.value("lastUsername").toString();  // 获取上次用户名
    if (!lastUser.isEmpty()) {
        m_usernameEdit->setText(lastUser);             // 自动填入用户名
        m_passwordEdit->setFocus();                    // 光标跳到密码框
    }
}

// ============================================================================
// ======================== 密码可见性切换 ====================================
// ============================================================================

// 切换密码可见性
// 点击小眼睛按钮时调用，切换密码输入框的显示模式
void LoginDialog::togglePasswordVisibility()
{
    m_pwdVisible = !m_pwdVisible;   // 切换可见性状态
    // 根据状态设置输入框的显示模式
    m_passwordEdit->setEchoMode(m_pwdVisible ? QLineEdit::Normal : QLineEdit::Password);

    // 更新小眼睛按钮的图标
    if (m_togglePwdBtn) {
        m_togglePwdBtn->setText(m_pwdVisible
            ? QString::fromUtf8("\xF0\x9F\x99\x88")   // 🙈（已显示，点按隐藏）
            : QString::fromUtf8("\xF0\x9F\x91\x81"));  // 👁（已隐藏，点按显示）
    }
}

// ============================================================================
// ======================== 样式表应用 =======================================
// ============================================================================

// 应用样式表（液态玻璃效果）
void LoginDialog::applyStyle()
{
    setStyleSheet(R"(
        /* ========== 主容器（液态玻璃效果） ========== */
        #mainWidget {
            background-color: rgba(238, 234, 250, 0.55);   /* 淡紫色半透明背景 */
            border: 1px solid rgba(210, 205, 235, 0.5);    /* 淡紫色边框 */
            border-radius: 18px;                            /* 圆角 */
            font-family: "Microsoft YaHei";                  /* 字体 */
        }

        /* ========== 顶部头图区域 ========== */
        #headerWidget {
            background-color: #cfe3f7;                      /* 淡蓝色背景 */
            border-top-left-radius: 18px;                   /* 左上角圆角 */
            border-top-right-radius: 18px;                  /* 右上角圆角 */
        }

        /* 关闭按钮 */
        #closeBtn {
            font-size: 16px;
            color: rgba(40, 50, 70, 0.75);
            background-color: rgba(255, 255, 255, 0.45);   /* 白色半透明 */
            border: none;
            border-radius: 8px;                             /* 圆角 */
        }
        #closeBtn:hover {
            color: #1f2937;                                /* 悬停时颜色变深 */
            background-color: rgba(255, 255, 255, 0.8);    /* 悬停时更不透明 */
        }

        /* 标语样式 */
        #slogan1, #slogan2 {
            font-size: 30px;
            font-weight: bold;
            color: #4338CA;                                /* 深紫色 */
            margin-bottom: 4px;
        }
        #slogan2 {
            margin-bottom: 16px;                            /* 第二个标语下边距更大 */
        }
        #subDesc {
            font-size: 14px;
            color: #475569;                                /* 灰色 */
        }

        /* ========== 白色玻璃卡片 ========== */
        #cardWidget {
            background-color: rgba(255, 255, 255, 0.92);   /* 白色半透明 */
            border: 1px solid rgba(255, 255, 255, 0.7);    /* 白色边框 */
            border-radius: 22px;                            /* 圆角 */
            margin-top: -40px;                              /* 向上偏移，覆盖在头图上 */
            margin-left: 18px;                              /* 左边距 */
            margin-right: 18px;                             /* 右边距 */
            margin-bottom: 18px;                            /* 下边距 */
        }

        /* ========== 登录/注册标签切换 ========== */
        /* 激活状态的标签 */
        #loginTab {
            font-size: 18px;
            font-weight: bold;
            color: #4338CA;                                /* 深紫色 */
            background-color: transparent;                  /* 透明背景 */
            border: none;
            border-bottom: 3px solid #818cf8;               /* 底部紫色下划线 */
            padding: 12px;
            text-align: center;
        }
        /* 未激活状态的标签 */
        #registerTab {
            font-size: 18px;
            font-weight: 500;
            color: #999999;                                /* 灰色 */
            background-color: transparent;                  /* 透明背景 */
            border: none;
            border-bottom: 3px solid transparent;           /* 底部透明下划线 */
            padding: 12px;
            text-align: center;
        }
        /* 标签悬停效果 */
        #loginTab:hover, #registerTab:hover {
            color: #6366f1;                                /* 悬停时变为浅紫色 */
        }

        /* ========== 输入框容器（带图标） ========== */
        #inputField {
            background-color: rgba(248, 248, 252, 0.95);   /* 淡灰蓝色背景 */
            border: 2px solid rgba(180, 180, 200, 0.5);    /* 灰色边框 */
            border-radius: 14px;                            /* 圆角 */
            min-height: 52px;                               /* 最小高度 */
            max-height: 52px;                               /* 最大高度 */
        }
        #inputField:focus {
            border-color: #818cf8;                          /* 聚焦时边框变为紫色 */
        }
        /* 图标样式 */
        #fieldIcon {
            font-size: 18px;
            color: #8b8ba7;                                 /* 灰色图标 */
        }
        /* 输入框样式 */
        #usernameEdit, #passwordEdit {
            font-size: 15px;
            border: none;                                   /* 无边框 */
            background: transparent;                       /* 透明背景 */
            padding: 0px;
            color: #374151;                                 /* 深灰色文字 */
        }
        #usernameEdit:focus, #passwordEdit:focus {
            background: transparent;                       /* 聚焦时仍保持透明 */
        }
        /* 占位符样式 */
        #usernameEdit::placeholder, #passwordEdit::placeholder {
            color: #bbbbbb;                                 /* 浅灰色占位符 */
        }

        /* 密码可见性切换按钮 */
        #togglePwdBtn {
            font-size: 16px;
            color: #8b8ba7;                                 /* 灰色图标 */
            background: transparent;                       /* 透明背景 */
            border: none;
        }
        #togglePwdBtn:hover {
            color: #6366f1;                                 /* 悬停时变为紫色 */
        }

        /* 忘记密码链接 */
        #forgotLabel {
            font-size: 13px;
            color: #4338CA;                                 /* 深紫色 */
            text-decoration: underline;                     /* 下划线 */
            background: transparent;                       /* 透明背景 */
            border: none;
        }

        /* ========== 提交按钮（登录/注册） ========== */
        #submitBtn {
            font-size: 17px;
            font-weight: bold;
            padding: 15px;
            color: white;                                   /* 白色文字 */
            border: none;
            border-radius: 25px;                            /* 大圆角 */
            background-color: #6366f1;                      /* 紫色背景 */
            margin-top: 8px;
        }
        #submitBtn:hover {
            background-color: #4f46e5;                      /* 悬停时颜色变深 */
        }
        #submitBtn:pressed {
            background-color: #4338ca;                      /* 按下时颜色更深 */
        }
    )");
}

// ============================================================================
// ======================== 登录逻辑 ==========================================
// ============================================================================

// 登录按钮点击处理
void LoginDialog::onLoginClicked()
{
    // 获取用户名和密码（去除首尾空格）
    QString username = m_usernameEdit->text().trimmed();
    QString password = m_passwordEdit->text();

    // 验证用户名和密码是否为空
    if (username.isEmpty() || password.isEmpty()) {
        QMessageBox msgBox(this);
        msgBox.setWindowTitle("提示");
        msgBox.setText("请输入用户名和密码！");
        msgBox.setIcon(QMessageBox::Warning);
        // 设置自定义样式
        msgBox.setStyleSheet(
            "QMessageBox { background-color: white; border-radius: 8px; }"
            "QPushButton { padding: 6px 20px; border-radius: 6px; background-color: #6366f1; color: white; }");
        msgBox.exec();
        return;
    }

    // 调用 UserManager 进行登录验证
    bool success = UserManager().loginUser(username, password, m_currentUser);
    if (success) {
        // 登录成功：记住本次登录的用户名
        QSettings settings("ZhengXiaoAn", "SmartVocab");
        settings.setValue("lastUsername", username);
        // 接受对话框（关闭并返回成功）
        accept();
    } else {
        // 登录失败：显示错误提示
        QMessageBox msgBox(this);
        msgBox.setWindowTitle("登录失败");
        msgBox.setText("用户名或密码错误，请检查后重试！");
        msgBox.setIcon(QMessageBox::Warning);
        msgBox.setStyleSheet(
            "QMessageBox { background-color: white; border-radius: 8px; }"
            "QPushButton { padding: 6px 20px; border-radius: 6px; background-color: #6366f1; color: white; }");
        msgBox.exec();

        // 清空密码框并聚焦，方便重新输入
        m_passwordEdit->clear();
        m_passwordEdit->setFocus();
    }
}

// ============================================================================
// ======================== 注册逻辑 ==========================================
// ============================================================================

// 注册按钮点击处理
void LoginDialog::onRegisterClicked()
{
    // 获取用户名和密码（去除首尾空格）
    QString username = m_usernameEdit->text().trimmed();
    QString password = m_passwordEdit->text();

    // 验证用户名是否为空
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

    // 验证密码是否为空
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

    // 调用 UserManager 进行注册
    bool success = UserManager().registerUser(username, password);
    if (success) {
        // 注册成功：显示提示信息
        QMessageBox msgBox(this);
        msgBox.setWindowTitle("注册成功");
        msgBox.setText("注册成功！现在可以使用该账户登录了。");
        msgBox.setIcon(QMessageBox::Information);
        msgBox.setStyleSheet(
            "QMessageBox { background-color: white; border-radius: 8px; }"
            "QPushButton { padding: 6px 20px; border-radius: 6px; background-color: #6366f1; color: white; }");
        msgBox.exec();

        // 清空密码框并聚焦用户名框，方便重新输入
        m_passwordEdit->clear();
        m_usernameEdit->setFocus();
    } else {
        // 注册失败：显示错误提示（通常是用户名已存在）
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
// ======================== 用户信息获取 ======================================
// ============================================================================

// 获取当前登录用户信息
// 返回值：登录成功后的 User 对象
User LoginDialog::getCurrentUser() const
{
    return m_currentUser;
}