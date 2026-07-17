// ================================================================================
// 文件：main.cpp
// 功能：程序入口点，负责应用程序的初始化和启动流程
// 整体流程：
//   1. 创建 QApplication 实例（Qt 应用程序核心）
//   2. 初始化 SQLite 数据库连接（DataBaseManager 单例）
//   3. 显示登录对话框（LoginDialog），用户登录成功后进入主窗口
//   4. 主窗口关闭后程序退出
//   5. while(true) 登录循环设计：登录 → 主窗口 → 退出（当前实现为单次循环后退出）
// 依赖：mainwindow.h、databasemanager.h、wordmanager.h、logindialog.h
// ================================================================================

#include "mainwindow.h"
#include "databasemanager.h"
#include "wordmanager.h"
#include "logindialog.h"
#include <QApplication>
#include <QIcon>

// ================================================================================
// main() — 程序入口函数
// ================================================================================

// 【功能】
//   Qt 应用程序的入口点。按顺序执行：初始化 → 登录 → 主窗口 → 退出。
//
// 【参数】
//   argc — 命令行参数数量
//   argv — 命令行参数数组
//
// 【返回值】
//   程序退出码（0 表示正常退出）
//
// 【核心逻辑】
//   1. 创建 QApplication 对象（Qt 框架的根基，必须在任何 Qt UI 组件之前创建）
//   2. 通过 DataBaseManager::getInstance() 获取数据库单例并建立连接
//      — 使用单例模式确保整个程序只有一个数据库连接
//      — 如果 SQLite 数据库文件不存在，connect() 内部会自动创建并初始化表结构
//   3. 调试代码：验证数据库连接和数据查询功能是否正常
//   4. while(true) 登录循环：
//      — 创建 LoginDialog 并进入模态事件循环（exec()）
//      — 用户点击取消 / 关闭 → exec() 返回非 Accepted → break 退出循环
//      — 用户登录成功 → 获取 User 信息 → 创建 MainWindow → 进入主事件循环
//   5. 主窗口关闭后返回 0 正常退出
//
// 【关键设计说明】
//   - while(true) 循环：预留了"退出登录后回到登录界面"的能力。
//     当前实现中，主窗口退出后直接 break，不重新显示登录对话框。
//     若需支持"退出登录 → 重新登录"，只需移除第 69 行的 break 即可。
//   - DataBaseManager::getInstance() 单例：保证全局唯一数据库连接，
//     避免多处创建连接导致 SQLite 文件锁冲突。
//   - 登录对话框使用 exec()（而非 show()）：模态方式阻塞程序流，
//     在用户未完成登录前不会创建主窗口，保证程序逻辑清晰。
int main(int argc, char *argv[])
{
    // 创建 Qt 应用程序实例
    // QApplication 是 Qt GUI 程序的基石，管理事件循环和全局设置
    QApplication a(argc, argv);
    a.setWindowIcon(QIcon(":/app_icon.ico"));

    // ===== 初始化数据库连接 =====
    // 获取 DataBaseManager 单例并建立 SQLite 数据库连接
    // 单例模式：全局唯一实例，避免多处创建连接导致的资源冲突
    // connect() 内部逻辑：打开指定路径的数据库文件，若不存在则自动创建
    DataBaseManager::getInstance().connect();

    // ===== 调试代码：验证数据库查询功能 =====
    // 创建 WordManager 实例并执行搜索，用于在开发阶段验证数据库连接和数据完整性
    // 生产环境可删除或条件编译屏蔽
    WordManager wm;
    QVector<Word> allWords = wm.searchWords("ap");  // 模糊搜索包含 "ap" 的单词
    qDebug() << "数据库中根据关键字搜索到的单词总数量：" << allWords.size();

    // 逐条输出搜索结果，便于手动核对数据正确性
    for (const Word& w : allWords) {
        qDebug() << "id: " << w.id << "单词：" << w.word << "释义: " << w.meaning;
    }

    // ===== 主循环：登录 → 主窗口 → 退出 =====
    // 使用 while(true) 实现登录循环架构
    // 设计意图：预留"退出登录后回到登录页"的能力，当前为单次循环后退出
    // 若需求变更为支持切换账号，只需移除循环内的 break 即可
    while (true) {
        // 创建登录对话框
        LoginDialog loginDialog;

        // 以模态方式显示登录对话框
        // exec() 会启动一个嵌套的事件循环，直到对话框关闭才返回
        // 返回值 QDialog::Accepted 表示用户点击了"登录"按钮且验证通过
        // 返回值非 Accepted（如点击关闭按钮/取消）表示用户放弃登录
        if (loginDialog.exec() != QDialog::Accepted) {
            break;  // 用户取消登录，退出循环 → 程序结束
        }

        // 登录成功，从对话框获取已认证的用户信息
        User currentUser = loginDialog.getCurrentUser();

        // 创建主窗口，传入登录用户的信息（ID、用户名、角色等）
        MainWindow w(currentUser);

        // 显示主窗口（非模态）
        w.show();

        // 进入 Qt 主事件循环
        // 程序在此处等待并处理用户的所有交互操作
        // 主窗口关闭后，a.exec() 返回
        a.exec();

        // 当前设计：主窗口关闭后直接退出程序，不再回到登录界面
        // 若要支持"退出登录 → 回到登录页"，移除此 break 即可
        break;
    }

    // 程序正常退出，返回 0 表示成功
    return 0;
}
